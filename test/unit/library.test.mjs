import assert from 'node:assert/strict';
import test from 'node:test';
import {readFileSync} from 'node:fs';

class Node {
  constructor() { this.children = []; this.listeners = {}; this.disabled = false; this.textContent = ''; this.value = ''; }
  addEventListener(type, handler) { this.listeners[type] = handler; }
  append(...children) { this.children.push(...children); }
  replaceChildren(...children) { this.children = children; }
}
const elements = new Map();
const catalog = JSON.parse(readFileSync(new URL('../../src/web/languages/en.json',import.meta.url)));
globalThis.document = {
  getElementById(id) {
    if (!elements.has(id)) elements.set(id,new Node());
    return elements.get(id);
  },
  createElement: () => new Node()
};
const template = document.getElementById('interface-messages');
template.content = {querySelectorAll: () => Object.entries(catalog).map(([key,textContent]) => ({dataset:{key},textContent}))};
globalThis.window = {confirm: () => true, prompt: () => 'Renamed'};
const {createLibraryPanel} = await import('../../src/web/public/assets/js/library.js');

test('assign direct and named child signals independently with unchanged capture workflow', async () => {
  let capture, count = 12, stored = [], children = [], saves = 0;
  const invoked = [], replays = [];
  const rf = {currentCapture: () => capture, capturing: () => capture?.status === 'armed'};
  const request = async (path, opts) => {
    assert.equal(path,'/rf/library');
    if (opts?.method === 'POST') {
      const body = new URLSearchParams(opts.body);
      const slot = Number(body.get('slot')), child = Number(body.get('child'));
      const action = body.get('action');
      if (action === 'expand') count += 2;
      if (action === 'save') {
        ++saves;
        assert.equal(slot,3);
        assert.equal(body.get('capture_id'),String(capture.id));
        if (child) {
          assert.equal(body.get('replace'),'1');
          children.find(x=>x.child===child).revision=99;
        } else stored = [{slot:3,saved:true,name:'FlameA',revision:42}];
      }
      if (action === 'add_child') {
        assert.equal(slot,3);
        assert.equal(body.get('capture_id'),String(capture.id));
        children.push({slot,child:children.length+1,saved:true,name:body.get('name'),revision:50+children.length});
      }
      if (action === 'replay') {
        replays.push({slot,child,revision:body.get('revision')});
        return {slot,child,transmitted:true};
      }
      if (action === 'rename') children.find(x=>x.child===child).name=body.get('name');
      if (action === 'clear') children=children.filter(x=>x.child!==child);
    }
    return {available:true,slot_count:count,max_slots:256,max_records:256,slots:stored,children};
  };
  const active = () => true;
  const panel = createLibraryPanel(rf,(...args)=>invoked.push(args));
  await panel.load(request,active);
  panel.sync(false);
  const grid = document.getElementById('library-grid');
  const select = document.getElementById('library-slot');
  const target = document.getElementById('library-child');
  const childInput = document.getElementById('library-child-name');
  const assign = document.getElementById('library-save');
  assert.equal(grid.children.length,12);
  assert.equal(grid.children[2].children[0].children[0].disabled,true);
  assert.equal(grid.children[2].children[0].children[2].children.length,2);
  await panel.action(request,active,'expand');
  assert.equal(grid.children.length,14);
  assert.equal(select.children.length,15);
  capture = {id:5,status:'armed'};
  select.value='3'; select.listeners.change();
  panel.sync(false);
  assert.equal(assign.disabled,true);
  capture = {id:5,status:'complete',count:667};
  panel.sync(false);
  assert.equal(assign.disabled,false);
  assign.listeners.click();
  assert.deepEqual(invoked.pop(),['save',3,5,0]);
  capture.id=6;
  await panel.action(request,active,'save',3,5,0);
  assert.equal(saves,0);
  capture.id=5;
  await panel.action(request,active,'save',3,5,0);
  assert.equal(saves,1);
  target.value='new'; target.listeners.change();
  assert.equal(assign.disabled,true);
  childInput.value='On'; childInput.listeners.input();
  assert.equal(assign.disabled,false);
  assign.listeners.click();
  assert.deepEqual(invoked.pop(),['add_child',3,5,0,'On']);
  await panel.action(request,active,'add_child',3,5,0,'On');
  capture.id=6;
  await panel.action(request,active,'add_child',3,6,0,'Off');
  assert.equal(stored[0].revision,42);
  assert.equal(children.length,2);
  assert.equal(grid.children[2].children.length,4); // heading, direct, two children
  window.confirm = () => { throw new Error('Unexpected replay confirmation'); };
  await panel.action(request,active,'replay',3,undefined,0);
  await panel.action(request,active,'replay',3,undefined,2);
  assert.deepEqual(replays,[{slot:3,child:0,revision:'42'},{slot:3,child:2,revision:'51'}]);
  window.confirm=()=>true;
  await panel.action(request,active,'save',3,6,1);
  assert.equal(children[0].revision,99);
  await panel.action(request,active,'rename',3,undefined,1);
  assert.equal(children[0].name,'Renamed');
  await panel.action(request,active,'clear',3,undefined,1);
  assert.equal(children.length,1);
  assert.equal(stored[0].revision,42);
});
