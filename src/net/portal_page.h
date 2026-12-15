#pragma once

// Configuration page served at http://192.168.4.1/ in CONFIG mode. Kept in
// flash. Values are edited in the native units the dash stores.
inline constexpr char kPortalPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DIY Dash</title>
<style>
:root{--bg:#07090b;--panel:#11161b;--line:#26303a;--fg:#eef3f8;--muted:#9fb1c3;--accent:#00d5f4;--red:#ff4a4a;--ok:#00eb58}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif;padding:12px 16px 80px}
main{max-width:980px;margin:0 auto;display:flex;flex-direction:column;gap:14px}
h1{margin:0;font-size:22px}h1 b{color:var(--accent)}
nav{display:flex;flex-wrap:wrap;gap:6px}nav button{flex:1 1 auto}
nav button.on{background:var(--accent);color:#000;border-color:var(--accent)}
section{background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:14px 16px;display:flex;flex-direction:column;gap:10px}
h2{margin:0;font-size:12px;letter-spacing:.08em;color:var(--muted);text-transform:uppercase}
label{display:flex;flex-direction:column;gap:4px;font-size:13px;color:var(--muted)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(170px,1fr));gap:10px}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
input,select,button,a.b{background:#0b0f13;color:var(--fg);border:1px solid var(--line);border-radius:6px;padding:7px 9px;font:inherit}
input[type=checkbox]{width:18px;height:18px;padding:0}
button,a.b{cursor:pointer;color:var(--accent);text-decoration:none}button.del{color:var(--red)}
.wrap{overflow-x:auto}table{border-collapse:collapse;width:100%;font-size:13px}
th{color:var(--muted);font-weight:500;text-align:left;padding:4px}td{padding:3px 4px;border-top:1px solid var(--line)}
td input:not([type=checkbox]),td select{width:100%;min-width:64px;padding:4px 5px}
.muted{color:var(--muted)}.n{font-variant-numeric:tabular-nums}
#save{position:fixed;left:0;right:0;bottom:0;background:var(--panel);border-top:1px solid var(--line);padding:10px 16px;display:flex;gap:12px;justify-content:center;align-items:center}
#save button{background:var(--accent);color:#000;border-color:var(--accent);font-weight:600;padding:9px 22px}
#msg.err{color:var(--red)}#msg.ok{color:var(--ok)}
[hidden]{display:none!important}
</style></head><body><main>
<h1><b>DIY Dash</b> CONFIG</h1>
<nav id="tabs"></nav>
<div id="views"></div>
</main>
<div id="save"><span id="msg" class="muted">Loading...</span><button onclick="save()">SAVE TO DASH</button></div>
<script>
const UNITS=['','rpm','bar','','%','°C','V','km/h','','°','ms','g/s','s','m','Hz','g','°','km'];
const TABS=['Status & logs','Data & CAN','Display & units','RPM & shift','Layouts & tiles','Logging','Backup'];
let C=null,K=null,tab=0,edit={page:'dash',layout:0};
const $=(s)=>document.querySelector(s);
function el(t,a={},...k){const e=document.createElement(t);for(const[x,v]of Object.entries(a)){if(x==='on')e.addEventListener(v[0],v[1]);else if(x in e)e[x]=v;else e.setAttribute(x,v)}for(const c of k)e.append(c);return e}
function msg(t,c){const m=$('#msg');m.textContent=t;m.className=c||'muted'}
function field(lbl,input){return el('label',{},lbl,input)}
function num(obj,key,step=1){return el('input',{type:'number',step,value:obj[key],on:['input',e=>obj[key]=Number(e.target.value)]})}
function chk(obj,key){return el('input',{type:'checkbox',checked:!!obj[key],on:['change',e=>obj[key]=e.target.checked]})}
function sel(obj,key,opts){const s=el('select',{on:['change',e=>{const v=e.target.value;obj[key]=v==='true'?true:v==='false'?false:isNaN(v)?v:Number(v)}]});for(const[v,t]of opts)s.append(el('option',{value:v,selected:String(obj[key])===String(v)},t));return s}
function paramOpts(onlySupported){const p=K.parameters.filter(x=>!onlySupported||x.supported);return p.map(x=>[x.id,x.short+(x.supported?'':' (n/a)')])}
function unitOf(id){const p=K.parameters[id];return p?UNITS[p.unit]||'':''}
function mb(b){return (b/1048576).toFixed(1)+' MB'}
function render(){
 $('#tabs').replaceChildren(...TABS.map((t,i)=>el('button',{className:i===tab?'on':'',on:['click',()=>{tab=i;render()}]},t)));
 const v=$('#views');v.replaceChildren();
 [viewStatus,viewCan,viewDisplay,viewShift,viewTiles,viewLogging,viewBackup][tab](v);
}
function viewStatus(v){
 const s=el('section',{},el('h2',{},'Status'));const st=el('div',{className:'muted'},'...');s.append(st);
 fetch('/api/status').then(r=>r.json()).then(x=>st.textContent=x.board+' | '+(x.card?('TF card: '+mb(x.free)+' free of '+mb(x.total)):'No TF card')+' | internal RAM free '+(x.heap/1024).toFixed(0)+' KB');
 const l=el('section',{},el('h2',{},'Logs on the TF card'));const t=el('table');l.append(el('div',{className:'wrap'},t));
 const load=()=>fetch('/api/logs').then(r=>r.json()).then(list=>{t.replaceChildren();list.sort((a,b)=>a.name<b.name?1:-1);
  if(!list.length)t.append(el('tr',{},el('td',{className:'muted'},'No logs yet.')));
  for(const f of list)t.append(el('tr',{},el('td',{},f.name),el('td',{className:'n muted'},mb(f.size)),
   el('td',{},el('a',{className:'b',href:'/logs/'+f.name,download:f.name},'Download')),
   el('td',{},el('button',{className:'del',on:['click',async()=>{if(confirm('Delete '+f.name+'?')){await fetch('/api/logs/'+f.name,{method:'DELETE'});load()}}]},'Delete'))))});
 load();l.append(el('div',{className:'row'},el('button',{on:['click',load]},'Refresh')));
 v.append(s,l,el('p',{className:'muted'},'Press EXIT CONFIG on the dash to resume driving mode. Saved changes appear on the dash after EXIT CONFIG.'));
}
function viewCan(v){
 const c=C.can;const profiles=[['none','none'],...K.profiles.map(p=>[p.id,p.name+' ('+p.bitrate/1000+' kbit/s)'])];
 v.append(el('section',{},el('h2',{},'Data source'),el('div',{className:'grid'},
  field('Source',sel(C,'source',[['demo','DEMO'],['can','CAN']])),
  field('Profile',sel(c,'profile',profiles)),
  field('Bitrate',sel(c,'bitrate',[[125000,'125 kbit/s'],[250000,'250 kbit/s'],[500000,'500 kbit/s'],[1000000,'1000 kbit/s']])),
  field('Timeout ms',num(c,'timeout',100)),
  field('CAN ACK (ECU alone on the bus)',chk(c,'ack')),
  field('RaceChrono BLE',chk(C,'racechrono')))));
}
function viewDisplay(v){
 const u=C.units;
 v.append(el('section',{},el('h2',{},'Display'),el('div',{className:'grid'},
  field('Brightness %',num(C,'brightness')),field('Warning sound',chk(C,'warningSound')),
  field('Endurance trend window',sel(C,'trendWindow',[[5,'5 s'],[10,'10 s'],[15,'15 s'],[20,'20 s']])))),
  el('section',{},el('h2',{},'Units'),el('div',{className:'grid'},
  field('Temperature',sel(u,'temperature',[[0,'°C'],[1,'°F']])),field('Pressure',sel(u,'pressure',[[0,'bar'],[1,'kPa'],[2,'psi']])),
  field('Speed',sel(u,'speed',[[0,'km/h'],[1,'mph']])),field('Mixture',sel(u,'mixture',[[0,'Lambda'],[1,'AFR']])))));
}
function viewShift(v){
 const s=C.shift;
 v.append(el('section',{},el('h2',{},'RPM scale and tachometer bar'),el('div',{className:'grid'},
  field('RPM scale max',num(C,'rpmScaleMax',100)),field('Yellow from',num(s,'start',100)),field('Red from',num(s,'red',100)),
  field('Flash from',num(s,'flash',100)),field('Flash enabled',chk(s,'flashEnabled')))));
}
function viewTiles(v){
 const layouts=K.layouts.map((l,i)=>[i,l.name]);
 const head=el('section',{},el('h2',{},'Active layouts'),el('div',{className:'grid'},
  field('DASH page',sel(C.layouts,'dash',layouts)),field('TRACK page',sel(C.layouts,'track',layouts))));
 const pick=el('div',{className:'grid'},
  field('Edit tiles of page',sel(edit,'page',[['dash','DASH'],['track','TRACK']])),
  field('Layout',sel(edit,'layout',layouts)));
 pick.addEventListener('change',()=>render());
 const tiles=C.banks[edit.page][edit.layout]||[];const opts=K.parameters.map(x=>[x.id,x.short+(x.supported?'':' (n/a)')]);
 const t=el('table',{},el('tr',{},...['Slot','Parameter','Show','Dec.','Warn','Below','Limit','Reset','Delay ms','Bar','Min','Ready','Red','Max','Flag'].map(h=>el('th',{},h))));
 tiles.forEach((x,i)=>{const w=x.w,b=x.bar;const unit=unitOf(x.p);
  t.append(el('tr',{},el('td',{className:'n'},String(i+1)),el('td',{},sel(x,'p',opts)),el('td',{},chk(x,'v')),
   el('td',{},sel(x,'d',[[0,'0'],[1,'1'],[2,'2'],[3,'3']])),el('td',{},chk(w,'on')),el('td',{},chk(w,'below')),
   el('td',{},num(w,'th',0.1)),el('td',{},num(w,'hy',0.1)),el('td',{},num(w,'delay',50)),el('td',{},chk(b,'on')),
   el('td',{},num(b,'min',1)),el('td',{},num(b,'ready',1)),el('td',{},num(b,'red',1)),el('td',{},num(b,'max',1)),
   el('td',{},sel(x,'flag',[[0,'Yellow'],[1,'Green'],[2,'Red']]))));
  t.lastChild.title=unit?('Values in '+unit):'';});
 v.append(head,el('section',{},el('h2',{},'Tiles'),pick,el('div',{className:'wrap'},t),
  el('p',{className:'muted'},'Limits and bar values are in native units (bar, °C, km/h...). Hover a row for its unit.')));
}
function viewLogging(v){
 const g=C.logging;const supported=K.parameters.filter(x=>x.supported);
 const list=el('div',{className:'grid'});
 const box=(p)=>el('label',{className:'row'},el('input',{type:'checkbox',checked:!g.custom||g.selected.includes(p.id),
  on:['change',e=>{if(!g.custom){g.custom=true;g.selected=supported.map(x=>x.id)}g.selected=g.selected.filter(i=>i!==p.id);if(e.target.checked)g.selected.push(p.id)}]}),p.short);
 for(const p of supported)list.append(box(p));
 v.append(el('section',{},el('h2',{},'Automatic start'),el('div',{className:'grid'},
  field('Auto start',chk(g,'autoStart')),field('Parameter',sel(g,'trigger',paramOpts(true))),
  field('Condition',sel(g,'below',[[false,'above'],[true,'below']])),field('Threshold (native unit)',num(g,'threshold',0.1)),
  field('Stop after',sel(g,'stopDelay',[[5,'5 s'],[10,'10 s'],[30,'30 s'],[60,'60 s'],[120,'120 s']])))),
  el('section',{},el('h2',{},'Logged parameters (CSV, 20 Hz)'),el('div',{className:'row'},
   el('button',{on:['click',()=>{g.custom=false;g.selected=[];render()}]},'All supported (default)'),
   el('button',{on:['click',()=>{g.custom=true;g.selected=[];render()}]},'None')),list));
}
function viewBackup(v){
 const t=el('table');
 const load=()=>fetch('/api/backups').then(r=>r.json()).then(list=>{t.replaceChildren();list.sort((a,b)=>a.name<b.name?1:-1);
  if(!list.length)t.append(el('tr',{},el('td',{className:'muted'},'No backups on the TF card.')));
  for(const f of list)t.append(el('tr',{},el('td',{},f.name),el('td',{className:'n muted'},(f.size/1024).toFixed(1)+' KB'),
   el('td',{},el('a',{className:'b',href:'/backups/'+f.name,download:f.name},'Download')),
   el('td',{},el('button',{on:['click',async()=>{if(!confirm('Restore '+f.name+'? Current settings are replaced.'))return;
    const r=await fetch('/api/restore/'+f.name,{method:'POST'});const x=await r.json();if(r.ok){msg('Restored '+f.name,'ok');await loadAll()}else msg(x.error||'Restore failed','err')}]},'Restore'))))});
 const file=el('input',{type:'file',accept:'.json,.jsn,application/json'});
 v.append(el('section',{},el('h2',{},'This browser'),el('div',{className:'row'},
  el('a',{className:'b',href:'/api/config?download=1',download:'diy-dash-config.json'},'Download settings (JSON)'),file,
  el('button',{on:['click',async()=>{if(!file.files.length)return msg('Choose a JSON file first','err');
   const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:await file.files[0].text()});
   const x=await r.json();if(r.ok){msg('Settings uploaded and saved','ok');await loadAll()}else msg(x.error||'Upload failed','err')}]},'Upload and save'))),
  el('section',{},el('h2',{},'Backups on the TF card'),el('div',{className:'row'},
   el('button',{on:['click',async()=>{const r=await fetch('/api/backup',{method:'POST'});const x=await r.json();if(r.ok){msg('Saved '+x.saved,'ok');load()}else msg(x.error||'Backup failed','err')}]},'Save backup to TF card')),
   el('div',{className:'wrap'},t)));
 load();
}
async function loadAll(){C=await (await fetch('/api/config')).json();K=await (await fetch('/api/catalog')).json();render()}
async function save(){msg('Saving...');try{const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(C)});
 const x=await r.json();if(r.ok){msg('Saved. Changes appear on the dash after EXIT CONFIG.','ok');await loadAll()}else msg(x.error||'Save failed','err')}
 catch(e){msg('Dash not reachable','err')}}
loadAll().then(()=>msg('Connected')).catch(()=>msg('Dash not reachable','err'));
</script></body></html>)HTML";
