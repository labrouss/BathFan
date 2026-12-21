#pragma once
#include <Arduino.h>

// Single-page dashboard served from flash. No external CDN: works without internet.
static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BathFan</title>
<link rel="icon" href="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text y='.9em' font-size='90'>💨</text></svg>">
<style>
:root{--bg:#0f1419;--card:#1a2129;--line:#2a333d;--tx:#e6edf3;--mut:#8b98a5;--blue:#4aa3ff;--org:#ff9f43;--grn:#3ddc97;--red:#ff5c5c;--yel:#ffd166}
*{box-sizing:border-box}body{margin:0;font:14px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--tx)}
header{display:flex;align-items:center;gap:12px;padding:14px 18px;border-bottom:1px solid var(--line);flex-wrap:wrap}
header h1{font-size:18px;margin:0}header .meta{color:var(--mut);font-size:12px;margin-left:auto;display:flex;gap:14px;flex-wrap:wrap}
main{max-width:1100px;margin:0 auto;padding:16px;display:grid;gap:14px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px 16px}
.card h2{margin:0 0 8px;font-size:12px;font-weight:600;color:var(--mut);text-transform:uppercase;letter-spacing:.06em}
.big{font-size:40px;font-weight:700;line-height:1.1}.big small{font-size:18px;color:var(--mut);font-weight:500}
.sub{color:var(--mut);font-size:13px;margin-top:4px}
.bar{height:8px;background:var(--line);border-radius:4px;overflow:hidden;margin-top:10px}.bar>i{display:block;height:100%;background:var(--org);transition:width .4s}
.badge{display:inline-block;padding:2px 9px;border-radius:999px;font-size:12px;font-weight:600;background:var(--line)}
.b-idle{color:var(--mut)}.b-running{background:#4aa3ff33;color:var(--blue)}.b-overrun{background:#3ddc9733;color:var(--grn)}
.b-cooldown{background:#ffd16633;color:var(--yel)}.b-manual{background:#ff9f4333;color:var(--org)}.b-fault{background:#ff5c5c33;color:var(--red)}
.modes{display:grid;grid-template-columns:1fr 1fr;gap:8px}
button{font:inherit;color:var(--tx);background:#232c36;border:1px solid var(--line);border-radius:8px;padding:9px 12px;cursor:pointer}
button:hover{border-color:var(--blue)}button.on{background:var(--blue);border-color:var(--blue);color:#06121f;font-weight:600}
button.danger:hover{border-color:var(--red)}
.ranges{display:flex;gap:6px;float:right}.ranges button{padding:3px 10px;font-size:12px}
canvas{width:100%;height:260px;display:block}
.legend{display:flex;gap:16px;font-size:12px;color:var(--mut);margin-top:6px;flex-wrap:wrap}.legend i{display:inline-block;width:12px;height:3px;vertical-align:middle;margin-right:5px}
table{width:100%;border-collapse:collapse;font-size:13px}th,td{text-align:left;padding:7px 8px;border-bottom:1px solid var(--line)}th{color:var(--mut);font-weight:600}
details summary{cursor:pointer;font-weight:600;color:var(--mut);text-transform:uppercase;font-size:12px;letter-spacing:.06em}
.form{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:10px 18px;margin-top:12px}
.form label{display:flex;flex-direction:column;gap:4px;font-size:12px;color:var(--mut)}
.form input{font:inherit;color:var(--tx);background:#11171d;border:1px solid var(--line);border-radius:6px;padding:7px 9px}
.form h3{grid-column:1/-1;margin:10px 0 0;font-size:13px;color:var(--tx)}
.actions{display:flex;gap:8px;flex-wrap:wrap;margin-top:14px;align-items:center}
.alert{background:#ff5c5c22;border:1px solid var(--red);color:var(--red);border-radius:10px;padding:10px 14px;display:none}
#toast{position:fixed;bottom:18px;right:18px;background:var(--card);border:1px solid var(--line);padding:10px 16px;border-radius:10px;opacity:0;transition:opacity .3s}
a{color:var(--blue)}
</style></head><body>
<header><h1>💨 BathFan</h1><span id="host" class="sub"></span>
<div class="meta"><span id="clock"></span><span id="rssi"></span><span id="fw"></span><span id="up"></span></div></header>
<main>
<div class="alert" id="alert"></div>
<div class="grid">
  <div class="card"><h2>Humidity</h2><div class="big" id="rh">–<small>%</small></div>
    <div class="sub">Baseline <b id="base">–</b> % · Excess <b id="ex">–</b></div></div>
  <div class="card"><h2>Temperature</h2><div class="big" id="t">–<small>°C</small></div>
    <div class="sub">Dew point <b id="dew">–</b> °C · <span id="stype"></span></div></div>
  <div class="card"><h2>Fan</h2><div class="big" id="duty">–<small>%</small></div>
    <div class="sub"><span id="state" class="badge">–</span> <span id="rpm"></span> <span id="run"></span></div>
    <div class="bar"><i id="dbar" style="width:0"></i></div></div>
  <div class="card"><h2>Mode</h2>
    <div class="modes"><button data-m="auto">Auto</button><button data-m="boost">Boost</button>
    <button data-m="on">On</button><button data-m="off">Off</button></div>
    <div class="sub" id="modesub"></div></div>
</div>
<div class="card"><h2>History <span class="ranges"><button data-r="60">1h</button><button data-r="360">6h</button><button data-r="1440" class="on">24h</button></span></h2>
  <canvas id="ch"></canvas>
  <div class="legend"><span><i style="background:var(--blue)"></i>Humidity %</span><span><i style="background:var(--mut)"></i>Baseline</span>
  <span><i style="background:var(--org)"></i>Fan duty %</span><span><i style="background:var(--red)"></i>Temperature (right axis)</span></div></div>
<div class="card"><h2>Shower events</h2><table><thead><tr><th>Start</th><th>Duration</th><th>Baseline → Peak</th><th>Clear after peak</th><th>Trigger / end</th></tr></thead><tbody id="ev"><tr><td colspan="5" class="sub">No events yet</td></tr></tbody></table></div>
<div class="card"><details id="setd"><summary>Settings</summary>
<form class="form" id="sf">
<h3>Triggers (RH points)</h3>
<label>Start when above baseline by<input name="riseOn" type="number" step="0.5"></label>
<label>Clear when within baseline +<input name="riseOff" type="number" step="0.5"></label>
<label>Full speed at excess<input name="riseFull" type="number" step="0.5"></label>
<label>Absolute start RH %<input name="absOn" type="number" step="0.5"></label>
<label>Absolute hysteresis<input name="absHyst" type="number" step="0.5"></label>
<label>Baseline window (min)<input name="baselineWindowMin" type="number"></label>
<h3>Fan duty (%)</h3>
<label>Minimum<input name="minDuty" type="number"></label>
<label>Maximum (noise cap)<input name="maxDuty" type="number"></label>
<label>Overrun<input name="overrunDuty" type="number"></label>
<label>Boost<input name="boostDuty" type="number"></label>
<label>Manual “On”<input name="manualDuty" type="number"></label>
<label>Kick-start (full speed 1.5 s)<input name="kickStart" type="checkbox"></label>
<h3>Timers (min)</h3>
<label>Minimum run<input name="minRunMin" type="number"></label>
<label>Overrun after clear<input name="overrunMin" type="number"></label>
<label>Maximum run<input name="maxRunMin" type="number"></label>
<label>Cooldown after max run<input name="cooldownMin" type="number"></label>
<label>Plateau stop: drop below (RH points, 0 = off)<input name="plateauDrop" type="number" step="0.5"></label>
<label>Plateau window (min)<input name="plateauMin" type="number"></label>
<label>Boost length<input name="boostMin" type="number"></label>
<h3>Calibration &amp; health</h3>
<label>RH offset<input name="rhOffset" type="number" step="0.1"></label>
<label>Temperature offset<input name="tempOffset" type="number" step="0.1"></label>
<label>Fan fault below RPM (0 = off)<input name="minRpmAlarm" type="number"></label>
<h3>Device</h3>
<label>Hostname (reboot to apply)<input name="hostname"></label>
<label>Admin user<input name="adminUser"></label>
<label>New admin password (blank = unchanged)<input name="adminPass" type="password" autocomplete="new-password"></label>
<label>Remove login<input name="clearPass" type="checkbox"></label>
</form>
<div class="actions"><button id="save" class="on">Save settings</button><button id="reboot" class="danger">Reboot</button>
<button id="wifi" class="danger">Reset Wi-Fi</button><a href="/update">Firmware update</a> · <a href="/api/status">API</a> · <a href="/metrics">Metrics</a></div>
</details></div>
</main><div id="toast"></div>
<script>
const $=s=>document.querySelector(s);let S=null,H=null,range=1440;
const toast=m=>{const t=$('#toast');t.textContent=m;t.style.opacity=1;setTimeout(()=>t.style.opacity=0,2500)};
const fmtDur=s=>{s=Math.round(s);if(s<60)return s+'s';const m=Math.floor(s/60);return m<60?m+'m '+(s%60)+'s':Math.floor(m/60)+'h '+(m%60)+'m'};
const fmtTime=e=>e?new Date(e*1000).toLocaleString([], {month:'short',day:'numeric',hour:'2-digit',minute:'2-digit'}):'—';
async function post(url,body){const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body||{})});
  const j=await r.json().catch(()=>({}));if(!r.ok)throw new Error(j.error||r.status);return j}
async function status(){try{S=await (await fetch('/api/status')).json();render()}catch(e){}}
function render(){const s=S;$('#host').textContent=s.hostname+' · '+s.ip;$('#fw').textContent='v'+s.fw;
 $('#rssi').textContent='Wi-Fi '+s.rssi+' dBm';$('#up').textContent='up '+fmtDur(s.uptime);$('#clock').textContent=s.time?new Date(s.time*1000).toLocaleTimeString():'time not synced';
 const ok=s.sensor.ok;$('#rh').innerHTML=(ok?s.sensor.rh.toFixed(1):'–')+'<small>%</small>';$('#t').innerHTML=(ok?s.sensor.t.toFixed(1):'–')+'<small>°C</small>';
 $('#dew').textContent=ok?s.sensor.dew.toFixed(1):'–';$('#stype').textContent=s.sensor.type;
 $('#base').textContent=s.baseline!=null?s.baseline.toFixed(1):'–';$('#ex').textContent=s.excess!=null?(s.excess>=0?'+':'')+s.excess.toFixed(1):'–';
 $('#duty').innerHTML=s.fan.duty+'<small>%</small>';$('#dbar').style.width=s.fan.duty+'%';
 const st=$('#state');st.textContent=s.state;st.className='badge b-'+s.state;
 $('#rpm').textContent=s.fan.powered&&s.fan.tach?s.fan.rpm+' rpm':'';$('#run').textContent=s.run.seconds?'· '+fmtDur(s.run.seconds):'';
 document.querySelectorAll('[data-m]').forEach(b=>b.classList.toggle('on',b.dataset.m===s.mode));
 $('#modesub').textContent=s.mode==='boost'?'Boost ends in '+fmtDur(s.boostRemaining):s.state==='cooldown'?'Cooldown '+fmtDur(s.cooldownRemaining):s.mode==='auto'?'Automatic control':'Manual override — automation paused';
 const al=[];if(!ok)al.push('Sensor fault: '+(s.sensor.diag||'')+'. Automatic mode keeps the fan off.');if(s.fan.fault)al.push('Fan fault — running but RPM below threshold.');
 const a=$('#alert');a.style.display=al.length?'block':'none';a.innerHTML=al.join('<br>')}
async function history(){try{H=await (await fetch('/api/history')).json();draw()}catch(e){}}
function draw(){const c=$('#ch'),dpr=window.devicePixelRatio||1,W=c.clientWidth,Hh=c.clientHeight;c.width=W*dpr;c.height=Hh*dpr;
 const g=c.getContext('2d');g.scale(dpr,dpr);g.clearRect(0,0,W,Hh);if(!H||!H.data.length){g.fillStyle='#8b98a5';g.fillText('Collecting data…',10,20);return}
 const d=H.data.slice(-range),n=d.length,L=34,R=40,T=8,B=22,pw=W-L-R,ph=Hh-T-B;
 const x=i=>L+(range<=1?0:(i+(range-n))/(range-1))*pw,y=v=>T+ph*(1-v/100);
 const ts=d.map(r=>r[1]);let tmin=Math.floor(Math.min(...ts)-1),tmax=Math.ceil(Math.max(...ts)+1);const yt=v=>T+ph*(1-(v-tmin)/(tmax-tmin));
 g.strokeStyle='#2a333d';g.fillStyle='#8b98a5';g.font='11px system-ui';g.lineWidth=1;
 for(const v of [0,25,50,75,100]){g.beginPath();g.moveTo(L,y(v));g.lineTo(W-R,y(v));g.stroke();g.fillText(v,6,y(v)+4)}
 g.textAlign='left';g.fillStyle='#ff5c5c';g.fillText(tmax+'°',W-R+6,T+10);g.fillText(tmin+'°',W-R+6,T+ph);
 const end=H.end||Math.floor(Date.now()/1000);g.fillStyle='#8b98a5';g.textAlign='center';
 const step=range<=60?15:range<=360?60:240;for(let m=0;m<range;m+=step){const i=range-1-m;const xx=L+i/(range-1)*pw;g.fillText(new Date((end-m*60)*1000).toLocaleTimeString([], {hour:'2-digit',minute:'2-digit'}),xx,Hh-6)}
 g.textAlign='left';
 g.beginPath();g.moveTo(x(0),y(0));d.forEach((r,i)=>g.lineTo(x(i),y(r[2])));g.lineTo(x(n-1),y(0));g.closePath();g.fillStyle='rgba(255,159,67,.28)';g.fill();
 const line=(f,col,dash,yy)=>{g.beginPath();g.setLineDash(dash);d.forEach((r,i)=>i?g.lineTo(x(i),(yy||y)(f(r))):g.moveTo(x(i),(yy||y)(f(r))));g.strokeStyle=col;g.lineWidth=dash.length?1.2:2;g.stroke();g.setLineDash([])};
 line(r=>r[4],'#8b98a5',[4,4]);line(r=>r[1],'rgba(255,92,92,.8)',[],yt);line(r=>r[0],'#4aa3ff',[])}
async function events(){try{const e=await (await fetch('/api/events')).json();const tb=$('#ev');if(!e.events.length)return;
 const tr={r:'rise',a:'absolute'},en={n:'normal',p:'plateau',m:'max runtime',u:'manual override',s:'sensor fault'};
 tb.innerHTML=e.events.map(v=>`<tr><td>${fmtTime(v.start)}</td><td>${fmtDur(v.duration)}</td><td>${v.baseline.toFixed(1)} → <b>${v.peak.toFixed(1)}</b> %</td><td>${fmtDur(v.clear)}</td><td>${tr[v.trigger]||v.trigger} / ${en[v.end]||v.end}</td></tr>`).join('')}catch(e){}}
async function loadSettings(){try{const r=await fetch('/api/settings');if(!r.ok)return;const s=await r.json();const f=$('#sf');
 for(const el of f.elements){if(!(el.name in s))continue;if(el.type==='checkbox')el.checked=!!s[el.name];else if(el.name!=='adminPass')el.value=s[el.name]}}catch(e){}}
$('#setd').addEventListener('toggle',e=>{if(e.target.open)loadSettings()});
$('#save').onclick=async()=>{const f=$('#sf'),o={};for(const el of f.elements){if(!el.name||el.name==='clearPass')continue;
 if(el.type==='checkbox')o[el.name]=el.checked;else if(el.type==='number')o[el.name]=parseFloat(el.value);else if(el.name==='adminPass'){if(el.value)o.adminPass=el.value}else o[el.name]=el.value}
 if(f.clearPass.checked)o.adminPass='';try{await post('/api/settings',o);toast('Settings saved');f.adminPass.value='';f.clearPass.checked=false}catch(e){toast('Error: '+e.message)}};
document.querySelectorAll('[data-m]').forEach(b=>b.onclick=async()=>{try{await post('/api/mode',{mode:b.dataset.m});status()}catch(e){toast('Error: '+e.message)}});
document.querySelectorAll('[data-r]').forEach(b=>b.onclick=()=>{range=+b.dataset.r;document.querySelectorAll('[data-r]').forEach(x=>x.classList.toggle('on',x===b));draw()});
$('#reboot').onclick=async()=>{if(confirm('Reboot BathFan?')){try{await post('/api/reboot');toast('Rebooting…')}catch(e){toast('Error: '+e.message)}}};
$('#wifi').onclick=async()=>{if(confirm('Forget Wi-Fi and start the BathFan-Setup access point?')){try{await post('/api/wifi/reset');toast('Wi-Fi cleared, rebooting…')}catch(e){toast('Error: '+e.message)}}};
window.addEventListener('resize',draw);
status();history();events();setInterval(status,2000);setInterval(history,60000);setInterval(events,60000);
</script></body></html>)HTML";
