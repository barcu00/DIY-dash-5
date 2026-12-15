#pragma once

// Page served at http://192.168.4.1/ in CONFIG mode. Kept in flash.
inline constexpr char kPortalPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DIY Dash</title>
<style>
:root{--bg:#07090b;--panel:#11161b;--line:#26303a;--fg:#eef3f8;--muted:#9fb1c3;--accent:#00d5f4;--red:#ff4a4a}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,sans-serif;padding:16px}
main{max-width:760px;margin:0 auto;display:flex;flex-direction:column;gap:16px}
h1{margin:0;font-size:24px;letter-spacing:.02em}h1 b{color:var(--accent)}
section{background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:14px 16px}
h2{margin:0 0 8px;font-size:13px;letter-spacing:.08em;color:var(--muted);text-transform:uppercase}
table{width:100%;border-collapse:collapse}td{padding:8px 4px;border-top:1px solid var(--line)}
td.n{font-variant-numeric:tabular-nums;color:var(--muted);text-align:right}
a,button{color:var(--accent);background:none;border:1px solid var(--line);border-radius:6px;padding:6px 10px;font:inherit;text-decoration:none;cursor:pointer}
button.del{color:var(--red)}.muted{color:var(--muted)}
</style></head><body><main>
<h1><b>DIY Dash</b> CONFIG</h1>
<section><h2>Status</h2><div id="status" class="muted">Loading...</div></section>
<section><h2>Logs on the TF card</h2><table id="logs"></table>
<p class="muted" id="empty" hidden>No logs yet.</p>
<p><button onclick="load()">Refresh</button></p></section>
<p class="muted">Full dash and CAN configuration arrives in the next firmware. Press EXIT CONFIG on the dash to resume.</p>
</main><script>
function mb(b){return (b/1048576).toFixed(1)+' MB'}
async function load(){
 try{const s=await (await fetch('/api/status')).json();
  document.getElementById('status').textContent=s.board+' | '+(s.card?('TF card: '+mb(s.free)+' free of '+mb(s.total)):'No TF card');}
 catch(e){document.getElementById('status').textContent='Dash not reachable';}
 const t=document.getElementById('logs');t.innerHTML='';
 let list=[];try{list=await (await fetch('/api/logs')).json();}catch(e){}
 list.sort((a,b)=>a.name<b.name?1:-1);
 document.getElementById('empty').hidden=list.length>0;
 for(const f of list){const r=t.insertRow();
  r.insertCell().textContent=f.name;const n=r.insertCell();n.className='n';n.textContent=mb(f.size);
  const d=r.insertCell();const a=document.createElement('a');a.href='/logs/'+f.name;a.textContent='Download';a.download=f.name;d.appendChild(a);
  const x=r.insertCell();const b=document.createElement('button');b.className='del';b.textContent='Delete';
  b.onclick=async()=>{if(confirm('Delete '+f.name+'?')){await fetch('/api/logs/'+f.name,{method:'DELETE'});load();}};x.appendChild(b);}
}
load();
</script></body></html>)HTML";
