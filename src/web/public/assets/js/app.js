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

async function loadDeviceName(){
  try{
    const response=await fetch(api+'/device/name',{cache:'no-store'});
    if(!response.ok)throw new Error('Device name unavailable');
    const name=await response.text();
    document.title=name;
    byId('device-name').textContent=name;
  }catch(e){
    document.title='Device unavailable';
    byId('device-name').textContent='Device unavailable';
  }
}
loadDeviceName();
