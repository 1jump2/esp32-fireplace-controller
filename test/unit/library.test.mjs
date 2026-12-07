import assert from 'node:assert/strict';
import test from 'node:test';

class Node {
  constructor() { this.children = []; this.listeners = {}; this.disabled = false; this.textContent = ''; }
  addEventListener(type, handler) { this.listeners[type] = handler; }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children = children; }
}
const elements = new Map();
const keys = ['library_button','library_saved','library_empty','library_damaged','library_learn','library_relearn',
  'library_rename','library_clear','library_capture_ready','library_learning','library_capture_failed',
  'library_unavailable','library_saved_message','library_replay_confirm','library_replace_confirm','rf_sent'];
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

test('library supports expansion, capture association and revision-bound replay', async () => {
  let capture, count = 12, stored = [], replayed;
  const rf = {currentCapture: () => capture, capturing: () => capture?.status === 'armed',
    start: async () => { capture = {id: 5,status:'armed'}; return 5; }};
  const request = async (path, opts) => {
    assert.equal(path,'/rf/library');
    if (opts?.method === 'POST') {
      const body = new URLSearchParams(opts.body);
      if (body.get('action') === 'expand') count += 2;
      if (body.get('action') === 'save') {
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
  const panel = createLibraryPanel(rf,()=>{});
  await panel.load(request,active);
  panel.sync(false);
  assert.equal(document.getElementById('library-grid').children.length,12);
  await panel.action(request,active,'expand');
  assert.equal(document.getElementById('library-grid').children.length,14);
  await panel.action(request,active,'learn',3);
  assert.equal(document.getElementById('library-save').disabled,true);
  capture = {id:5,status:'complete',count:667};
  panel.sync(false);
  assert.equal(document.getElementById('library-save').disabled,false);
  capture.id=6;
  panel.sync(false);
  assert.equal(document.getElementById('library-save').disabled,true);
  capture.id=5;
  await panel.action(request,active,'save');
  await panel.action(request,active,'replay',3);
  assert.equal(replayed,'42');
});
