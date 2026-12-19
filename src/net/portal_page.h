#pragma once

// Configuration page served at http://192.168.4.1/ in CONFIG mode. Kept in
// flash. Simple mode by default; Advanced shows every setting. Values are
// shown in the units chosen for the dash and stored natively.
inline constexpr char kPortalPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DIY Dash</title>
<style>
:root{--bg:#07090b;--panel:#11161b;--panel2:#0b0f13;--line:#26303a;--fg:#eef3f8;--muted:#9fb1c3;--accent:#00d5f4;--red:#ff4a4a;--ok:#00eb58;--warn:#eeef00}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,sans-serif;padding:12px 16px 90px}
main{max-width:1000px;margin:0 auto;display:flex;flex-direction:column;gap:14px}
header{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between}
h1{margin:0;font-size:22px}h1 b{color:var(--accent)}
.mode{display:flex;border:1px solid var(--line);border-radius:8px;overflow:hidden}
.mode button{border:0;border-radius:0;padding:7px 14px}.mode button.on{background:var(--accent);color:#000}
nav{display:flex;flex-wrap:wrap;gap:6px}nav button{flex:1 1 auto}
nav button.on{background:var(--accent);color:#000;border-color:var(--accent)}
section{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:16px;display:flex;flex-direction:column;gap:12px}
h2{margin:0;font-size:18px}h3{margin:0;font-size:13px;letter-spacing:.08em;color:var(--muted);text-transform:uppercase}
p{margin:0}.muted{color:var(--muted)}.small{font-size:13px}
label{display:flex;flex-direction:column;gap:4px;font-size:13px;color:var(--muted)}
label.row{flex-direction:row;color:var(--fg);font-size:14px;align-items:center}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(180px,1fr));gap:10px}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
input,select,button,a.b{background:var(--panel2);color:var(--fg);border:1px solid var(--line);border-radius:8px;padding:8px 10px;font:inherit}
input[type=checkbox],input[type=radio]{width:18px;height:18px;padding:0;accent-color:var(--accent)}
input[type=range]{padding:0;accent-color:var(--accent)}
button,a.b{cursor:pointer;color:var(--accent);text-decoration:none}button.primary{background:var(--accent);color:#000;border-color:var(--accent);font-weight:600}
button.del{color:var(--red)}button:disabled{opacity:.4;cursor:default}
.cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(210px,1fr));gap:10px}
.card{background:var(--panel2);border:1px solid var(--line);border-radius:10px;padding:12px;cursor:pointer;display:flex;flex-direction:column;gap:6px;text-align:left;color:var(--fg)}
.card.on{border-color:var(--accent);box-shadow:0 0 0 1px var(--accent) inset}.card b{font-size:15px}
.screen{position:relative;width:100%;aspect-ratio:800/480;background:#000 center/100% 100% no-repeat;border:1px solid var(--line);border-radius:8px;overflow:hidden}
.screen .t{position:absolute;border:2px solid rgba(0,213,244,.55);border-radius:5px;background:rgba(0,0,0,.78);display:flex;flex-direction:column;align-items:center;justify-content:center;font-size:clamp(9px,1.5vw,14px);font-weight:600;cursor:pointer;text-align:center;padding:2px;overflow:hidden}
.screen .t:hover{background:rgba(0,0,0,.35)}
.screen .t i{font-style:normal;color:var(--muted);font-size:.75em}
.screen .t.off{opacity:.55;border-style:dashed;border-color:#707780}.screen .t.sel{border-color:var(--accent);box-shadow:0 0 0 2px var(--accent) inset}
.screen .t.warn{color:var(--warn)}
.mini .t{display:none}.mini{cursor:pointer}
.steps{display:flex;gap:6px;flex-wrap:wrap}.steps span{padding:4px 10px;border-radius:20px;border:1px solid var(--line);color:var(--muted);font-size:13px}
.steps span.on{border-color:var(--accent);color:var(--accent)}
.wrap{overflow-x:auto}table{border-collapse:collapse;width:100%;font-size:13px}
th{color:var(--muted);font-weight:500;text-align:left;padding:4px}td{padding:4px;border-top:1px solid var(--line)}
td input:not([type=checkbox]),td select{width:100%;min-width:64px;padding:4px 5px}
select.param{min-width:160px}.n{font-variant-numeric:tabular-nums}
.note{border-left:3px solid var(--accent);padding:6px 10px;background:var(--panel2);border-radius:4px;font-size:13px;color:var(--muted)}
.note.warn{border-color:var(--warn)}
.badge{display:inline-block;width:max-content;border:1px solid var(--line);border-radius:999px;padding:2px 7px;font-size:11px;letter-spacing:.04em;color:var(--muted)}
.badge.warn{border-color:var(--warn);color:var(--warn)}.badge.active{border-color:var(--red);color:var(--red)}
#save{position:fixed;left:0;right:0;bottom:0;background:var(--panel);border-top:1px solid var(--line);padding:10px 16px;display:flex;gap:12px;justify-content:center;align-items:center;flex-wrap:wrap}
#msg.err{color:var(--red)}#msg.ok{color:var(--ok)}#msg.dirty{color:var(--warn)}
[hidden]{display:none!important}
</style></head><body><main>
<header><h1><b>DIY Dash</b> setup</h1>
<div class="mode"><button id="m-simple">Simple</button><button id="m-adv">Advanced</button></div></header>
<nav id="tabs"></nav>
<div id="views"></div>
</main>
<div id="save"><span id="msg" class="muted">Loading...</span><button class="primary" onclick="save()">SAVE TO DASH</button></div>
<script>
const UNITS=['','rpm','bar','lambda','%','°C','V','km/h','','deg','ms','g/s','s','m','Hz','g','deg','km'];
let C=null,K=null,S={},saved='',tab='home',adv=false,step=0,ui={page:'dash',slot:0,layout:null,allLog:false};
try{adv=localStorage.getItem('dd-adv')==='1'}catch(e){}
const $=(s)=>document.querySelector(s);
function el(t,a={},...k){const e=document.createElement(t);for(const[x,v]of Object.entries(a)){if(x==='on')e.addEventListener(v[0],v[1]);else if(x in e)e[x]=v;else e.setAttribute(x,v)}for(const c of k)if(c!=null)e.append(c);return e}
function msg(t,c){const m=$('#msg');m.textContent=t;m.className=c||'muted'}
async function api(url,options){const r=await fetch(url,options);const text=await r.text();let data={};
 try{data=text?JSON.parse(text):{}}catch(e){if(r.ok)throw new Error('Invalid response from dash')}
 if(!r.ok)throw new Error(data.error||('Request failed ('+r.status+')'));return data}
function dirty(){const d=JSON.stringify(C)!==saved;if(d)msg('Unsaved changes','dirty');else msg('All changes saved','ok');return d}
function changed(){dirty()}
function field(lbl,input,help){return el('label',{},lbl,input,help?el('span',{className:'small muted'},help):null)}
function chk(obj,key,text,after){const i=el('input',{type:'checkbox',checked:!!obj[key],on:['change',e=>{obj[key]=e.target.checked;changed();if(after)after()}]});return text?el('label',{className:'row'},i,text):i}
function sel(obj,key,opts,after){const s=el('select',{on:['change',e=>{const v=e.target.value;obj[key]=v==='true'?true:v==='false'?false:isNaN(v)?v:Number(v);changed();if(after)after()}]});
 for(const o of opts){if(o.group){const g=el('optgroup',{label:o.group});for(const[v,t]of o.items)g.append(el('option',{value:v,selected:String(obj[key])===String(v)},t));s.append(g)}else s.append(el('option',{value:o[0],selected:String(obj[key])===String(o[0])},o[1]))}return s}
function num(obj,key,step=1,after){return el('input',{type:'number',step,value:obj[key],on:['input',e=>{obj[key]=Number(e.target.value);changed();if(after)after()}]})}
let radioId=0;
function radios(obj,key,opts,after){const name='r'+(radioId++);return el('div',{className:'row'},...opts.map(([v,t])=>el('label',{className:'row'},el('input',{type:'radio',name,checked:obj[key]===v,on:['change',()=>{obj[key]=v;changed();if(after)after()}]}),t)))}
// Units: values are stored natively (bar, °C, km/h, lambda) and shown in the dash units.
function conv(pid){const p=K.parameters[pid];const u=p?p.unit:0;const U=C.units;
 if(u===5&&U.temperature===1)return{k:1.8,o:32,unit:'°F'};
 if(u===2&&U.pressure===1)return{k:100,o:0,unit:'kPa'};if(u===2&&U.pressure===2)return{k:14.5037738,o:0,unit:'psi'};
 if(u===7&&U.speed===1)return{k:0.621371192,o:0,unit:'mph'};if(u===17&&U.speed===1)return{k:0.621371192,o:0,unit:'mi'};
 if(u===3&&U.mixture===1)return{k:U.stoich||14.7,o:0,unit:'AFR'};return{k:1,o:0,unit:UNITS[u]||''}}
function round(v){return Math.round(v*100)/100}
function unum(obj,key,pid,delta){const c=conv(pid);const show=v=>round(delta?v*c.k:v*c.k+c.o);
 const i=el('input',{type:'number',step:'any',value:show(obj[key]),on:['input',e=>{const v=Number(e.target.value);obj[key]=delta?v/c.k:(v-c.o)/c.k;changed()}]});
 return el('span',{className:'row'},i,el('span',{className:'muted'},c.unit))}
function pname(id){const p=K.parameters[id];return p?p.short:'?'}
function sourceName(t){return {CAN:'From chassis or ECU',DEMO:'Demo data',RC:'RaceChrono phone app',ODO:'Odometer','N/A':'Not provided now'}[t]||t}
function paramOptions(){const groups={};for(const p of K.parameters)(groups[p.source]=groups[p.source]||[]).push([p.id,p.short+'  -  '+p.name]);
 return ['CAN','DEMO','RC','ODO','N/A'].filter(g=>groups[g]).map(g=>({group:sourceName(g),items:groups[g]}))}
const PRESETS={'OIL PRESS':['Low oil pressure',true,1.0,0.2],'COOLANT':['Hot coolant',false,105,3],'OIL TEMP':['Hot oil',false,125,3],
 'BATTERY':['Low battery',true,12.0,0.3],'FUEL PRESS':['Low fuel pressure',true,2.5,0.2],'IAT':['Hot intake air',false,60,3],'EGT 1':['High exhaust temperature',false,950,20],'RPM':['Over-rev',false,7000,200]};
function tabs(){const t=[['home','Home'],['wizard','Quick setup'],['screens','Screens'],['engine','Engine data'],['display','Display'],['logging','Logging'],['files','Files']];
 if(adv)t.splice(4,0,['custom','Custom CAN']);return t}
function render(){
 $('#m-simple').className=adv?'':'on';$('#m-adv').className=adv?'on':'';
 $('#tabs').replaceChildren(...tabs().map(([k,t])=>el('button',{className:k===tab?'on':'',on:['click',()=>{tab=k;render()}]},t)));
 const v=$('#views');v.replaceChildren();
 ({home:viewHome,wizard:viewWizard,screens:viewScreens,engine:viewEngine,custom:viewCustom,display:viewDisplay,logging:viewLogging,files:viewFiles})[tab](v);
}
$('#m-simple').onclick=()=>{adv=false;try{localStorage.setItem('dd-adv','0')}catch(e){}if(tab==='custom')tab='home';render()};
$('#m-adv').onclick=()=>{adv=true;try{localStorage.setItem('dd-adv','1')}catch(e){}render()};
function mb(b){return b>=1e9?(b/1e9).toFixed(1)+' GB':(b/1048576).toFixed(1)+' MB'}
function profileName(id){const p=K.profiles.find(x=>x.id===id);return p?p.name:'none'}
function confirmConfigReplacement(config,label){const p=config&&config.can?K.profiles.find(x=>x.id===config.can.profile):null;
 if(p&&p.transmits&&!confirm(label+' selects '+p.name+', which actively sends diagnostic requests to the ECU. Continue?'))return false;
 return confirm(label+' Current settings are replaced.');}
// ---------- Home ----------
function viewHome(v){
 v.append(el('section',{},el('h2',{},'Welcome'),
  el('p',{},'This page sets up your dash. Choose what to change below, then press SAVE TO DASH. Changes appear on the dash after you press EXIT CONFIG on its screen.'),
  el('div',{className:'cards'},
   el('div',{className:'card',on:['click',()=>{tab='wizard';step=0;render()}]},el('b',{},'Quick setup'),el('span',{className:'muted small'},'Five short steps: your ECU, units, screens and logging.')),
   el('div',{className:'card',on:['click',()=>{tab='screens';render()}]},el('b',{},'Edit screens'),el('span',{className:'muted small'},'Pick a look and choose what each tile shows.')),
   el('div',{className:'card',on:['click',()=>{tab='files';render()}]},el('b',{},'Download logs'),el('span',{className:'muted small'},'Get CSV logs from the TF card.')))),
  el('section',{},el('h3',{},'Dash status'),el('div',{className:'grid'},
   el('div',{},el('div',{className:'muted small'},'Board'),el('b',{},S.board||'-')),
   el('div',{},el('div',{className:'muted small'},'Data'),el('b',{},C.source==='can'?'CAN: '+profileName(C.can.profile):'Demo data')),
   el('div',{},el('div',{className:'muted small'},'Screens'),el('b',{},K.layouts[C.layouts.dash].name+' / '+K.layouts[C.layouts.track].name)),
   el('div',{},el('div',{className:'muted small'},'TF card'),el('b',{},S.card?mb(S.free)+' free':'No card')))));
}
// ---------- Quick setup ----------
const STEPS=['Engine data','Units','Screens','Logging','Finish'];
function viewWizard(v){
 v.append(el('div',{className:'steps'},...STEPS.map((s,i)=>el('span',{className:i===step?'on':''},(i+1)+'. '+s))));
 const box=el('section');v.append(box);
 [engineChoice,unitsChoice,screensChoice,loggingChoice,finish][step](box);
 v.append(el('div',{className:'row'},step>0?el('button',{on:['click',()=>{step--;render()}]},'< Back'):null,
  step<STEPS.length-1?el('button',{className:'primary',on:['click',()=>{step++;render()}]},'Next >'):null));
}
function finish(box){const g=C.logging;
 const description=(id,below,threshold)=>{const c=conv(id);return pname(id)+(below?' below ':' above ')+round(threshold*c.k+c.o)+' '+c.unit};
 box.append(el('h2',{},'Ready to save'),el('p',{},'Data: '+(C.source==='can'?profileName(C.can.profile)+' at '+C.can.bitrate/1000+' kbit/s':'demo data')),
  el('p',{},'DASH screen: '+K.layouts[C.layouts.dash].name+', TRACK screen: '+K.layouts[C.layouts.track].name),
  el('p',{},g.autoStart?'Logging starts when '+description(g.trigger,g.below,g.threshold)+(g.combine?(g.combine===1?' AND ':' OR ')+description(g.secondTrigger,g.secondBelow,g.secondThreshold):'')+'.':'Logging starts only when you press START LOG.'),
  el('button',{className:'primary',on:['click',save]},'Save to dash'));
}
// ---------- Engine data ----------
function engineChoice(box){
 box.append(el('h2',{},'Where does the dash get its data?'),
  el('div',{className:'cards'},
   el('div',{className:'card'+(C.source==='demo'?' on':''),on:['click',()=>{C.source='demo';changed();render()}]},el('b',{},'Demo data'),el('span',{className:'muted small'},'Moving test values. Good for trying the screens.')),
   el('div',{className:'card'+(C.source==='can'?' on':''),on:['click',()=>{C.source='can';changed();render()}]},el('b',{},'My car / ECU (CAN)'),el('span',{className:'muted small'},'Live values from the engine computer over CAN.'))));
 if(C.source!=='can')return;
 const c=C.can, chassis=K.profiles.filter(x=>x.chassis), both=c.mode===1||c.mode===4;
 const modes=[[1,'Direct PT-CAN'],[2,'Direct ECU CAN'],[3,'OBD / Diagnostics (TX)'],[4,'Custom CAN']];
 if(!c.mode)modes.unshift([0,'Single (legacy)']);
 const clear=()=>{c.profile='none';c.offset=0;c.rules=[]};
 const allow=p=>!c.mode?p.id===c.profile:(c.mode===3?p.transmits:c.mode===4?p.id==='custom':!p.chassis&&!p.transmits&&p.id!=='custom');
 box.append(el('div',{className:'grid'},
 field('Connection',sel(c,'mode',modes,()=>{clear();c.chassis='none';c.bitrate=500000;c.ack=false;render()})),
 both?field('Chassis',sel(c,'chassis',[['none','OFF'],...chassis.map(p=>[p.id,p.name])],()=>{if(c.chassis!=='none')c.bitrate=500000;render()})):null,
 field('Data priority',sel(c,'priority',[[0,'Automatic'],[1,'Chassis first'],[2,'ECU first']]))),
 el('p',{className:'note'},'One physical CAN bus. Never bridge separate networks. Save changes to update the live monitor.'),
 el('button',{on:['click',()=>{clear();changed();render()}]},'Engine ECU OFF'));
 const choose=p=>{if(p.transmits&&C.can.profile!==p.id&&!confirm('This experimental profile actively sends diagnostic requests to the ECU. Use it only with the correct vehicle. Continue?'))return;
  if(C.can.profile!==p.id){C.can.offset=0;C.can.rules=[]}C.can.profile=p.id;C.can.bitrate=c.chassis==='none'?p.bitrate:500000;changed();render()};
 const cards=K.profiles.filter(allow).map(p=>el('div',{className:'card'+(C.can.profile===p.id?' on':''),on:['click',()=>choose(p)]},
  el('b',{},p.name),el('span',{className:'muted small'},p.bitrate/1000+' kbit/s'+(p.id==='custom'?' - your own definition':'')),
  p.verification==='experimental'?el('span',{className:'badge warn'},'EXPERIMENTAL'):null,
  p.transmits?el('span',{className:'badge active'},'ACTIVE ECU POLLING'):null,
  p.note?el('span',{className:'muted small'},p.note):null));
 const selected=K.profiles.find(p=>p.id===C.can.profile);
 if(selected&&selected.bitrate!==c.bitrate)box.append(el('p',{className:'note warn'},'Configure the transmitter for '+c.bitrate/1000+' kbit/s. Its default differs.'));
 box.append(el('h3',{},'Engine ECU'),el('div',{className:'cards'},...cards),
  el('p',{className:'note'+(selected&&selected.transmits?' warn':'')},selected&&selected.transmits?
   'This profile transmits diagnostic requests through the OBD/CAN connection. It is not listen-only.':
   'Passive reception. Both sources must use the selected bitrate.'));
}
function canMapping(v){
 const c=C.can,p=K.profiles.find(x=>x.id===c.profile);
 if(!p?.frames?.length)return;
 const box=el('section'),grid=el('div',{className:'grid'}),off=4294967295;
 const hex=n=>(n<0?'-':'')+'0x'+Math.abs(n).toString(16).toUpperCase();
 const update=()=>{changed();render()};
 function input(value,set){const e=el('input',{value,on:['change',()=>{
  const s=e.value.trim();if(!/^-?(0x)?[0-9a-f]{1,8}$/i.test(s)){e.value=value;return}
  set(parseInt(s,16));update()}]});return e}
 grid.append(field('Offset (signed HEX)',input(hex(c.offset),n=>c.offset=n)));
 if(p.base>=0)grid.append(field('Base ID (HEX)',input(hex(p.base+c.offset),n=>c.offset=n-p.base),'Original '+hex(p.base)));
 box.append(el('h3',{},'Receive IDs'),grid,el('p',{},'Fixed IDs ignore the offset. Up to 16 overrides.'),
 el('button',{on:['click',()=>{c.offset=0;c.rules=[];update()}]},'Restore original IDs'));
 const rows=el('div',{className:'grid'}),used=new Set((K.profiles.find(x=>x.id===c.chassis)?.frames||[]).map(id=>'false-'+id));
 for(const source of new Set(p.frames)){
  const ext=source>=2147483648,id=source&0x1fffffff,r=c.rules.find(x=>x.source===source),n=r?r.target:id+c.offset;
  const disabled=r&&n===off,key=ext+'-'+n;
  const shared=c.chassis==='bmw_e46_can'&&c.profile==='bmw_ms43_stock'&&id===n;
  const bad=!disabled&&(n<0||n>(ext?0x1fffffff:0x7ff)||(used.has(key)&&!shared));if(!disabled)used.add(key);
  function set(target){c.rules=c.rules.filter(x=>x.source!==source);if(target!=null)c.rules.push({source,target})}
  const row=el('div',{},el('b',{},hex(id)+(ext?' EXT':'')+' → '+(disabled?'OFF':hex(n))+(bad?' INVALID':'')));
  if(!disabled)row.append(input(hex(n),set));
  if(r)row.append(el('button',{on:['click',()=>{set(null);update()}]},'Follow offset'));
  if(!disabled)row.append(el('button',{on:['click',()=>{set(off);update()}]},'Disable'));
  rows.append(row)
 }
 box.append(rows);v.append(box)
}
function monitorView(v){
 const details=el('details'),head=el('summary',{},'CAN monitor · saved configuration'),out=el('div');
 details.append(head,out);v.append(el('section',{},details));
 let busy=false,timer;
 async function refresh(){
  if(!details.open||!details.isConnected||busy)return;
  busy=true;
  try{
   const m=await api('/api/can'),list=el('div');
   const active=bit=>m.active.flatMap((mask,i)=>mask&bit?[pname(i)]:[]);
   for(const [bit,label] of [[1,'Chassis'],[2,'ECU']]){
    const names=active(bit);list.append(el('p',{},el('b',{},label+' · '+names.length+' active '),names.join(', ')||'No live channels'))
   }
   list.append(el('p',{},'Received '+m.total+' · Untracked '+m.overflow));
   const table=el('table',{},el('tr',{},...['ID','DLC','Hz','RX','Match','Age ms'].map(x=>el('th',{},x))));
   for(const [id,ext,dlc,count,hz,tag,age] of m.rows)
    table.append(el('tr',{},...['0x'+id.toString(16).toUpperCase()+(ext?' EXT':''),dlc,hz,count,['—','Chassis','ECU','OBD','Shared'][tag],age].map(x=>el('td',{},String(x)))));
   list.append(table);out.replaceChildren(list)
  }catch(e){out.textContent=e.message}
  finally{busy=false;if(details.open&&details.isConnected)timer=setTimeout(refresh,1000)}
 }
 details.ontoggle=()=>{clearTimeout(timer);if(details.open)refresh()}
}
function viewEngine(v){
 const box=el('section');v.append(box);engineChoice(box);
 if(C.source==='can')monitorView(v);
 v.append(el('section',{},el('h3',{},'RaceChrono'),chk(C,'racechrono','Receive GPS and lap times from the RaceChrono phone app (Bluetooth)'),
  el('p',{className:'small muted'},'Lap time, delta and GPS speed tiles need this.')));
 if(!adv)return;
 canMapping(v);
 v.append(el('section',{},el('h3',{},'Advanced CAN'),el('div',{className:'grid'},
  field('Bus speed',sel(C.can,'bitrate',[[125000,'125 kbit/s'],[250000,'250 kbit/s'],[500000,'500 kbit/s'],[1000000,'1000 kbit/s']]),'Normally set by the ECU choice.'),
  field('Data timeout (ms)',num(C.can,'timeout',100),'Values show --- after this time without data.'),
  field('CAN ACK',chk(C.can,'ack'),'Only when the ECU is alone on the bus (bench, ECU-only harness).'))));
}
// ---------- Units ----------
function unitsChoice(box){const u=C.units;
 box.append(el('h2',{},'Units'),el('div',{className:'grid'},
  field('Temperature',radios(u,'temperature',[[0,'°C'],[1,'°F']])),field('Pressure',radios(u,'pressure',[[0,'bar'],[1,'kPa'],[2,'psi']])),
  field('Speed',radios(u,'speed',[[0,'km/h'],[1,'mph']])),field('Mixture',radios(u,'mixture',[[0,'Lambda'],[1,'AFR']]))));
 if(adv)box.append(field('Stoichiometric AFR',num(u,'stoich',0.1),'14.7 for petrol, 9.8 for E85.'));
}
// ---------- Screens (visual editor) ----------
// The real screen (CI screenshot kept in the dash) with the tile frames on top.
function drawScreen(layoutIndex,tiles,opts={}){
 const L=K.layouts[layoutIndex];const sc=el('div',{className:'screen'+(opts.mini?' mini':'')});
 sc.style.backgroundImage=`url(${imageUrl(layoutIndex)})`;
 (L.rects||[]).forEach((r,i)=>{if(!r||r.length<4)return;const t=tiles?tiles[i]:null;
  const d=el('div',{className:'t'+(t&&!t.v?' off':'')+(opts.sel===i?' sel':'')+(t&&t.w&&t.w.on?' warn':''),
   style:`left:${r[0]/8}%;top:${r[1]/4.8}%;width:${r[2]/8}%;height:${r[3]/4.8}%`});
  if(t&&!opts.mini)d.append(el('span',{},pname(t.p)),el('i',{},'tile '+(i+1)));
  if(opts.onPick)d.addEventListener('click',()=>opts.onPick(i));sc.append(d)});
 return sc}
function imageUrl(i){return (window.LAYOUT_IMAGES&&LAYOUT_IMAGES[i])||('/img/layout/'+i)}
function layoutPicker(page){
 return el('div',{className:'cards'},...K.layouts.map((L,i)=>el('div',{className:'card'+(C.layouts[page]===i?' on':''),
  on:['click',()=>{C.layouts[page]=i;ui.layout=null;ui.slot=0;changed();render()}]},drawScreen(i,C.banks[page][i],{mini:true}),el('b',{},L.name),el('span',{className:'small muted'},L.slots+' tiles'))))}
function screensChoice(box){
 box.append(el('h2',{},'Choose the look of each screen'),el('p',{className:'muted'},'The dash has two driving screens. Switch between them with DASH and TRACK at the bottom of the dash.'),
  el('h3',{},'DASH screen'),layoutPicker('dash'),el('h3',{},'TRACK screen'),layoutPicker('track'),
  el('p',{className:'note'},'Change what every tile shows later in Screens.'));
}
function viewScreens(v){
 const page=ui.page;const li=adv&&ui.layout!=null?ui.layout:C.layouts[page];const tiles=C.banks[page][li];
 if(ui.slot>=tiles.length)ui.slot=0;
 const pick=adv?sel({x:li},'x',K.layouts.map((L,i)=>[i,L.name+(i===C.layouts[page]?' (in use)':'')]),null):null;
 if(pick)pick.addEventListener('change',e=>{ui.layout=Number(e.target.value);ui.slot=0;render()});
 v.append(el('section',{},el('div',{className:'row'},el('h3',{},'Screen'),
   ...[['dash','DASH'],['track','TRACK']].map(([k,t])=>el('button',{className:k===page?'primary':'',on:['click',()=>{ui.page=k;ui.layout=null;ui.slot=0;render()}]},t)),
   pick?field('Edit tiles of',pick):null),
  el('details',{},el('summary',{},'Change the look (now: '+K.layouts[C.layouts[page]].name+')'),layoutPicker(page))));
 const tile=tiles[ui.slot];
 v.append(el('section',{},el('h3',{},'Tap a tile to change it'),el('p',{className:'small muted'},'The picture shows the real screen; frames mark the tiles with what they show now.'),drawScreen(li,tiles,{sel:ui.slot,onPick:i=>{ui.slot=i;render();const e=document.getElementById('tile-editor');if(e)e.scrollIntoView({behavior:'smooth',block:'start'})}})),
  tile?tileEditor(tile,ui.slot):null);
}
function tileEditor(t,slot){const p=K.parameters[t.p]||{};const box=el('section',{id:'tile-editor'},el('h2',{},'Tile '+(slot+1)+': '+pname(t.p)));
 const what=sel(t,'p',paramOptions(),()=>{t.src=0;render()});what.className='param';
 box.append(el('div',{className:'grid'},field('Shows',what,p.name),
  field('Visible',chk(t,'v','Show this tile',render)),adv?field('Decimals',sel(t,'d',[[0,'0'],[1,'1'],[2,'2'],[3,'3']])):null));
 if(C.source==='can'&&p.id<101){
  const options=[[0,'Auto']];
  for(const [id,key,label] of [[1,C.can.chassis,'Chassis'],[2,C.can.profile,'ECU']])
   if(t.src===id||K.profiles.find(x=>x.id===key)?.channels.includes(t.p))options.push([id,label]);
  if(options.length>1)box.append(field('CAN source',sel(t,'src',options),'Pinned channels show no data if their source goes offline.'))
 }
 if(p.source==='N/A')box.append(el('p',{className:'note warn'},'Your current data source does not provide this value: the tile shows ---.'));
 if(p.flag){box.append(field('Color when active',sel(t,'flag',[[0,'Yellow'],[1,'Green'],[2,'Red']])));return box}
 const w=t.w;const preset=PRESETS[p.short];
 box.append(el('h3',{},'Warning'),chk(w,'on','Warn me (red tile, message and sound)',render));
 if(preset&&!w.on)box.append(el('div',{className:'row'},el('span',{className:'muted'},'Suggested:'),el('button',{on:['click',()=>{w.on=true;w.below=preset[1];w.th=preset[2];w.hy=preset[3];changed();render()}]},preset[0])));
 if(w.on){box.append(el('div',{className:'row'},el('span',{},'when the value is'),sel(w,'below',[[false,'above'],[true,'below']]),unum(w,'th',t.p)));
  if(adv)box.append(el('div',{className:'grid'},field('Clears after returning by',unum(w,'hy',t.p,true),'Stops the warning flickering around the limit.'),field('Delay (ms)',num(w,'delay',50),'Ignores short spikes.')));}
 if(p.unit===5||adv){const b=t.bar;box.append(el('h3',{},'Color bar'),chk(b,'on','Show a cold / ready / hot bar under the value',render));
  if(b.on&&adv)box.append(el('div',{className:'grid'},field('Starts at',unum(b,'min',t.p)),field('Ready (green) from',unum(b,'ready',t.p)),field('Red from',unum(b,'red',t.p)),field('Ends at',unum(b,'max',t.p))));}
 return box}
// ---------- Display ----------
function themeSettings(v){
 const t=C.theme,keys=['background','panel','border','accent'];
 const hex=n=>'#'+n.toString(16).padStart(6,'0').toUpperCase();
 const palette=(i,key)=>K.palette[t[key]][i<2?1:3];
 if(!t.rgb)t.rgb=keys.map((key,i)=>palette(i,key));
 function preset(){
  if(t.preset!==4){
   keys.forEach((key,i)=>t[key]=K.themes[t.preset][i+1]);
   t.rgb=keys.map((key,i)=>palette(i,key))
  }
  changed();render()
 }
 const choice=sel(t,'preset',K.themes.map((p,i)=>[i,p[0]]),preset);
 const tile=el('div',{style:'padding:12px;border-radius:8px;font-size:26px;border:2px solid'},'OIL TEMP   108 °C');
 const accent=el('b',{style:'display:block;margin-top:12px'},'DASH');
 const sample=el('div',{style:'padding:20px;text-align:center;border-radius:12px'},tile,accent);
 function preview(){
  sample.style.background=hex(t.rgb[0]);tile.style.background=hex(t.rgb[1]);
  tile.style.borderColor=hex(t.rgb[2]);accent.style.color=hex(t.rgb[3])
 }
 function editor(key,i){
  const name=['Background','Tile fill','Border','Accent'][i];
  const picker=el('input',{type:'color',value:hex(t.rgb[i]),style:'width:60px;height:44px;padding:3px','aria-label':name});
  const code=el('input',{type:'text',value:hex(t.rgb[i]),maxLength:7,style:'width:108px;font-family:monospace','aria-label':name+' HEX'});
  function update(value){
   t.preset=4;choice.value='4';t.rgb[i]=parseInt(value.replace('#',''),16);
   preview();changed()
  }
  picker.oninput=()=>{update(picker.value);code.value=hex(t.rgb[i])};
  code.oninput=()=>{if(/^#?[0-9a-f]{6}$/i.test(code.value)){update(code.value);picker.value=hex(t.rgb[i])}};
  code.onblur=()=>code.value=hex(t.rgb[i]);
  return el('div',{},name,el('div',{className:'row'},picker,code))
 }
 preview();
 v.append(el('section',{},el('h2',{},'Display & theme'),
  el('div',{className:'row'},field('Preset',choice),el('button',{on:['click',()=>{t.preset=0;preset()}]},'Reset colors')),
  el('div',{className:'row'},...keys.map(editor)),el('p',{className:'muted'},'Select a swatch or enter a six-digit HEX color.'),sample))
}
function viewDisplay(v){const s=C.shift;
 themeSettings(v);
 const unitsBox=el('section');unitsChoice(unitsBox);
 const bright=el('span',{},'Brightness '+C.brightness+'%');
 v.append(el('section',{},el('h2',{},'Screen'),el('label',{},bright,el('input',{type:'range',min:20,max:100,value:C.brightness,on:['input',e=>{C.brightness=Number(e.target.value);bright.textContent='Brightness '+C.brightness+'%';changed()}]})),
  chk(C,'warningSound','Beep on warnings'),adv?field('Endurance trend window',sel(C,'trendWindow',[[5,'5 s'],[10,'10 s'],[15,'15 s'],[20,'20 s']])):null),
  unitsBox,
  el('section',{},el('h2',{},'RPM bar'),el('p',{className:'muted'},'The bar at the top of the screen works as a shift light.'),el('div',{className:'grid'},
   field('Turns yellow at (rpm)',num(s,'start',100)),field('Turns red at (rpm)',num(s,'red',100)),field('Flashes at (rpm)',num(s,'flash',100)),
   field('Scale ends at (rpm)',num(C,'rpmScaleMax',100))),chk(s,'flashEnabled','Flash the whole bar when it is time to shift')),
  splashBox());
}
function splashBox(){
 const box=el('section',{},el('h2',{},'Start screen image'),el('p',{className:'muted'},'Shown for 3 seconds when the dash starts. Any picture (JPG, PNG, GIF) is resized to fit the screen and stored on the TF card. It is saved at once, without SAVE TO DASH.'));
 if(!S.card){box.append(el('p',{className:'note warn'},'Insert a TF card in the dash to use a start image.'));return box}
 const canvas=el('canvas',{width:800,height:480,style:'width:100%;max-width:480px;aspect-ratio:800/480;background:#000;border:1px solid var(--line);border-radius:6px'});
 const file=el('input',{type:'file',accept:'image/*'});let ready=false;
 const up=el('button',{className:'primary',disabled:true,on:['click',async()=>{if(!ready)return;const d=canvas.getContext('2d').getImageData(0,0,800,480).data;
  const out=new Uint8Array(8+800*480*2);out.set([68,68,83,49,0x20,0x03,0xE0,0x01]);
  for(let i=0,o=8;i<d.length;i+=4,o+=2){const v=((d[i]&0xF8)<<8)|((d[i+1]&0xFC)<<3)|(d[i+2]>>3);out[o]=v&255;out[o+1]=v>>8}
   msg('Uploading image...');try{await api('/api/splash',{method:'POST',body:out});S.splash=true;msg('Start image saved','ok');render()}catch(e){msg(e.message||'Upload failed','err')}}]},'Use this image');
 file.addEventListener('change',()=>{const f=file.files[0];if(!f)return;const img=new Image();img.onload=()=>{const x=canvas.getContext('2d');x.fillStyle='#000';x.fillRect(0,0,800,480);
  // 7 inch pixels are wider than tall: draw narrower so the picture keeps its shape.
  const sx=(S.board||'').includes('7')?0.9286:1;const k=Math.min(800/(img.width*sx),480/img.height);const w=img.width*sx*k,h=img.height*k;
  x.drawImage(img,(800-w)/2,(480-h)/2,w,h);ready=true;up.disabled=false};img.src=URL.createObjectURL(f)});
 box.append(el('div',{className:'row'},file,up,S.splash?el('button',{className:'del',on:['click',async()=>{try{await api('/api/splash',{method:'DELETE'});S.splash=false;msg('Start image removed','ok');render()}catch(e){msg(e.message,'err')}}]},'Remove current image'):null),
  canvas,el('p',{className:'small muted'},S.splash?'A start image is set.':'No start image yet.'));
 return box}
// ---------- Logging ----------
function loggingChoice(box){const g=C.logging;const order=K.logOrder.map(i=>K.parameters[i]);
 box.append(el('h2',{},'Data logging'),el('p',{className:'muted'},'The dash records values 20 times a second to CSV files on the TF card.'),
  chk(g,'autoStart','Start and stop logging by itself',render));
 if(g.autoStart){
  const condition=(label,key,op,val)=>el('div',{className:'row'},el('b',{},label),
   sel(g,key,order.map(p=>[p.id,p.short]),render),sel(g,op,[[false,'above'],[true,'below']]),unum(g,val,g[key]));
  box.append(condition('A','trigger','below','threshold'),
   field('Start when',sel(g,'combine',[[0,'A only'],[1,'A AND B'],[2,'A OR B']],render)));
  if(g.combine)box.append(condition('B','secondTrigger','secondBelow','secondThreshold'));
  box.append(field('Stop after the combined condition remains false',sel(g,'stopDelay',[[5,'5 s'],[10,'10 s'],[30,'30 s'],[60,'1 min'],[120,'2 min']])))
 }
 else box.append(el('p',{className:'small muted'},'You can always start and stop a log with START LOG in SETTINGS > LOGGING on the dash.'));
}
function viewLogging(v){const g=C.logging;const box=el('section');loggingChoice(box);v.append(box);
 const order=K.logOrder.map(i=>K.parameters[i]);const shown=ui.allLog?K.parameters:order;
 const isOn=(p)=>g.custom?g.selected.includes(p.id):p.source!=='N/A';
 const groups={};for(const p of shown)(groups[p.source]=groups[p.source]||[]).push(p);
 const sec=el('section',{},el('h2',{},'What to record'),radios(g,'custom',[[false,'Everything available ('+order.length+' values)'],[true,'Only what I choose']],()=>{if(g.custom&&!g.selected.length)g.selected=order.map(x=>x.id);render()}));
 if(g.custom){sec.append(el('div',{className:'row'},el('button',{on:['click',()=>{g.selected=[];changed();render()}]},'Clear all'),
   el('button',{on:['click',()=>{g.selected=order.map(x=>x.id);changed();render()}]},'Select all available'),
   el('label',{className:'row'},el('input',{type:'checkbox',checked:ui.allLog,on:['change',e=>{ui.allLog=e.target.checked;render()}]}),'Also show values not provided now')));
  for(const key of ['CAN','DEMO','RC','ODO','N/A']){const items=groups[key];if(!items)continue;const list=el('div',{className:'grid'});
   for(const p of items)list.append(el('label',{className:'row'},el('input',{type:'checkbox',checked:isOn(p),on:['change',e=>{g.selected=g.selected.filter(i=>i!==p.id);if(e.target.checked)g.selected.push(p.id);changed()}]}),p.short));
   sec.append(el('h3',{},sourceName(key)+' ('+items.length+')'),list)}
  sec.append(el('p',{className:'small muted'},'Values not provided now are saved as empty columns, for example before you switch ECU profile.'))}
 v.append(sec);
}
// ---------- Files ----------
function fileTable(url,extra){const t=el('table');
 api(url).then(list=>{list.sort((a,b)=>a.name<b.name?1:-1);if(!list.length)t.append(el('tr',{},el('td',{className:'muted'},'Nothing here yet.')));
  for(const f of list)t.append(el('tr',{},el('td',{},f.name),el('td',{className:'n muted'},mb(f.size)),...extra(f)))}).catch(e=>t.append(el('tr',{},el('td',{className:'muted'},'Could not load: '+e.message))));return el('div',{className:'wrap'},t)}
function viewFiles(v){
 if(!S.card)v.append(el('p',{className:'note warn'},'No TF card in the dash: logs and backups need a card.'));
 v.append(el('section',{},el('h2',{},'Logs (CSV)'),el('p',{className:'muted small'},'Open them in Excel, Google Sheets, RaceStudio or MegaLogViewer.'),
  fileTable('/api/logs',f=>[el('td',{},el('a',{className:'b',href:'/logs/'+f.name,download:f.name},'Download')),
    el('td',{},el('button',{className:'del',on:['click',async()=>{if(confirm('Delete '+f.name+'?'))try{await api('/api/logs/'+f.name,{method:'DELETE'});render()}catch(e){msg(e.message,'err')}}]},'Delete'))])));
 v.append(el('section',{},el('h2',{},'Settings backup'),el('p',{className:'muted small'},'A backup keeps all settings, screens and the custom CAN profile.'),
   el('div',{className:'row'},el('button',{on:['click',async()=>{try{const x=await api('/api/backup',{method:'POST'});msg('Saved '+x.saved+' on the card','ok');render()}catch(e){msg(e.message||'Backup failed','err')}}]},'Save backup on the TF card'),
   el('a',{className:'b',href:'/api/config?download=1',download:'diy-dash-config.json'},'Download settings file')),
  fileTable('/api/backups',f=>[el('td',{},el('a',{className:'b',href:'/backups/'+f.name,download:f.name},'Download')),
    el('td',{},el('button',{on:['click',async()=>{try{const incoming=await api('/backups/'+f.name);if(!confirmConfigReplacement(incoming,'Restore '+f.name+'?'))return;await api('/api/restore/'+f.name,{method:'POST'});await loadAll();msg('Restored '+f.name,'ok')}catch(e){msg(e.message||'Restore failed','err')}}]},'Restore'))]),
  restoreUpload()));
}
function restoreUpload(){const file=el('input',{type:'file',accept:'.json,.jsn,application/json'});
 return el('div',{className:'row'},el('span',{className:'muted'},'Load a settings file:'),file,el('button',{on:['click',async()=>{if(!file.files.length)return msg('Choose a file first','err');
   const text=await file.files[0].text();let incoming;try{incoming=JSON.parse(text)}catch(e){return msg('The selected file is not valid JSON','err')}
   if(!confirmConfigReplacement(incoming,'Load the selected file?'))return;try{await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:text});await loadAll();msg('Settings loaded and saved','ok')}catch(e){msg(e.message||'Load failed','err')}}]},'Load and save'))}
// ---------- Custom CAN (advanced) ----------
function hex(obj,key){return el('input',{value:Number(obj[key]).toString(16).toUpperCase(),size:8,on:['input',e=>{const n=parseInt(e.target.value,16);if(!isNaN(n)){obj[key]=n;changed()}}]})}
function newSignal(){return {id:0x100,ext:false,dlc:8,p:0,byte:0,type:0,big:false,flag:false,bit:0,inv:false,timeout:500,scale:1,offset:0,min:-100000,max:100000}}
function viewCustom(v){
 const top=el('section',{},el('h2',{},'Custom CAN profile'),
  el('p',{className:'muted'},'For an ECU that is not on the list: up to 16 frames and 48 signals, 11- or 29-bit IDs (hex). Value = raw x scale + offset. Flags read one bit. Choose it in Engine data once saved.'));
 const from=el('select');for(const p of K.profiles.filter(p=>p.id!=='custom'))from.append(el('option',{value:p.id},p.name));
 top.append(el('div',{className:'row'},el('span',{className:'muted'},'Start from'),from,el('button',{on:['click',async()=>{
   if(C.customProfile&&!confirm('Replace the current custom profile?'))return;let x;try{x=await api('/api/profile/copy/'+from.value)}catch(e){return msg(e.message||'Copy failed','err')}
  const skipped=x.skipped;delete x.skipped;C.customProfile=x;changed();render();if(skipped)msg(skipped+' signals could not be copied','err')}]},'Copy'),
  C.customProfile?el('button',{className:'del',on:['click',()=>{if(confirm('Remove all signals?')){C.customProfile.signals=[];changed();render()}}]},'Clear'):
   el('button',{on:['click',()=>{C.customProfile={name:'CUSTOM',bitrate:500000,signals:[newSignal()]};changed();render()}]},'Start empty')));
 v.append(top);const P=C.customProfile;if(!P)return;
 v.append(el('section',{},el('div',{className:'grid'},field('Name',el('input',{value:P.name,maxLength:23,on:['input',e=>{P.name=e.target.value;changed()}]})),
  field('Bus speed',sel(P,'bitrate',[[125000,'125 kbit/s'],[250000,'250 kbit/s'],[500000,'500 kbit/s'],[1000000,'1000 kbit/s']])))));
 const types=[[0,'U8'],[1,'S8'],[2,'U16'],[3,'S16'],[4,'U32'],[5,'S32']];
 const t=el('table',{},el('tr',{},...['#','CAN ID','29-bit','DLC','Byte','Type','Big end.','Shows','Flag','Bit','Inv.','Scale','Offset','Min','Max','Timeout ms',''].map(h=>el('th',{},h))));
 P.signals.forEach((s,i)=>{const ps=sel(s,'p',K.parameters.map(x=>[x.id,x.short]));ps.className='param';
  t.append(el('tr',{},el('td',{className:'n'},String(i+1)),el('td',{},hex(s,'id')),el('td',{},chk(s,'ext')),
  el('td',{},sel(s,'dlc',[1,2,3,4,5,6,7,8].map(n=>[n,String(n)]))),el('td',{},sel(s,'byte',[0,1,2,3,4,5,6,7].map(n=>[n,String(n)]))),
  el('td',{},sel(s,'type',types)),el('td',{},chk(s,'big')),el('td',{},ps),
  el('td',{},chk(s,'flag')),el('td',{},num(s,'bit')),el('td',{},chk(s,'inv')),el('td',{},num(s,'scale','any')),el('td',{},num(s,'offset','any')),
  el('td',{},num(s,'min','any')),el('td',{},num(s,'max','any')),el('td',{},num(s,'timeout',50)),
  el('td',{},el('button',{className:'del',on:['click',()=>{P.signals.splice(i,1);changed();render()}]},'x'))))});
 v.append(el('section',{},el('h3',{},'Signals ('+P.signals.length+' / 48)'),el('div',{className:'wrap'},t),
  el('div',{className:'row'},el('button',{on:['click',()=>{if(P.signals.length>=48)return msg('48 signals maximum','err');
   const last=P.signals[P.signals.length-1];const s=newSignal();if(last){s.id=last.id;s.ext=last.ext;s.dlc=last.dlc}P.signals.push(s);changed();render()}]},'Add signal'))));
}
// ---------- Load / save ----------
async function loadAll(){const [c,k,s]=await Promise.all([api('/api/config'),api('/api/catalog'),api('/api/status')]);
 C=c;K=k;S=s;saved=JSON.stringify(C);render();dirty()}
async function save(){msg('Saving...');try{await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(C)});
 await loadAll();msg('Saved. Press EXIT CONFIG on the dash to see the changes.','ok')}
 catch(e){msg(e.message||'Dash not reachable - check the Wi-Fi connection','err')}}
window.addEventListener('beforeunload',e=>{if(C&&JSON.stringify(C)!==saved){e.preventDefault();e.returnValue=''}});
loadAll().catch(()=>msg('Dash not reachable - check the Wi-Fi connection','err'));
</script></body></html>)HTML";
