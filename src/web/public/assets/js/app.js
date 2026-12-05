import {bootstrap, createApi} from './api.js';
import {createSession} from './session.js';
import {byId, message} from './ui.js';

async function initialize() {
  try {
    const config = await bootstrap();
    const name = await createApi(config)('/device/name', {}, true);
    document.title = name;
    byId('device-name').textContent = name;
    const session = createSession(config);
    const input = byId('token');
    input.minLength = config.minTokenLength;
    input.maxLength = config.maxTokenLength;
    byId('access').addEventListener('submit', event => {
      event.preventDefault();
      const token = input.value;
      input.value = '';
      session.connect(token);
    });
    byId('disconnect').addEventListener('click', () => { session.disconnect(); message('Disconnected'); });
    byId('diagnostics').addEventListener('click', session.diagnostics);
    input.disabled = false;
    byId('connect').disabled = false;
  } catch (error) {
    byId('device-name').textContent = 'Device unavailable';
    message(error.message);
  }
}
initialize();
