import {byId, message} from './ui.js';
import {translate, InterfaceError} from './language.js';

export function createLibraryPanel(rf, execute) {
  let data, locked = true;
  let feedback = '';
  const cards = new Map();
  const button = (text, action) => {
    const el = document.createElement('button');
    el.type = 'button'; el.textContent = text;
    el.addEventListener('click', action);
    return el;
  };
  const name = slot => translate('library_button', {slot});
  const item = slot => data?.slots.find(x => x.slot === slot);
  const capture = () => rf.currentCapture();
  const ready = () => capture()?.status === 'complete' && capture()?.id > 0 && capture()?.count > 0;
  const selectedSlot = () => Number(byId('library-slot').value);
  const validSlot = slot => Number.isInteger(slot) && slot >= 1 && slot <= data?.slot_count;
  function sync(value = locked) {
    locked = value;
    const disabled = locked || !data?.available || rf.capturing();
    byId('library-add').disabled = disabled || data.slot_count >= data.max_slots;
    for (const [slot, card] of cards) {
      const current = item(slot);
      card.main.disabled = disabled || !current?.saved || current?.damaged === true;
      card.rename.disabled = disabled || !current?.saved;
      card.clear.disabled = disabled || !(current?.saved || current?.damaged);
    }
    byId('library-slot').disabled = disabled || !ready();
    byId('library-save').disabled = disabled || !ready() || !validSlot(selectedSlot());
    byId('library-status').textContent = data && !data.available ? translate('library_unavailable') : feedback;
  }
  function render(next) {
    if (!next || typeof next.available !== 'boolean' || !Number.isInteger(next.slot_count) ||
        !Number.isInteger(next.max_slots) || next.slot_count < 1 || next.slot_count > next.max_slots ||
        !Array.isArray(next.slots)) throw new InterfaceError('library_invalid');
    const select = byId('library-slot');
    const previousSlot = select.value;
    data = next;
    const placeholder = document.createElement('option');
    placeholder.value = '';
    placeholder.textContent = translate('library_choose_slot');
    select.replaceChildren(placeholder);
    cards.clear();
    const grid = byId('library-grid');
    grid.replaceChildren();
    if (data.available) for (let slot = 1; slot <= data.slot_count; ++slot) {
      const current = item(slot);
      const option = document.createElement('option');
      option.value = String(slot);
      option.textContent = name(slot) + (current?.name ? ': ' + current.name : '') +
        (current?.saved ? ' (' + translate('library_saved') + ')' : '');
      select.append(option);
      const card = document.createElement('div');
      card.className = 'library-card';
      const main = button(current?.name ? name(slot) + ': ' + current.name : name(slot),
        () => execute('replay', slot));
      main.className = 'library-main';
      const status = document.createElement('small');
      status.textContent = translate(current?.saved ? 'library_saved' : current?.damaged ? 'library_damaged' : 'library_empty');
      const actions = document.createElement('div');
      actions.className = 'library-actions';
      const rename = button(translate('library_rename'), () => execute('rename', slot));
      const clear = button(translate('library_clear'), () => execute('clear', slot));
      actions.append(rename, clear);
      card.append(main, status, actions);
      grid.append(card);
      cards.set(slot, {main, rename, clear});
    }
    select.value = validSlot(Number(previousSlot)) ? previousSlot : '';
    sync();
  }
  async function load(request, active) {
    const next = await request('/rf/library');
    if (active()) render(next);
  }
  async function mutate(request, active, body) {
    const next = await request('/rf/library', {method:'POST',
      headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:body.toString()});
    if (active()) render(next);
  }
  async function action(request, active, action, slot, captureId) {
    if (!data?.available || rf.capturing()) return;
    if (action === 'expand') return mutate(request, active, new URLSearchParams({action}));
    if (action === 'save') {
      if (!ready() || capture().id !== captureId || !validSlot(slot)) return;
      const previous = item(slot);
      const replace = previous?.saved || previous?.damaged;
      if (replace && !window.confirm(translate('library_replace_confirm', {slot}))) return;
      await mutate(request, active, new URLSearchParams({action,slot,capture_id:captureId,replace:replace?'1':'0'}));
      if (active()) { feedback = translate('library_saved_message',{slot}); byId('library-assign-status').textContent = feedback; message(feedback); sync(); }
      return;
    }
    const current = item(slot);
    if (!Number.isInteger(slot) || slot < 1 || slot > data.slot_count) return;
    const body = new URLSearchParams({action,slot});
    if (action === 'rename') {
      if (!current?.saved) return;
      const value = window.prompt(translate('library_name_prompt',{slot}), current.name || '');
      if (value === null) return;
      body.set('name', value.trim());
    } else if (action === 'clear') {
      if (!window.confirm(translate('library_clear_confirm',{slot}))) return;
    } else if (action === 'replay') {
      if (!current?.saved || !window.confirm(translate('library_replay_confirm',{slot}))) return;
      body.set('revision', String(current.revision));
      const result = await request('/rf/library',{method:'POST',
        headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:body.toString()});
      if (result.slot !== slot || result.transmitted !== true) throw new InterfaceError('unconfirmed_response');
      if (active()) { feedback = translate('rf_sent'); message(feedback); sync(); }
      return;
    } else return;
    await mutate(request,active,body);
  }
  function clear() { feedback = ''; data = undefined; cards.clear(); byId('library-grid').replaceChildren(); byId('library-slot').replaceChildren(); byId('library-assign-status').textContent = ''; sync(true); }
  byId('library-add').addEventListener('click', () => execute('expand'));
  byId('library-slot').addEventListener('change', () => sync());
  byId('library-save').addEventListener('click', () => {
    if (ready() && validSlot(selectedSlot())) execute('save', selectedSlot(), capture().id);
  });
  return {load, action, clear, sync, report: value => { feedback = value; byId('library-assign-status').textContent = value; sync(); }};
}
