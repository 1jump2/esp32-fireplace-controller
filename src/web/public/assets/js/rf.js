import {byId, message} from './ui.js';
import {translate, label, InterfaceError} from './language.js';

export function createRfPanel() {
  let capture;
  let locked = true;
  const capturing = () => ['armed', 'receiving'].includes(capture?.status);
  const replayable = () => capture?.status === 'complete' && capture.id > 0 && capture.count > 0;
  function lock(value) {
    locked = value;
    byId('rf-start').disabled = locked || capturing();
    byId('rf-refresh').disabled = locked;
    byId('rf-replay').disabled = locked || !replayable();
  }
  function render(data) {
    if (!data || !Number.isSafeInteger(data.id) || typeof data.status !== 'string')
      throw new InterfaceError('rf_invalid');
    capture = data;
    byId('rf-status').textContent = label('rf_' + data.status, 'rf_unknown');
    byId('rf-details').textContent = data.id ? JSON.stringify(data, null, 2) : '';
    lock(locked);
  }
  function clear() {
    capture = undefined;
    byId('rf-status').textContent = translate('rf_empty');
    byId('rf-details').textContent = '';
    lock(true);
  }
  async function refresh(request, active) {
    const data = await request('/rf/capture');
    if (active()) render(data);
  }
  async function start(request, active) {
    if (capturing()) return;
    const data = await request('/rf/capture', {method: 'POST'});
    if (active()) {
      render(data);
      message('');
    }
  }
  async function replay(request, active) {
    if (!replayable() || !window.confirm(translate('rf_confirm'))) return;
    const id = capture.id;
    try {
      const result = await request('/rf/transmit', {method: 'POST',
        headers: {'Content-Type': 'text/plain'}, body: String(id)});
      if (result.id !== id || result.transmitted !== true) throw new InterfaceError('unconfirmed_response');
      if (active()) message(translate('rf_sent'));
    } catch (error) {
      if (active()) message(translate('rf_uncertain'));
      throw error;
    }
  }
  return {clear, lock, capturing, refresh, start, replay};
}
