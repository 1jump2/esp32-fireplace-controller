import assert from 'node:assert/strict';
import test from 'node:test';

class Node {
  constructor() { this.children = []; this.listeners = {}; this.disabled = false; this.textContent = ''; this.value = ''; }
  addEventListener(type, handler) { this.listeners[type] = handler; }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children = children; }
}
const elements = new Map();
const keys = ['library_button','library_saved','library_empty','library_damaged','library_choose_slot',
  'library_rename','library_clear','library_unavailable','library_saved_message',
  'library_replace_confirm','rf_sent'];
globalThis.document = {
  getElementById(id) {
    if (!elements.has(id)) elements.set(id,new Node());
    return elements.get(id);
  },
  createElement: () => new Node()
};
const template = document.getElementById('interface-messages');
template.content = {querySelectorAll: () => keys.map(key => ({dataset:{key},textContent:key + ' {slot}'}))};
globalThis.window = {confirm: () => true};
const {createLibraryPanel} = await import('../../src/web/public/assets/js/library.js');

test('assign an existing capture to a numbered button, without starting another capture', async () => {
  let capture, count = 12, stored = [], replayed, saves = 0;
  const invoked = [];
  const rf = {currentCapture: () => capture, capturing: () => capture?.status === 'armed'};
  const request = async (path, opts) => {
    assert.equal(path,'/rf/library');
    if (opts?.method === 'POST') {
      const body = new URLSearchParams(opts.body);
      if (body.get('action') === 'expand') count += 2;
      if (body.get('action') === 'save') {
        ++saves;
        assert.equal(body.get('slot'),'3');
        assert.equal(body.get('capture_id'),'5');
        stored = [{slot:3,saved:true,name:'FlameA',revision:42}];
      }
      if (body.get('action') === 'replay') {
        replayed = body.get('revision');
        return {slot:3,transmitted:true};
      }
    }
    return {available:true,slot_count:count,max_slots:256,slots:stored};
  };
  const active = () => true;
  const panel = createLibraryPanel(rf,(...args)=>invoked.push(args));
  await panel.load(request,active);
  panel.sync(false);
  const grid = document.getElementById('library-grid');
  const select = document.getElementById('library-slot');
  const assign = document.getElementById('library-save');
  assert.equal(grid.children.length,12);
  assert.equal(grid.children[2].children[0].disabled,true);
  assert.equal(grid.children[2].children[2].children.length,2);
  await panel.action(request,active,'expand');
  assert.equal(grid.children.length,14);
  assert.equal(select.children.length,15);
  assert.equal(assign.disabled,true);
  capture = {id:5,status:'armed'};
  select.value='3';
  panel.sync(false);
  assert.equal(assign.disabled,true);
  capture = {id:5,status:'complete',count:667};
  panel.sync(false);
  assert.equal(assign.disabled,false);
  assign.listeners.click();
  assert.deepEqual(invoked.pop(),['save',3,5]);
  capture.id=6;
  await panel.action(request,active,'save',3,5);
  assert.equal(saves,0);
  capture.id=5;
  await panel.action(request,active,'save',3,5);
  assert.equal(saves,1);
  assert.equal(grid.children[2].children[0].disabled,false);
  // Normal saved-button presses must not prompt for confirmation.
  window.confirm = () => { throw new Error('Unexpected replay confirmation'); };
  await panel.action(request,active,'replay',3);
  assert.equal(replayed,'42');
});
