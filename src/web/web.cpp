#include "web.h"

namespace {
const char pageHtml[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Fireplace Controller</title>
<style>
:root{color-scheme:dark light;font-family:system-ui,sans-serif}
body{max-width:38rem;margin:2rem auto;padding:0 1rem}
section{border:1px solid #8886;border-radius:12px;padding:1rem;margin:1rem 0}
h1{font-size:1.6rem}h2{font-size:1.1rem;margin-top:0}
button,input{font:inherit;padding:.7rem;border:1px solid #888;border-radius:8px}
input{box-sizing:border-box;width:100%;margin:.5rem 0}
button{cursor:pointer}button:disabled{opacity:.5;cursor:default}
#controls{display:flex;flex-wrap:wrap;gap:.6rem}
dl{display:grid;grid-template-columns:1fr auto;gap:.6rem}
dd{margin:0;font-weight:600}pre{white-space:pre-wrap;overflow-wrap:anywhere}
small{display:block;margin-top:.6rem}#message{min-height:1.5em}
</style>
</head>
<body>
<h1>Fireplace Controller</h1>
<section>
<h2>Access</h2>
<form id="access">
<label for="token">API access token</label>
<input id="token" type="password" autocomplete="off" required minlength="32">
<button type="submit">Connect</button>
<button type="button" id="disconnect">Disconnect</button>
</form>
<small>Use only on a trusted isolated network. This connection is not encrypted.</small>
</section>
<section>
<h2>Appliance state</h2>
<dl>
<dt>Observed power</dt><dd id="state">UNKNOWN</dd>
<dt>Requested power</dt><dd id="requested">UNKNOWN</dd>
<dt>Last transmitted power</dt><dd id="transmitted">UNKNOWN</dd>
<dt>Heating</dt><dd id="heating">UNKNOWN</dd>
</dl>
<small>Radio transmission is not confirmation of appliance operation.</small>
</section>
<section>
<h2>Controls</h2>
<div id="controls">Connect to load supported commands.</div>
<p id="message" role="status" aria-live="polite"></p>
</section>
<section>
<h2>Diagnostics</h2>
<button id="diagnostics" disabled>Refresh diagnostics</button>
<pre id="details"></pre>
</section>
<script>
'use strict';
const api='/api/v1';
const byId=id=>document.getElementById(id);
const fields=['state','requested','transmitted','heating'];
let token='', generation=0, busy=false, timer;
function message(text){byId('message').textContent=text;}
function lock(value){
  busy=value;
  for(const b of byId('controls').querySelectorAll('button')) b.disabled=value;
}
function disconnect(){
  generation++; token=''; clearTimeout(timer);
  byId('token').value=''; byId('controls').textContent='Connect to load supported commands.';
  byId('diagnostics').disabled=true; byId('details').textContent='';
  for(const field of fields) byId(field).textContent='UNKNOWN';
  busy=false;
}
async function request(path, options={}){
  const response=await fetch(api+path,{...options,cache:'no-store',headers:{
    Authorization:'Bearer '+token,...options.headers}});
  const data=await response.json();
  if(!response.ok) throw new Error(data.error||('HTTP '+response.status));
  return data;
}
async function refresh(session){
  const state=await request('/state');
  if(session!==generation)return;
  for(const field of fields)byId(field).textContent=state[field]||'UNKNOWN';
}
async function poll(session){
  if(session!==generation)return;
  try{if(!busy)await refresh(session);}
  catch(e){if(session===generation){disconnect();message('Connection lost: '+e.message);}return;}
  if(session===generation)timer=setTimeout(()=>poll(session),3000);
}
async function execute(command,session){
  if(busy||session!==generation)return;
  lock(true);
  try{
    await request('/commands',{method:'POST',headers:{'Content-Type':'text/plain'},body:command});
    if(session!==generation)return;
    message(command+' transmitted; appliance state unconfirmed.');
    await refresh(session);
  }catch(e){
    if(session===generation)message('Command outcome uncertain or rejected: '+e.message+'. No automatic retry.');
  }finally{if(session===generation)lock(false);}
}
byId('access').addEventListener('submit',async event=>{
  event.preventDefault();
  const supplied=byId('token').value;
  disconnect();token=supplied;
  const session=generation;
  try{
    const commands=await request('/capabilities');
    await refresh(session);
    if(session!==generation)return;
    const controls=byId('controls');controls.textContent='';
    for(const command of commands){
      const button=document.createElement('button');
      button.textContent=command;
      button.addEventListener('click',()=>execute(command,session));
      controls.append(button);
    }
    byId('diagnostics').disabled=false;
    message('Connected');timer=setTimeout(()=>poll(session),3000);
  }catch(e){if(session===generation){disconnect();message(e.message);}}
});
byId('disconnect').addEventListener('click',()=>{disconnect();message('Disconnected');});
byId('diagnostics').addEventListener('click',async()=>{
  const session=generation;
  try{
    const data=await request('/diagnostics');
    if(session===generation)byId('details').textContent=JSON.stringify(data,null,2);
  }catch(e){if(session===generation)message(e.message);}
});
</script>
</body>
</html>)HTML";
}
String Web::page() { return String(FPSTR(pageHtml)); }
