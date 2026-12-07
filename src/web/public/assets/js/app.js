import {translate, errorMessage, InterfaceError} from './language.js';
import {createSession} from './session.js';
import {byId, message} from './ui.js';

async function initialize() {
  try {
    const data = document.querySelector('main').dataset;
    const options = {apiBase: data.apiBase, pollMs: Number(data.pollMs),
      requestTimeoutMs: Number(data.requestTimeoutMs)};
    if (!options.apiBase || !Number.isSafeInteger(options.pollMs) || options.pollMs <= 0 ||
        !Number.isSafeInteger(options.requestTimeoutMs) || options.requestTimeoutMs <= 0)
      throw new InterfaceError('invalid_interface');
    const session = createSession(options);
    const input = byId('token');
    byId('access').addEventListener('submit', event => {
      event.preventDefault();
      const token = input.value;
      input.value = '';
      session.connect(token);
    });
    byId('disconnect').addEventListener('click', () => { session.disconnect(); message(translate('disconnected')); });
    byId('diagnostics').addEventListener('click', session.diagnostics);
    byId('refresh-state').addEventListener('click', session.refreshState);
    byId('settings-load').addEventListener('click', session.settings);
    byId('rf-start').addEventListener('click', session.rfStart);
    byId('rf-refresh').addEventListener('click', session.rfRefresh);
    byId('rf-replay').addEventListener('click', session.rfReplay);
    for (const action of ['apply','save','defaults','diagnostic'])
      byId('rf-' + action).addEventListener('click', () => session.rfConfigure(action));
    byId('rf-config').addEventListener('submit', event => event.preventDefault());
    input.disabled = false;
    byId('connect').disabled = false;
    if (input.value) {
      const token = input.value;
      input.value = '';
      session.connect(token);
    }
  } catch (error) {
    message(errorMessage(error));
  }
}
initialize();
