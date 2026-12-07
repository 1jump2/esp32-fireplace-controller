import assert from 'node:assert/strict';
import test from 'node:test';
import {readFileSync} from 'node:fs';
class Node {
  constructor() { this.children=[]; this.listeners={}; this.value=''; this.textContent=''; }
  addEventListener(type,handler) { this.listeners[type]=handler; }
  append(...nodes) { this.children.push(...nodes); }
  replaceChildren(...nodes) { this.children=nodes; }
  querySelectorAll() { return []; }
}
const nodes=new Map();
globalThis.document={
  getElementById(id) { if (!nodes.has(id)) nodes.set(id,new Node()); return nodes.get(id); },
  createElement() { return new Node(); }
};
const catalog=JSON.parse(readFileSync(new URL('../../src/web/languages/en.json',import.meta.url)));
document.getElementById('interface-messages').content={querySelectorAll:()=>Object.entries(catalog).map(([key,textContent])=>({dataset:{key},textContent}))};
const {createSession}=await import('../../src/web/public/assets/js/session.js');
test('idle has no scheduled reads; capture polls only its status; failure permits manual recovery',async()=>{
  const timers=new Map();
  let nextTimer=0;
  const originalSet=globalThis.setTimeout,originalClear=globalThis.clearTimeout,originalFetch=globalThis.fetch;
  globalThis.setTimeout=(callback,ms)=>{const id=++nextTimer;timers.set(id,{callback,ms});return id;};
  globalThis.clearTimeout=id=>timers.delete(id);
  let capture={id:0,status:'empty'},fail=false;
  const calls=[];
  globalThis.fetch=async(url,options)=>{
    const path=url.replace('/api/v1','');
    calls.push([path,options.method||'GET']);
    if(fail&&path==='/rf/capture') throw Error('network unavailable');
    let body;
    if(path==='/capabilities') body=[];
    else if(path==='/state') body={state:'unknown'};
    else if(path==='/rf/config') body={supported:true,max_power_dbm:10};
    else if(path==='/rf/library') body={available:true,slot_count:12,max_slots:256,max_records:256,slots:[],children:[]};
    else if(path==='/rf/capture') {
      if(options.method==='POST') capture={id:1,status:'calibrating'};
      body=capture;
    } else throw Error('Unexpected '+path);
    return {ok:true,json:async()=>body};
  };
  const session=createSession({apiBase:'/api/v1',pollMs:3000,requestTimeoutMs:10000});
  const el=id=>document.getElementById(id);
  async function poll() {
    assert.equal(timers.size,1);
    const [id,timer]=[...timers][0];
    assert.equal(timer.ms,200);
    timers.delete(id);
    await timer.callback();
  }
  try {
    await session.connect('token');
    assert.equal(timers.size,0);
    assert.equal(el('rf-start').disabled,false);
    calls.length=0;
    await session.rfStart();
    assert.deepEqual(calls,[['/rf/capture','POST']]);
    assert.equal(el('rf-start').disabled,true);
    capture={id:1,status:'armed'};
    await poll();
    assert.equal(el('rf-status').textContent,catalog.rf_armed);
    assert.deepEqual(calls,[['/rf/capture','POST'],['/rf/capture','GET']]);
    capture={id:1,status:'complete',count:667};
    await poll();
    assert.equal(timers.size,0);
    assert.equal(el('rf-replay').disabled,false);
    await session.rfStart();
    fail=true;
    await poll();
    assert.equal(timers.size,0);
    assert.equal(el('rf-refresh').disabled,false);
    assert.equal(el('rf-start').disabled,true);
    fail=false;
    capture={id:1,status:'timeout'};
    await session.rfRefresh();
    assert.equal(timers.size,0);
    assert.equal(el('rf-start').disabled,false);
  } finally {
    session.disconnect();
    globalThis.setTimeout=originalSet;globalThis.clearTimeout=originalClear;globalThis.fetch=originalFetch;
  }
});
