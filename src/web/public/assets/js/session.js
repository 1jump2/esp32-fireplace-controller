import {createRfPanel} from './rf.js';
import {createLibraryPanel} from './library.js';
import {clearSettings, showSettings, renderSettings, settingsSaved} from './settings.js';
import {translate, label, errorMessage, InterfaceError} from './language.js';
import {createApi} from './api.js';
import {byId, message, renderState, renderCommands, lock} from './ui.js';

export function createSession(config) {
  let current;
  const rf = createRfPanel();
  const library = createLibraryPanel(rf, libraryAction);
  function disconnect() {
    if (current) {
      clearTimeout(current.timer);
      current.abort.abort();
    }
    current = undefined;
    rf.clear();
    library.clear();
    clearSettings();
    byId('authenticated').hidden = true;
    byId('controls').replaceChildren();
    byId('state-values').replaceChildren();
    byId('details').textContent = '';
    byId('connection').textContent = translate('disconnected');
    byId('refresh-state').disabled = true;
    byId('connect').disabled = false;
    byId('token').disabled = false;
  }
  function authRejected(error) {
    return error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status === 401;
  }
  function sync(session) {
    const unavailable = session.busy || !session.online;
    lock(unavailable || rf.capturing());
    rf.lock(unavailable, !session.busy);
    library.sync(unavailable);
    byId('refresh-state').disabled = session.busy || rf.capturing();
  }
  function schedule(session) {
    clearTimeout(session.timer);
    // No idle polling. Capture status alone is time-sensitive.
    if (current !== session || !session.online || session.busy || !rf.capturing()) return;
    session.timer = setTimeout(() => run(session, () =>
      rf.refresh(session.request, () => current === session), true), Math.min(config.pollMs, 200));
  }
  function online(session) {
    session.online = true;
    byId('connection').textContent = translate('connected');
  }
  function offline(session) {
    session.online = false;
    byId('connection').textContent = translate('connection_interrupted');
    rf.markUncertain();
  }
  async function refreshState(session) {
    const state = await session.request('/state');
    if (current === session) renderState(state);
  }
  async function refreshAll(session) {
    const active = () => current === session;
    await rf.refresh(session.request, active);
    if (!active()) return;
    // During capture, only read its status. Avoid competing requests.
    if (!rf.capturing()) {
      await refreshState(session);
      await library.load(session.request, active);
    }
  }
  async function run(session, action, background = false) {
    if (current !== session) return;
    // Capture polling must not disable the interface or queue a transmission.
    // A manual status refresh can wait for the one outstanding status read.
    if (session.busy) {
      if (background || !session.pollDone || session.pendingAction) return;
      session.pendingAction = true;
      try { await session.pollDone; }
      finally { session.pendingAction = false; }
      if (current !== session || session.busy) return;
    }
    clearTimeout(session.timer);
    session.busy = true;
    let finishPoll;
    if (background) session.pollDone = new Promise(resolve => { finishPoll = resolve; });
    else sync(session);
    try {
      await action();
      if (current === session) online(session);
    } catch (error) {
      if (current === session) {
        if (authRejected(error)) disconnect();
        else if (!(error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status >= 400 && error.values.status < 500))
          offline(session);
        message(errorMessage(error));
      }
    } finally {
      session.pollDone = undefined;
      if (current === session) {
        session.busy = false;
        sync(session);
        schedule(session);
      }
      if (finishPoll) finishPoll();
    }
  }
  async function connect(token) {
    disconnect();
    const abort = new AbortController();
    const session = {abort, request: createApi(config, token, abort.signal), busy: true};
    current = session;
    byId('connect').disabled = true;
    byId('token').disabled = true;
    byId('connection').textContent = translate('connecting');
    try {
      const commands = await session.request('/capabilities');
      const state = await session.request('/state');
      if (current !== session) return;
      renderState(state);
      renderCommands(commands, command => run(session, async () => {
        if (!session.online || rf.capturing()) return;
        try {
          const result = await session.request('/commands', {method: 'POST',
            headers: {'Content-Type': 'text/plain'}, body: command});
          if (result.transmitted !== true || result.command !== command) throw new InterfaceError('unconfirmed_response');
          if (current === session) message(translate('command_transmitted', {command: label('command_' + command.toLowerCase(), 'unknown_command')}));
        } catch (error) {
          if (authRejected(error)) throw error;
          if (current === session) message(translate('command_uncertain'));
        }
        await refreshState(session);
      }));
      await rf.loadConfig(session.request, () => current === session);
      await library.load(session.request, () => current === session);
      await rf.refresh(session.request, () => current === session);
      if (current !== session) return;
      byId('authenticated').hidden = false;
      showSettings();
      online(session);
      session.busy = false;
      sync(session);
      schedule(session);
    } catch (error) {
      if (current === session) { disconnect(); message(errorMessage(error)); }
    }
  }
  function diagnostics() {
    const session = current;
    if (!session || !session.online || rf.capturing()) return;
    return run(session, async () => {
      const data = await session.request('/diagnostics');
      if (current === session) byId('details').textContent = JSON.stringify(data, null, 2);
    });
  }
  function settings() {
    const session = current;
    if (!session || !session.online || rf.capturing()) return;
    return run(session, async () => {
      const html = await session.request('/settings', {}, true);
      if (current !== session) return;
      renderSettings(html, body => run(session, async () => {
        const result = await session.request('/settings', {method: 'POST',
          headers: {'Content-Type': 'application/x-www-form-urlencoded'}, body});
        if (current === session) settingsSaved(result);
      }));
    });
  }
  function libraryAction(action, slot, captureId, child, newName) {
    const session = current;
    if (!session || !session.online) return;
    return run(session, async () => {
      try {
        const transmitted = await library.action(session.request, () => current === session, action, slot, captureId, child, newName);
        if (transmitted && current === session) await refreshState(session);
      }
      catch (error) {
        if (current === session) {
          library.report(errorMessage(error));
          if (error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status === 409 && !rf.capturing())
            await library.load(session.request, () => current === session);
        }
        throw error;
      }
    });
  }
  function rfAction(action) {
    const session = current;
    if (!session || (!session.online && action !== 'refresh')) return;
    return run(session, async () => {
      if (action === 'refresh') return refreshAll(session);
      const transmitted = await rf[action](session.request, () => current === session);
      if (action === 'replay' && transmitted && current === session) await refreshState(session);
    });
  }
  return {connect, disconnect, diagnostics, settings,
    refreshState: () => {
      const session = current;
      if (session && !rf.capturing()) return run(session, () => refreshAll(session));
    },
    rfStart: () => rfAction('start'), rfRefresh: () => rfAction('refresh'),
    rfReplay: () => rfAction('replay'),
    rfConfigure: action => {
      const session = current;
      if (!session || !session.online) return;
      return run(session, () => rf.configure(session.request, () => current === session, action));
    }};
}
