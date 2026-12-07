import {byId, message} from './ui.js';
import {translate, label, InterfaceError} from './language.js';

export function createRfPanel() {
  let capture;
  let locked = true;
  let configured = false;
  let supported = false;
  const capturing = () => ['calibrating', 'armed', 'receiving'].includes(capture?.status);
  const replayable = () => capture?.status === 'complete' && capture.id > 0 && capture.count > 0;
  function lock(value, refreshAllowed = !value) {
    locked = value;
    byId('rf-start').disabled = locked || !supported || capturing();
    byId('rf-refresh').disabled = !refreshAllowed;
    byId('rf-replay').disabled = locked || !replayable();
    byId('rf-config-fields').disabled = locked || !configured || !supported || capturing();
  }
  function render(data) {
    if (!data || !Number.isSafeInteger(data.id) || typeof data.status !== 'string')
      throw new InterfaceError('rf_invalid');
    capture = data;
    const status = label('rf_' + data.status, 'rf_unknown');
    if (byId('rf-status').textContent !== status) byId('rf-status').textContent = status;
    const details = data.status !== 'empty' ? JSON.stringify(data, null, 2) : '';
    if (byId('rf-details').textContent !== details) byId('rf-details').textContent = details;
    lock(locked);
  }
  function clear() {
    capture = undefined;
    configured = supported = false;
    byId('rf-status').textContent = translate('rf_empty');
    byId('rf-details').textContent = '';
    lock(true);
  }
  async function refresh(request, active) {
    const data = await request('/rf/capture');
    if (active()) render(data);
  }
  function renderConfig(data) {
    supported = data.supported === true;
    const form = byId('rf-config');
    for (const input of form.querySelectorAll('input[name]')) {
      if (input.type === 'checkbox') input.checked = data[input.name] === true;
      else input.value = data[input.name];
    }
    byId('rf-power_dbm').max = data.max_power_dbm;
    configured = true;
    lock(locked);
    if (!supported) byId('rf-status').textContent = translate('rf_config_unavailable');
  }
  async function loadConfig(request, active) {
    const data = await request('/rf/config');
    if (active()) renderConfig(data);
  }
  async function configure(request, active, action) {
    if (!supported || capturing()) return;
    const body = new URLSearchParams({action});
    if (action === 'apply' || action === 'save') {
      const form = byId('rf-config');
      if (!form.reportValidity()) return;
      for (const input of form.querySelectorAll('input[name]'))
        body.set(input.name, input.type === 'checkbox' ? (input.checked ? '1' : '0') : input.value);
    }
    const data = await request('/rf/config', {method:'POST',
      headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body.toString()});
    if (!active()) return;
    renderConfig(data);
    await refresh(request, active);
    if (active()) message(translate(action === 'save' ? 'rf_config_saved' : 'rf_config_applied'));
  }
  async function start(request, active) {
    if (capturing()) return;
    const data = await request('/rf/capture', {method: 'POST'});
    if (active()) {
      render(data);
      message('');
      return data.id;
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
      return true;
    } catch (error) {
      if (active()) message(translate('rf_uncertain'));
      throw error;
    }
  }
  function markUncertain() {
    if (capturing()) byId('rf-status').textContent = translate('rf_status_uncertain');
  }
  return {clear, lock, capturing, refresh, start, replay, loadConfig, configure, markUncertain, currentCapture: () => capture};
}
