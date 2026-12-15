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
label.row{flex-direction:row;color:var(--fg);font-size:14px}
input,select,button,a.b{background:#0b0f13;color:var(--fg);border:1px solid var(--line);border-radius:6px;padding:7px 9px;font:inherit}
input[type=checkbox]{width:18px;height:18px;padding:0}
button,a.b{cursor:pointer;color:var(--accent);text-decoration:none}button.del{color:var(--red)}
.wrap{overflow-x:auto}table{border-collapse:collapse;width:100%;font-size:13px}
th{color:var(--muted);font-weight:500;text-align:left;padding:4px}td{padding:3px 4px;border-top:1px solid var(--line)}
td input:not([type=checkbox]),td select{width:100%;min-width:64px;padding:4px 5px}
td select.param{min-width:160px}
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
const TABS=['Status & logs','Data & CAN','Custom CAN','Display & units','RPM & shift','Layouts & tiles','Logging','Backup'];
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
 [viewStatus,viewCan,viewCustom,viewDisplay,viewShift,viewTiles,viewLogging,viewBackup][tab](v);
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
 if(C.customProfile&&!K.profiles.some(p=>p.id==='custom'))profiles.push(['custom','CUSTOM (save to activate)']);
 v.append(el('section',{},el('h2',{},'Data source'),el('div',{className:'grid'},
  field('Source',sel(C,'source',[['demo','DEMO'],['can','CAN']])),
  field('Profile',sel(c,'profile',profiles)),
  field('Bitrate',sel(c,'bitrate',[[125000,'125 kbit/s'],[250000,'250 kbit/s'],[500000,'500 kbit/s'],[1000000,'1000 kbit/s']])),
  field('Timeout ms',num(c,'timeout',100)),
  field('CAN ACK (ECU alone on the bus)',chk(c,'ack')),
  field('RaceChrono BLE',chk(C,'racechrono')))));
}
function hex(obj,key){return el('input',{value:Number(obj[key]).toString(16).toUpperCase(),size:8,on:['input',e=>{const n=parseInt(e.target.value,16);if(!isNaN(n))obj[key]=n}]})}
function newSignal(){return {id:0x100,ext:false,dlc:8,p:0,byte:0,type:0,big:false,flag:false,bit:0,inv:false,timeout:500,scale:1,offset:0,min:-100000,max:100000}}
function viewCustom(v){
 const top=el('section',{},el('h2',{},'Custom CAN profile'),
  el('p',{className:'muted'},'Up to 16 frames and 48 signals, 11- or 29-bit IDs (hex). Value = raw x scale + offset. Flags read one bit. Select CUSTOM in Data & CAN to use it.'));
 const from=el('select');for(const p of K.profiles.filter(p=>p.id!=='custom'))from.append(el('option',{value:p.id},p.name));
 top.append(el('div',{className:'row'},el('span',{className:'muted'},'Copy from'),from,el('button',{on:['click',async()=>{
  if(C.customProfile&&!confirm('Replace the current CUSTOM profile?'))return;
  const r=await fetch('/api/profile/copy/'+from.value);const x=await r.json();if(!r.ok)return msg(x.error||'Copy failed','err');
  const skipped=x.skipped;delete x.skipped;C.customProfile=x;msg(skipped?('Copied, '+skipped+' signals not supported were skipped'):'Copied. Press SAVE TO DASH.','ok');render()}]},'Copy'),
  C.customProfile?el('button',{className:'del',on:['click',()=>{if(confirm('Clear all signals?')){C.customProfile.signals=[];render()}}]},'Clear'):
   el('button',{on:['click',()=>{C.customProfile={name:'CUSTOM',bitrate:500000,signals:[newSignal()]};render()}]},'Create empty')));
 v.append(top);
 const P=C.customProfile;if(!P)return;
 v.append(el('section',{},el('div',{className:'grid'},
  field('Name',el('input',{value:P.name,maxLength:23,on:['input',e=>P.name=e.target.value]})),
  field('Bitrate',sel(P,'bitrate',[[125000,'125 kbit/s'],[250000,'250 kbit/s'],[500000,'500 kbit/s'],[1000000,'1000 kbit/s']])))));
 const types=[[0,'U8'],[1,'S8'],[2,'U16'],[3,'S16'],[4,'U32'],[5,'S32']];
 const t=el('table',{},el('tr',{},...['#','CAN ID','29-bit','DLC','Byte','Type','Big end.','Parameter','Flag','Bit','Inv.','Scale','Offset','Min','Max','Timeout ms',''].map(h=>el('th',{},h))));
 P.signals.forEach((s,i)=>t.append(el('tr',{},el('td',{className:'n'},String(i+1)),el('td',{},hex(s,'id')),el('td',{},chk(s,'ext')),
  el('td',{},sel(s,'dlc',[1,2,3,4,5,6,7,8].map(n=>[n,String(n)]))),el('td',{},sel(s,'byte',[0,1,2,3,4,5,6,7].map(n=>[n,String(n)]))),
  el('td',{},sel(s,'type',types)),el('td',{},chk(s,'big')),el('td',{},Object.assign(sel(s,'p',K.parameters.map(x=>[x.id,x.short])),{className:'param'})),
  el('td',{},chk(s,'flag')),el('td',{},num(s,'bit')),el('td',{},chk(s,'inv')),el('td',{},num(s,'scale','any')),el('td',{},num(s,'offset','any')),
  el('td',{},num(s,'min','any')),el('td',{},num(s,'max','any')),el('td',{},num(s,'timeout',50)),
  el('td',{},el('button',{className:'del',on:['click',()=>{P.signals.splice(i,1);render()}]},'x')))));
 v.append(el('section',{},el('h2',{},'Signals ('+P.signals.length+' / 48)'),el('div',{className:'wrap'},t),
  el('div',{className:'row'},el('button',{on:['click',()=>{if(P.signals.length>=48)return msg('48 signals maximum','err');
   const last=P.signals[P.signals.length-1];const s=newSignal();if(last){s.id=last.id;s.ext=last.ext;s.dlc=last.dlc}P.signals.push(s);render()}]},'Add signal'))));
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
  const ps=sel(x,'p',opts);ps.className='param';
  t.append(el('tr',{},el('td',{className:'n'},String(i+1)),el('td',{},ps),el('td',{},chk(x,'v')),
   el('td',{},sel(x,'d',[[0,'0'],[1,'1'],[2,'2'],[3,'3']])),el('td',{},chk(w,'on')),el('td',{},chk(w,'below')),
   el('td',{},num(w,'th',0.1)),el('td',{},num(w,'hy',0.1)),el('td',{},num(w,'delay',50)),el('td',{},chk(b,'on')),
   el('td',{},num(b,'min',1)),el('td',{},num(b,'ready',1)),el('td',{},num(b,'red',1)),el('td',{},num(b,'max',1)),
   el('td',{},sel(x,'flag',[[0,'Yellow'],[1,'Green'],[2,'Red']]))));
  t.lastChild.title=unit?('Values in '+unit):'';});
 v.append(head,el('section',{},el('h2',{},'Tiles'),pick,el('div',{className:'wrap'},t),
  el('p',{className:'muted'},'Limits and bar values are in native units (bar, °C, km/h...). Hover a row for its unit.')));
}
function viewLogging(v){
 const g=C.logging;const order=K.logOrder.map(i=>K.parameters[i]);
 const shown=edit.allLog?K.parameters:order;
 const isOn=(p)=>g.custom?g.selected.includes(p.id):p.source!=='N/A';
 const makeCustom=()=>{if(!g.custom){g.custom=true;g.selected=order.map(x=>x.id)}};
 const groups={};for(const p of shown)(groups[p.source]=groups[p.source]||[]).push(p);
 const names={CAN:'From the CAN profile',DEMO:'DEMO data',RC:'RaceChrono (GPS, laps)',ODO:'Odometer and trips','N/A':'Not provided now (logged as empty columns)'};
 const lists=[];
 for(const key of ['CAN','DEMO','RC','ODO','N/A']){const items=groups[key];if(!items)continue;
  const list=el('div',{className:'grid'});
  for(const p of items)list.append(el('label',{className:'row'},el('input',{type:'checkbox',checked:isOn(p),
   on:['change',e=>{makeCustom();g.selected=g.selected.filter(i=>i!==p.id);if(e.target.checked)g.selected.push(p.id);render()}]}),p.short));
  lists.push(el('h2',{},names[key]+' ('+items.length+')'),list);}
 const count=g.custom?g.selected.length:order.length;
 v.append(el('section',{},el('h2',{},'Automatic start'),el('div',{className:'grid'},
  field('Auto start',chk(g,'autoStart')),field('Parameter',sel(g,'trigger',order.map(p=>[p.id,p.short+' ('+p.source+')']))),
  field('Condition',sel(g,'below',[[false,'above'],[true,'below']])),field('Threshold (native unit)',num(g,'threshold',0.1)),
  field('Stop after',sel(g,'stopDelay',[[5,'5 s'],[10,'10 s'],[30,'30 s'],[60,'60 s'],[120,'120 s']])))),
  el('section',{},el('h2',{},'Logged parameters (CSV, 20 Hz): '+count+(g.custom?' selected by hand':' = all available')),
   el('div',{className:'row'},
    el('button',{on:['click',()=>{g.custom=false;g.selected=[];render()}]},'All available (default)'),
    el('button',{on:['click',()=>{g.custom=true;g.selected=[];render()}]},'None'),
    el('label',{className:'row'},el('input',{type:'checkbox',checked:!!edit.allLog,on:['change',e=>{edit.allLog=e.target.checked;render()}]}),'Show all parameters')),
   el('p',{className:'muted'},'Columns follow the source order: CAN profile (incl. CUSTOM) or DEMO, RaceChrono, odometer. Parameters not provided now stay empty in the CSV.'),
   ...lists));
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
