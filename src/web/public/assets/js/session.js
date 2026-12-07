import {clearSettings, showSettings, renderSettings, settingsSaved} from './settings.js';
import {translate, label, errorMessage, InterfaceError} from './language.js';
import {createApi} from './api.js';
import {byId, message, renderState, renderCommands, lock} from './ui.js';

export function createSession(config) {
  let current;
  function disconnect() {
    if (current) {
      clearTimeout(current.timer);
      current.abort.abort();
    }
    current = undefined;
    clearSettings();
    byId('authenticated').hidden = true;
    byId('controls').replaceChildren();
    byId('state-values').replaceChildren();
    byId('details').textContent = '';
    byId('connection').textContent = translate('disconnected');
    byId('connect').disabled = false;
    byId('token').disabled = false;
  }
  function schedule(session) {
    if (current !== session) return;
    session.timer = setTimeout(() => run(session, async () => {
      const state = await session.request('/state');
      if (current === session) updateState(session, state);
    }), config.pollMs);
  }
  function updateState(session, state) {
    renderState(state);
    session.radioReady = state.radio_ready === true;
    session.online = true;
    byId('connection').textContent = translate('connected');
    byId('radio-status').textContent = session.radioReady ? '' : translate('radio_unavailable');
  }
  function authRejected(error) {
    return error instanceof InterfaceError && error.key === 'request_rejected' && error.values.status === 401;
  }
  async function run(session, action) {
    if (current !== session || session.busy) return;
    clearTimeout(session.timer);
    session.busy = true;
    lock(true);
    try { await action(); }
    catch (error) {
      if (current === session) {
        if (authRejected(error)) disconnect();
        else { session.online = false; byId('connection').textContent = translate('reconnecting'); }
        message(errorMessage(error));
      }
    } finally {
      if (current === session) {
        session.busy = false;
        lock(!session.online, !session.radioReady);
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
      updateState(session, state);
      renderCommands(commands, command => run(session, async () => {
        if (!session.online || !session.radioReady) return;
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
        if (current === session) updateState(session, next);
      }));
      byId('authenticated').hidden = false;
      showSettings();
      byId('connection').textContent = translate('connected');
      session.busy = false;
      lock(!session.online, !session.radioReady);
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
  return {connect, disconnect, diagnostics, settings};
}
