import {byId, message} from './ui.js';
import {translate, InterfaceError} from './language.js';

export function createLibraryPanel(rf, execute) {
  let data, locked = true;
  let feedback = '';
  const cards = [];
  const button = (text, action) => {
    const el = document.createElement('button');
    el.type = 'button'; el.textContent = text;
    el.addEventListener('click', action);
    return el;
  };
  const name = slot => translate('library_button', {slot});
  const item = (slot, child = 0) => (child ? data?.children : data?.slots)?.find(x =>
    x.slot === slot && (!child || x.child === child));
  const children = slot => (data?.children || []).filter(x => x.slot === slot).sort((a,b) => a.child-b.child);
  const childName = record => record?.name || translate('library_child_number', {child:record?.child});
  const capture = () => rf.currentCapture();
  const ready = () => capture()?.status === 'complete' && capture()?.id > 0 && capture()?.count > 0;
  const selectedSlot = () => Number(byId('library-slot').value);
  const selectedChild = () => byId('library-child').value;
  const validSlot = slot => Number.isInteger(slot) && slot >= 1 && slot <= data?.slot_count;
  const validChild = (slot, child) => child === 0 || (Number.isInteger(child) && child > 0 && !!item(slot, child));
  const addOption = (select, value, text) => {
    const option = document.createElement('option');
    option.value = String(value); option.textContent = text; select.append(option);
  };
  const full = () => data?.slots.length + data?.children.length >= data?.max_records;
  const validChildName = value => !!value.trim() && new TextEncoder().encode(value.trim()).length <= 64;
  function renderTargets(preserve = false) {
    const select = byId('library-child');
    const previous = preserve ? select.value : '0';
    const slot = selectedSlot();
    select.replaceChildren();
    addOption(select, 0, translate('library_direct'));
    if (validSlot(slot)) {
      for (const record of children(slot)) addOption(select, record.child, childName(record));
      if (!full()) addOption(select, 'new', translate('library_new_child'));
    }
    select.value = previous === 'new' && !full() && validSlot(slot) ? 'new' :
      validChild(slot, Number(previous)) ? String(Number(previous)) : '0';
    if (select.value !== 'new') byId('library-child-name').value = '';
  }
  function sync(value = locked) {
    locked = value;
    const disabled = locked || !data?.available || rf.capturing();
    byId('library-add').disabled = disabled || data.slot_count >= data.max_slots;
    for (const card of cards) {
      const current = item(card.slot, card.child);
      card.main.disabled = disabled || !current?.saved || current?.damaged === true;
      card.rename.disabled = disabled || !current?.saved;
      card.clear.disabled = disabled || !(current?.saved || current?.damaged);
    }
    const slot = selectedSlot(), target = selectedChild();
    const adding = target === 'new';
    byId('library-slot').disabled = disabled || !ready();
    byId('library-child').disabled = disabled || !ready() || !validSlot(slot);
    byId('library-child-name-row').hidden = !adding;
    byId('library-child-name').disabled = disabled || !ready() || !adding;
    const validTarget = adding ? !full() && validChildName(byId('library-child-name').value) :
      validChild(slot, Number(target)) && (!full() || !!item(slot, Number(target)));
    byId('library-save').disabled = disabled || !ready() || !validSlot(slot) || !validTarget;
    byId('library-status').textContent = data && !data.available ? translate('library_unavailable') : feedback;
  }
  function renderAction(container, slot, child, record, grouped) {
    const row = document.createElement('div');
    row.className = 'library-signal';
    const title = child ? childName(record) : grouped ? record?.name || translate('library_direct') :
      record?.name ? name(slot) + ': ' + record.name : name(slot);
    const main = button(title, () => execute('replay', slot, undefined, child));
    main.className = 'library-main';
    const status = document.createElement('small');
    status.textContent = translate(record?.saved ? 'library_saved' : record?.damaged ? 'library_damaged' : 'library_empty');
    const actions = document.createElement('div');
    actions.className = 'library-actions';
    const rename = button(translate('library_rename'), () => execute('rename', slot, undefined, child));
    const clear = button(translate('library_clear'), () => execute('clear', slot, undefined, child));
    actions.append(rename, clear);
    row.append(main, status, actions);
    container.append(row);
    cards.push({slot, child, main, rename, clear});
  }
  function render(next) {
    if (!next || typeof next.available !== 'boolean' || !Number.isInteger(next.slot_count) ||
        !Number.isInteger(next.max_slots) || next.slot_count < 1 || next.slot_count > next.max_slots ||
        !Number.isInteger(next.max_records) || next.max_records < 1 ||
        !Array.isArray(next.slots) || !Array.isArray(next.children))
      throw new InterfaceError('library_invalid');
    const select = byId('library-slot');
    const previousSlot = select.value;
    data = next;
    select.replaceChildren();
    addOption(select, '', translate('library_choose_slot'));
    cards.length = 0;
    const grid = byId('library-grid');
    grid.replaceChildren();
    if (data.available) for (let slot = 1; slot <= data.slot_count; ++slot) {
      const current = item(slot);
      const descendants = children(slot);
      addOption(select, slot, name(slot) + (current?.name ? ': ' + current.name : ''));
      const card = document.createElement('div');
      card.className = 'library-card';
      if (descendants.length) {
        const heading = document.createElement('h3');
        heading.textContent = name(slot);
        card.append(heading);
      }
      // Keep an existing direct signal alongside any children. Never implicitly
      // move, overwrite or delete it when a child is added.
      if (!descendants.length || current) renderAction(card, slot, 0, current, !!descendants.length);
      for (const record of descendants) renderAction(card, slot, record.child, record, true);
      grid.append(card);
    }
    select.value = validSlot(Number(previousSlot)) ? previousSlot : '';
    renderTargets(true);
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
  function assigned(slot, childLabel) {
    feedback = childLabel ? translate('library_child_saved_message',{slot, name:childLabel}) :
      translate('library_saved_message',{slot});
    byId('library-assign-status').textContent = feedback;
    message(feedback);
    sync();
  }
  async function action(request, active, action, slot, captureId, child = 0, newName = '') {
    if (!data?.available || rf.capturing()) return;
    if (action === 'expand') return mutate(request, active, new URLSearchParams({action}));
    if (!validSlot(slot)) return;
    if (action === 'add_child') {
      if (!ready() || capture().id !== captureId || full() || !validChildName(newName)) return;
      const value = newName.trim();
      await mutate(request,active,new URLSearchParams({action,slot,capture_id:captureId,name:value}));
      if (active()) {
        byId('library-child-name').value = '';
        assigned(slot,value);
      }
      return;
    }
    if (!validChild(slot,child)) return;
    const current = item(slot,child);
    const body = new URLSearchParams({action,slot});
    if (child) body.set('child',String(child));
    if (action === 'save') {
      if (!ready() || capture().id !== captureId) return;
      const replace = current?.saved || current?.damaged;
      if (replace && !window.confirm(child ? translate('library_child_replace_confirm',{slot,name:childName(current)}) :
          translate('library_replace_confirm', {slot}))) return;
      body.set('capture_id',String(captureId));
      body.set('replace',replace?'1':'0');
      await mutate(request,active,body);
      if (active()) assigned(slot,child ? childName(current) : '');
      return;
    }
    if (action === 'rename') {
      if (!current?.saved) return;
      const value = window.prompt(child ? translate('library_child_name_prompt',{slot}) :
        translate('library_name_prompt',{slot}), current.name || '');
      if (value === null || (child && !validChildName(value))) return;
      body.set('name', value.trim());
    } else if (action === 'clear') {
      if (!window.confirm(child ? translate('library_child_clear_confirm',{slot,name:childName(current)}) :
          translate('library_clear_confirm',{slot}))) return;
    } else if (action === 'replay') {
      if (!current?.saved) return;
      body.set('revision', String(current.revision));
      const result = await request('/rf/library',{method:'POST',
        headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:body.toString()});
      if (result.slot !== slot || result.child !== child || result.transmitted !== true)
        throw new InterfaceError('unconfirmed_response');
      if (active()) { feedback = translate('rf_sent'); message(feedback); sync(); }
      return true;
    } else return;
    await mutate(request,active,body);
  }
  function clear() {
    feedback = ''; data = undefined; cards.length = 0;
    byId('library-grid').replaceChildren(); byId('library-slot').replaceChildren();
    byId('library-child').replaceChildren(); byId('library-child').value = '0';
    byId('library-child-name').value = ''; byId('library-assign-status').textContent = ''; sync(true);
  }
  byId('library-add').addEventListener('click', () => execute('expand'));
  byId('library-slot').addEventListener('change', () => { renderTargets(); sync(); });
  byId('library-child').addEventListener('change', () => sync());
  byId('library-child-name').addEventListener('input', () => sync());
  byId('library-save').addEventListener('click', () => {
    const slot = selectedSlot(), target = selectedChild();
    if (!ready() || !validSlot(slot)) return;
    if (target === 'new') execute('add_child',slot,capture().id,0,byId('library-child-name').value);
    else if (validChild(slot,Number(target))) execute('save',slot,capture().id,Number(target));
  });
  return {load, action, clear, sync, report: value => { feedback = value; byId('library-assign-status').textContent = value; sync(); }};
}
