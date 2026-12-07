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
    byId('connect').disabled = false;
    byId('token').disabled = false;
  }
  function authRejected(error) {
    return error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status === 401;
  }
  function schedule(session) {
    if (current !== session) return;
    session.timer = setTimeout(() => run(session, async () => {
      const state = await session.request('/state');
      if (current === session) {
        renderState(state);
        await rf.refresh(session.request, () => current === session);
        if (current !== session) return;
        if (!session.online) message('');
        session.online = true;
        byId('connection').textContent = translate('connected');
      }
    }, true), rf.capturing() ? Math.min(config.pollMs, 500) : config.pollMs);
  }
  async function run(session, action, background = false) {
    if (current !== session) return;
    // A user action arriving during a poll waits for that read to finish.
    // Reserve one action only; never queue repeated command clicks.
    if (session.busy) {
      if (background || !session.pollDone || session.pendingAction) return;
      session.pendingAction = true;
      try { await session.pollDone; }
      finally { session.pendingAction = false; }
      if (current !== session || !session.online || session.busy) return;
    }
    clearTimeout(session.timer);
    session.busy = true;
    let finishPoll;
    if (background) session.pollDone = new Promise(resolve => { finishPoll = resolve; });
    else {
      lock(true);
      rf.lock(true);
      library.sync(true);
    }
    try { await action(); }
    catch (error) {
      if (current === session) {
        if (authRejected(error)) disconnect();
        else if (!(error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status >= 400 && error.values.status < 500)) {
          session.online = false;
          byId('connection').textContent = translate('reconnecting');
        }
        message(errorMessage(error));
      }
    } finally {
      session.pollDone = undefined;
      if (finishPoll) finishPoll();
      if (current === session) {
        session.busy = false;
        lock(!session.online || rf.capturing());
        rf.lock(!session.online);
        library.sync(!session.online);
        schedule(session);
      }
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
        const next = await session.request('/state');
        if (current === session) renderState(next);
      }));
      await rf.loadConfig(session.request, () => current === session);
      await library.load(session.request, () => current === session);
      await rf.refresh(session.request, () => current === session);
      if (current !== session) return;
      byId('authenticated').hidden = false;
      showSettings();
      byId('connection').textContent = translate('connected');
      session.online = true;
      session.busy = false;
      lock(rf.capturing());
      rf.lock(false);
      library.sync(false);
      schedule(session);
    } catch (error) {
      if (current === session) { disconnect(); message(errorMessage(error)); }
    }
  }
  function diagnostics() {
    const session = current;
    if (!session) return;
    return run(session, async () => {
      const data = await session.request('/diagnostics');
      if (current === session) byId('details').textContent = JSON.stringify(data, null, 2);
    });
  }
  function settings() {
    const session = current;
    if (!session) return;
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
      try { await library.action(session.request, () => current === session, action, slot, captureId, child, newName); }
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
    if (!session || !session.online) return;
    return run(session, () => rf[action](session.request, () => current === session));
  }
  return {connect, disconnect, diagnostics, settings,
    rfStart: () => rfAction('start'), rfRefresh: () => rfAction('refresh'),
    rfReplay: () => rfAction('replay'),
    rfConfigure: action => {
      const session = current;
      if (!session || !session.online) return;
      return run(session, () => rf.configure(session.request, () => current === session, action));
    }};
}
