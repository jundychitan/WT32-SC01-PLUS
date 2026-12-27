/*
 * web_pages.h - Embedded HTML/CSS/JS (no CDN: works on the isolated AP network). The style, Config, Users
 * and Account parts are taken from modbus_relayV2 so both devices look and work the same.
 */
#pragma once

static const char LOGIN_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" type="image/png" href="/logo.png">
<title>Lighting Panel - Login</title>
<style>
body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:#0f172a;color:#e2e8f0;
display:flex;align-items:center;justify-content:center;min-height:100vh}
form{background:#1e293b;padding:32px;border-radius:12px;width:300px;box-shadow:0 10px 30px #0006}
h1{font-size:20px;margin:0 0 20px}label{display:block;font-size:13px;color:#94a3b8;margin:12px 0 4px}
input{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#e2e8f0;font-size:15px}
button{margin-top:20px;width:100%;padding:11px;border:0;border-radius:8px;background:#2563eb;color:#fff;font-size:15px;cursor:pointer}
#err{color:#f87171;font-size:13px;min-height:18px;margin-top:12px}
.logo{display:block;margin:0 auto 18px;background:#fff;border-radius:10px;padding:10px 14px;width:132px;height:auto}
</style></head><body>
<form id="f"><img class="logo" src="/logo.png" alt="DEC"><h1>Lighting Panel</h1>
<label>Username</label><input name="user" autocomplete="username" required autofocus>
<label>Password</label><input name="pass" type="password" autocomplete="current-password" required>
<button>Sign in</button><div id="err"></div></form>
<script>
document.getElementById('f').onsubmit=async e=>{e.preventDefault();
 const r=await fetch('/api/login',{method:'POST',body:new URLSearchParams(new FormData(e.target))});
 if(r.ok)location='/';else{const j=await r.json().catch(()=>({}));document.getElementById('err').textContent=j.error||'Login failed';}};
</script></body></html>)rawliteral";

static const char APP_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" type="image/png" href="/logo.png">
<title>Lighting Panel</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--line:#334155;--mut:#94a3b8;--txt:#e2e8f0;--on:#16a34a;--acc:#2563eb;--warn:#b45309;--bad:#dc2626}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--txt)}
header{background:var(--card);border-bottom:1px solid var(--line)}
.htop{display:flex;align-items:center;gap:14px;padding:12px 20px}
.hinfo{flex:1;min-width:0}
.hlogo{flex:none;height:54px;width:auto;background:#fff;border-radius:9px;padding:5px 7px}
.loc{font-size:26px;font-weight:700;letter-spacing:.3px}
.sub{color:var(--mut);font-size:13px;margin-top:2px}
.chips{display:flex;flex-wrap:wrap;gap:6px;padding:9px 20px;border-top:1px solid var(--line);background:#172033}
@media(max-width:560px){.htop{gap:10px;padding:10px 14px}.hlogo{height:44px;padding:4px 5px}.loc{font-size:22px}.chips{padding:8px 14px}}
.chip{font-size:12px;padding:3px 9px;border-radius:99px;background:var(--bg);border:1px solid var(--line);color:var(--mut)}
.chip.ok{color:#4ade80;border-color:#166534}.chip.bad{color:#f87171;border-color:#7f1d1d}
nav{display:flex;gap:4px;padding:0 20px;background:var(--card);border-bottom:1px solid var(--line);overflow-x:auto}
nav a{padding:11px 14px;color:var(--mut);text-decoration:none;border-bottom:2px solid transparent;cursor:pointer;white-space:nowrap}
nav a.act{color:var(--txt);border-color:var(--acc)}
main{padding:20px;max-width:1100px;margin:auto}
section{display:none}section.act{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:16px;margin-bottom:16px}
.card h2{font-size:16px;margin:0 0 12px;display:flex;justify-content:space-between;align-items:center}
.grid{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:8px}
@media(max-width:820px){.grid{grid-template-columns:repeat(4,minmax(0,1fr))}}
.relay{border:1px solid var(--line);background:var(--bg);color:var(--txt);border-radius:10px;padding:12px 10px;text-align:left;cursor:pointer;transition:.15s}
.relay .n{font-size:12px;color:var(--mut)}.relay .s{font-size:18px;font-weight:700;margin-top:4px}
.relay.on{background:#14532d;border-color:var(--on)}.relay.pend{opacity:.55}
.relay .nm{font-size:13px;margin-top:2px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
button.b{padding:8px 14px;border:0;border-radius:8px;background:var(--acc);color:#fff;cursor:pointer;font-size:14px}
button.b.sec{background:#475569}button.b.bad{background:var(--bad)}button.b.ok{background:var(--on)}
button.b:disabled{opacity:.5}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.banner{background:var(--warn);padding:10px 14px;border-radius:8px;margin-bottom:16px}
label.f{display:block;font-size:13px;color:var(--mut);margin:10px 0 4px}
input,select{padding:8px;border-radius:8px;border:1px solid var(--line);background:var(--bg);color:var(--txt);font-size:14px}
input.w,select.w{width:100%}.two{display:grid;grid-template-columns:1fr 1fr;gap:0 16px}
@media(max-width:640px){.two{grid-template-columns:1fr}}
table{width:100%;border-collapse:collapse;font-size:14px}th,td{padding:6px 4px;border-bottom:1px solid var(--line);text-align:left}
th{color:var(--mut);font-weight:500}.days label{font-size:12px;margin-right:4px;white-space:nowrap}
.temp{font-family:monospace;font-size:20px;letter-spacing:1px;background:var(--bg);border:1px solid var(--line);
border-radius:8px;padding:6px 12px;user-select:all;display:inline-block;margin:6px 0}
.mlabel{display:none}
#usersTbl td.u-act{text-align:right;white-space:nowrap}#usersTbl .chip{white-space:nowrap}
.mut code{overflow-wrap:anywhere}
@media(max-width:700px){
 
 #usersTbl thead{display:none}
 #usersTbl,#usersTbl tbody{display:block}
 #usersTbl tr{display:flex;flex-wrap:wrap;align-items:center;gap:6px 10px;padding:10px 0;border-bottom:1px solid var(--line)}
 #usersTbl td{border:0;padding:0}
 #usersTbl td.u-name{flex:1 1 auto;min-width:0;overflow-wrap:anywhere}
 #usersTbl .mlabel{display:inline;color:var(--mut)}
 #usersTbl td.u-act{flex-basis:100%;display:flex;flex-wrap:wrap;gap:8px;justify-content:flex-end}
 #usersTbl td.u-act:empty{display:none}
}
.mut{color:var(--mut);font-size:13px}.msg{min-height:20px;margin-top:8px;font-size:14px}.msg:empty{display:none}
pre{background:var(--bg);padding:10px;border-radius:8px;white-space:pre-wrap;font-size:13px}
.net{display:flex;justify-content:space-between;align-items:center;width:100%;padding:8px 10px;margin-top:4px;
border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--txt);cursor:pointer;font-size:14px;text-align:left}
.net:hover{border-color:var(--acc)}.net.sel{border-color:var(--on);background:#14532d}
.net .bars{font-family:monospace;letter-spacing:-2px;margin-right:8px;color:#4ade80}.net .meta{color:var(--mut);font-size:12px;white-space:nowrap}
#wifiList{max-height:260px;overflow-y:auto;margin-top:6px}
.adm{display:none}body.admin .adm{display:block}body.admin a.adm{display:inline-block}
#wait{max-width:460px;margin:12vh auto 0;padding:0 20px;text-align:center}#wait a{color:#93c5fd}
#wait .spin{width:44px;height:44px;margin:24px auto;border:4px solid var(--line);border-top-color:var(--acc);border-radius:50%;animation:sp 1s linear infinite}
@keyframes sp{to{transform:rotate(360deg)}}
#dashGrid{grid-template-columns:repeat(auto-fill,minmax(150px,1fr))}
.relay:disabled{cursor:not-allowed;opacity:.6}.relay .why{color:#f87171;font-size:13px}
.swrow,.wrow{display:flex;gap:8px;align-items:center;flex-wrap:wrap;padding:8px 0;border-bottom:1px solid var(--line)}
.swrow .what{flex:1 1 190px;min-width:0;overflow-wrap:anywhere}.swrow input[type=text]{flex:1 1 170px;min-width:0}
.swrow .ord button{padding:8px 11px}.wrow input[type=text],.wrow input[type=password]{flex:1 1 170px;min-width:0}
.swrow.hid .what,.swrow.hid input[type=text]{opacity:.5}
.pick{display:grid;grid-template-columns:repeat(auto-fill,minmax(200px,1fr));gap:4px 12px;margin:6px 0 14px}
.pick label{font-size:14px;overflow-wrap:anywhere}
</style></head><body>
<header>
 <div class="htop">
  <img class="hlogo" src="/logo.png" alt="DEC">
  <div class="hinfo">
   <div class="loc" id="hLoc">&nbsp;</div>
   <div class="sub" id="hSub"></div>
  </div>
 </div>
 <div class="chips" id="chips"></div>
</header>
<nav>
 <a data-t="dash" class="act">Dashboard</a><a data-t="sw" class="adm">Switches</a>
 <a data-t="cfg" class="adm">Config</a><a data-t="users" class="adm">Users</a><a data-t="acct">Account</a>
</nav>
<main>
<div class="banner" id="mqWarn" style="display:none;background:#7f1d1d"></div>

<!-- DASHBOARD -->
<section id="dash" class="act">
 <div class="card"><h2>Switches on the panel</h2><div class="grid" id="dashGrid"></div><div class="mut" id="dashNote"></div></div>
</section>

<!-- SWITCHES (admin) -->
<section id="sw">
 <div class="card"><h2>Switch list <button class="b" onclick="saveSw()">Save</button></h2>
  <div class="mut">The touchscreen shows the ticked switches in this order. Leave a name blank to use the relay's own name
   from its controller. Changes appear on the screen as soon as you save.</div>
  <div class="banner" id="swDirty" style="display:none;margin:10px 0 0">Unsaved changes - click <b>Save</b> to apply them.</div>
  <div id="swList"></div><div class="msg" id="swMsg"></div></div>
 <div class="card"><h2>Add relays found on the broker <button class="b sec" onclick="loadDev()">Refresh</button></h2>
  <div id="devList" class="mut"></div></div>
 <form class="card" id="manForm"><h2>Add by hand <button class="b sec">Add</button></h2>
  <div class="row"><select name="t"><option value="modbus">Relay controller</option><option value="tasmota">Tasmota</option></select>
   <input name="d" placeholder="Device ID, e.g. relay-a1b2c3" maxlength="64" required>
   <input name="r" type="number" min="1" max="32" placeholder="Relay" style="width:90px" required></div>
  <div class="mut" style="margin-top:6px">For a device that is offline now. The ID is on its own web page (Tasmota: its Topic).</div></form>
</section>

<!-- CONFIG (admin) -->
<section id="cfg">
 <form class="card" id="dispForm"><h2>Touchscreen <button class="b">Save display</button></h2>
  <div class="two">
   <div><label class="f">Switches per page</label><select class="w" name="grid">
    <option value="2x2">4 (2 x 2, largest)</option><option value="3x2">6 (3 x 2)</option><option value="4x2">8 (4 x 2)</option>
    <option value="2x3">6 (2 wide x 3)</option><option value="3x3">9 (3 x 3)</option><option value="4x3">12 (4 x 3, smallest)</option></select></div>
   <div><label class="f">Mounting</label><select class="w" name="flip"><option value="0">Normal</option><option value="1">Rotated 180&deg;</option></select></div>
   <div><label class="f">Brightness (10-100 %)</label><input class="w" name="bri" type="number" min="10" max="100" required></div>
   <div><label class="f">Blank the screen after (seconds without a touch, 0 = never)</label><input class="w" name="dimS" type="number" min="0" max="3600" required></div>
   <div><label class="f">Brightness while idle (0 = blank, or % of normal to only dim)</label><input class="w" name="dim" type="number" min="0" max="100" required></div>
  </div><div class="mut" style="margin-top:8px">Applied at once. The first touch on a blank or dimmed screen only wakes it.</div>
  <div class="msg" id="dispMsg"></div></form>

 <form class="card" id="cfgForm"><h2>Device configuration <button class="b">Save &amp; reboot</button></h2>
  <div class="two">
   <div><label class="f">Physical location</label><input class="w" name="location" maxlength="64" placeholder="Lobby entrance"></div>
   <div><label class="f">Panel name (shown at the top of the screen)</label><input class="w" name="deviceName" maxlength="48"></div>
   <div><label class="f">Device ID (http://ID.local and MQTT client) — a-z 0-9 -</label><input class="w" name="deviceId">
    <div class="mut" id="defId"></div></div>
  </div>
  <h2 style="margin-top:18px">WiFi networks <span class="row"><button type="button" class="b sec" id="scanBtn" onclick="wifiScan()">&#128246; Scan</button>
   <button type="button" class="b sec" onclick="addNet('')">+ Add</button></span></h2>
  <div class="mut">Up to <span id="maxW">5</span>. The panel connects to the strongest one in range, and to another one if it is lost.</div>
  <div id="nets"></div><div id="wifiList"></div>
  <div class="two">
   <div><label class="f">Setup AP password (SSID = MAC, min 8 chars)</label><input class="w" name="apPass" type="password" placeholder="leave blank to keep" autocomplete="new-password"></div>
   <div><label class="f">Disable the setup AP 5 min after boot (only when connected)</label>
    <select name="apAutoOff"><option value="1">Yes</option><option value="0">No, keep it on</option></select></div>
  </div>
  <h2 style="margin-top:18px">Network</h2>
  <div class="two">
   <div style="grid-column:1/-1"><label class="f">Current</label><div id="ipCur" class="mut"></div></div>
   <div><label class="f">IP addressing on WiFi network 1 (the others always use DHCP)</label>
    <select name="ipMode" onchange="ipShow()"><option value="dhcp">DHCP (automatic)</option><option value="static">Static</option></select></div>
   <div id="ipCopyBox" style="display:none"><label class="f">&nbsp;</label>
    <button type="button" class="b sec" onclick="ipCopy()">Copy current settings</button></div>
  </div>
  <div class="two" id="ipStatic" style="display:none">
   <div><label class="f">IP address</label><input class="w" name="ipAddr" placeholder="192.168.1.50" inputmode="decimal"></div>
   <div><label class="f">Subnet mask</label><input class="w" name="ipMask" placeholder="255.255.255.0" inputmode="decimal"></div>
   <div><label class="f">Gateway</label><input class="w" name="ipGw" placeholder="192.168.1.1" inputmode="decimal"></div>
   <div><label class="f">DNS 1 (blank = gateway)</label><input class="w" name="ipDns1" placeholder="192.168.1.1" inputmode="decimal"></div>
   <div><label class="f">DNS 2 (optional)</label><input class="w" name="ipDns2" placeholder="8.8.8.8" inputmode="decimal"></div>
   <div class="mut" style="grid-column:1/-1">Pick an address outside your router's DHCP range (or reserve it in the router).
    After saving, the device reboots and is reachable at the new address. If it can't be reached, connect to its own
    WiFi (SSID = MAC) at http://192.168.4.1 within 5 minutes of power-up and fix the settings.</div>
  </div>
  <div class="msg" id="ipMsg"></div>
  <h2 style="margin-top:18px">MQTT</h2>
  <div class="two">
   <div style="grid-column:1/-1"><label class="f">Status</label><div id="mqStat" class="mut"></div></div>
   <div><label class="f">Enabled</label><select name="mqttEn"><option value="1">Yes</option><option value="0">No</option></select></div>
   <div><label class="f">Broker host / IP (the broker computer's LAN address, not localhost)</label><input class="w" name="mqttHost" placeholder="e.g. 192.168.1.50"></div>
   <div><label class="f">Port</label><input class="w" name="mqttPort" type="number" min="1" max="65535"></div>
   <div><label class="f">Username</label><input class="w" name="mqttUser"></div>
   <div><label class="f">Password <span id="mpSet"></span></label><input class="w" name="mqttPass" type="password" placeholder="leave blank to keep">
    <label class="mut"><input type="checkbox" name="clearMqttPass" value="1"> clear</label></div>
  </div>
  <h2 style="margin-top:18px">Time</h2>
  <div class="two">
   <div><label class="f">Timezone</label><select class="w" id="tzSel" onchange="tzPick()"></select>
    <input class="w" name="tz" id="tzCustom" placeholder="POSIX TZ string, e.g. PHT-8" style="display:none;margin-top:6px">
    <div class="mut" id="tzHint"></div></div>
   <div><label class="f">NTP server (optional)</label><input class="w" name="ntp" placeholder="pool.ntp.org"></div>
   <div><label class="f">MQTT server-time topic (blank = off)</label><input class="w" name="timeTopic" placeholder="server_data/timeSync"></div>
  </div>
  <div class="msg" id="cfgMsg"></div>
 </form>

 <div class="card"><h2>System</h2><div class="row">
  <button class="b sec" onclick="sys('reboot')">Reboot</button>
  <button class="b bad" onclick="sys('factory-reset')">Factory reset</button></div>
  <div class="mut" style="margin-top:8px">Factory reset erases WiFi, MQTT, the switch list, display settings and users (back to admin/admin).</div></div>
</section>

<!-- USERS (admin) -->
<section id="users">
 <div class="card"><h2>Users</h2>
  <table id="usersTbl"><thead><tr><th>User</th><th>Role</th><th></th></tr></thead><tbody id="usersBody"></tbody></table>
  <div class="msg" id="usersMsg"></div><div id="tempBox"></div>
  <div class="mut" style="margin-top:6px"><b>Reset</b> gives the user a random temporary password, shown once here.
   They can change it on their Account tab. To change your own password, use Account.</div></div>
 <form class="card" id="addUser"><h2>Add / update user <button class="b">Save</button></h2>
  <div class="row"><input name="user" placeholder="username" required>
  <input name="pass" type="password" placeholder="password (min 6)">
  <select name="role"><option value="user">User (operate switches)</option><option value="admin">Admin (full)</option></select></div>
  <div class="mut" style="margin-top:6px">New user: enter a username, an initial password and a role; they can change the password on their Account tab.
   Existing user: leave the password empty to change only the role.</div></form>
</section>

<!-- ACCOUNT -->
<section id="acct">
 <form class="card" id="pwForm"><h2>Change my password <button class="b">Change</button></h2>
  <div class="row"><input name="old" type="password" placeholder="current password" autocomplete="current-password" required>
  <input name="new" type="password" placeholder="new password (min 6)" autocomplete="new-password" minlength="6" required>
  <input name="confirm" type="password" placeholder="new password again" autocomplete="new-password" required></div>
  <div class="msg" id="pwMsg"></div></form>
 <div class="card"><h2>Session</h2><div class="row"><span class="mut" id="whoami"></span>
  <button class="b sec" onclick="syncTime(true)">Sync device time from this browser</button>
  <button class="b bad" onclick="logout()">Log out</button></div><div class="msg" id="timeMsg"></div></div>
</section>
</main>
<script>
const $=id=>document.getElementById(id);
const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
let S=null, isAdmin=false, busy=false;
async function api(path,data){
  const opt=data?{method:'POST',body:new URLSearchParams(data)}:{};
  const r=await fetch(path,opt);
  if(r.status===401){location='/login';throw 0;}
  const j=await r.json().catch(()=>({}));
  if(!r.ok)throw new Error(j.error||('HTTP '+r.status));
  return j;
}
function msg(id,t,bad){const e=$(id);e.textContent=t;e.style.color=bad?'#f87171':'#4ade80';}
// ---------- tabs ----------
document.querySelectorAll('nav a').forEach(a=>a.onclick=()=>{
  document.querySelectorAll('nav a,section').forEach(x=>x.classList.remove('act'));
  a.classList.add('act');$(a.dataset.t).classList.add('act');
  if(a.dataset.t==='sw'){if(!swDirty)loadSw();loadDev();}
  if(a.dataset.t==='cfg')loadCfg();
  if(a.dataset.t==='users')loadUsers();
});

// ---------- dashboard ----------
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+'d ':'')+h+'h '+m+'m';}
function render(){
  $('hLoc').textContent=S.location||'(no location set)';
  $('hSub').textContent=`${S.name} · ${S.id} · http://${S.id}.local · MAC ${S.mac} · fw ${S.fw}`;
  const c=[];
  c.push(`<span class="chip ${S.timeValid?'ok':'bad'}">&#128337; ${esc(S.time)}</span>`);
  c.push(`<span class="chip ${S.ip?'ok':'bad'}">WiFi ${S.ip?esc(S.ssid)+' '+esc(S.ip)+' '+S.rssi+' dBm':'not connected'}</span>`);
  if(S.ap)c.push(`<span class="chip">AP ${esc(S.mac)} active</span>`);
  c.push(`<span class="chip ${S.mqtt?'ok':(S.mqttEn?'bad':'')}" title="${esc(S.mqttStatus)}">MQTT ${S.mqtt?'connected':(S.mqttEn?'disconnected':'disabled')}</span>`);
  c.push(`<span class="chip">up ${fmtUp(S.uptime)}</span>`);
  $('chips').innerHTML=c.join('');
  $('mqStat').textContent=S.mqttStatus;$('mqStat').style.color=S.mqtt?'#4ade80':(S.mqttEn?'#f87171':'');
  $('mqWarn').style.display=S.mqttEn&&!S.mqtt&&!/^connecting/.test(S.mqttStatus)?'block':'none';
  $('mqWarn').textContent='\u26A0 MQTT: '+S.mqttStatus;
  const vis=S.switches.map((w,i)=>({w,i})).filter(x=>x.w.vis),hidden=S.switches.length-vis.length;
  $('dashGrid').innerHTML=vis.map(({w,i})=>`<button class="relay ${w.on?'on':''} ${w.pend?'pend':''}" ${w.why||w.pend?'disabled':''} onclick="flip(${i})">
    <div class="n">${esc(w.dev)}</div><div class="nm" title="${esc(w.label)}">${esc(w.label)}</div>
    <div class="s">${w.pend?'...':w.known?(w.on?'ON':'OFF'):'?'}</div>${w.fail?'<div class="why">No response</div>':w.why?`<div class="why">${esc(w.why)}</div>`:''}</button>`).join('');
  $('dashNote').textContent=!S.switches.length?(isAdmin?'No switches yet: add them on the Switches tab.':'No switches yet: an admin can add them.')
    :hidden?`${hidden} more in the list, hidden from the panel.`:'';
}
async function refresh(){
  if(busy)return;busy=true;
  try{S=await api('/api/state');isAdmin=S.role==='admin';
    document.body.classList.toggle('admin',isAdmin);
    $('whoami').textContent=`Signed in as ${S.user} (${S.role})`;render();}catch(e){}
  busy=false;}
async function flip(i){const w=S.switches[i];
  try{await api('/api/switch',{i,state:w.on?'off':'on',rev:S.rev});w.pend=true;render();setTimeout(refresh,400);}catch(e){alert(e.message);refresh();}}
async function syncTime(show){try{const j=await api('/api/time',{epoch:Math.floor(Date.now()/1000)});
  if(show)msg('timeMsg','Device time '+j.result+': '+j.time);refresh();}catch(e){if(show)msg('timeMsg',e.message,1);}}
// ---------- switch list ----------
let sw=[],devs=[],swDirty=false;
const MAXSW=32;
function dirtySw(){swDirty=true;$('swDirty').style.display='block';msg('swMsg','');}
async function loadSw(){try{sw=await api('/api/switches');swDirty=false;$('swDirty').style.display='none';drawSw();}catch(e){msg('swMsg',e.message,1);}}
async function loadDev(){try{devs=await api('/api/devices');drawDev();drawSw();}catch(e){$('devList').textContent=e.message;}}
const ownName=w=>{const d=devs.find(x=>x.d===w.d),r=d&&d.relays.find(x=>x.r===w.r);return r&&r.n||'Relay '+w.r;};
const devName=id=>{const d=devs.find(x=>x.d===id);return d&&d.name?d.name+' ('+id+')':id;};
function drawSw(){
  $('swList').innerHTML=sw.map((w,k)=>`<div class="swrow ${w.v?'':'hid'}">
   <label title="Show on the touchscreen"><input type="checkbox" ${w.v?'checked':''} onchange="sw[${k}].v=this.checked?1:0;dirtySw();drawSw()"> Show</label>
   <div class="what">${esc(devName(w.d))}<div class="mut">Relay ${w.r}${w.t==='tasmota'?' · Tasmota':''}</div></div>
   <input type="text" aria-label="Display name" maxlength="24" placeholder="${esc(ownName(w))}" value="${esc(w.n)}" oninput="sw[${k}].n=this.value;dirtySw()">
   <span class="ord"><button class="b sec" ${k?'':'disabled'} onclick="moveSw(${k},-1)" title="Move up">&#8593;</button>
   <button class="b sec" ${k<sw.length-1?'':'disabled'} onclick="moveSw(${k},1)" title="Move down">&#8595;</button>
   <button class="b bad" onclick="sw.splice(${k},1);dirtySw();drawSw();drawDev()" title="Remove">&times;</button></span></div>`).join('')
   ||'<div class="mut" style="margin-top:10px">The list is empty. Tick relays below to add them.</div>';
}
function moveSw(k,by){[sw[k],sw[k+by]]=[sw[k+by],sw[k]];dirtySw();drawSw();}
function drawDev(){
  $('devList').innerHTML=devs.map((d,i)=>`<div style="color:var(--txt);margin-top:8px"><b>${esc(d.name||d.d)}</b> <span class="mut">${esc(d.d)}${d.loc?' · '+esc(d.loc):''}</span>
    <span class="chip ${d.online?'ok':'bad'}">${d.online?'online':'offline'}</span></div>
   <div class="pick">${d.relays.map(r=>`<label><input type="checkbox" ${sw.some(w=>w.d===d.d&&w.r===r.r)?'checked':''} onchange="pick(${i},${r.r},this)"> ${r.r}${r.n?' - '+esc(r.n):''}</label>`).join('')
    ||'<span class="mut">No relays reported yet</span>'}</div>`).join('')
   ||(S&&S.mqtt?'Nothing heard yet. Controllers report every 10 s; Tasmota devices up to every 5 min.':'The panel is not connected to the MQTT broker, so no devices can be found. Set it up in Config.');
}
function addSw(t,d,r){if(sw.length>=MAXSW){alert('The list is full ('+MAXSW+' switches).');return false;}
  if(sw.some(w=>w.d===d&&w.r===r)){alert('That relay is already in the list.');return false;}
  sw.push({t,d,r,n:'',v:1});dirtySw();drawSw();return true;}
function pick(i,r,box){const d=devs[i];
  if(box.checked){if(!addSw(d.t,d.d,r))box.checked=false;}
  else{sw=sw.filter(w=>!(w.d===d.d&&w.r===r));dirtySw();drawSw();}}
$('manForm').onsubmit=e=>{e.preventDefault();const f=e.target;if(addSw(f.t.value,f.d.value.trim(),+f.r.value)){f.r.value='';drawDev();}};
async function saveSw(){try{await api('/api/switches',{data:JSON.stringify(sw)});await loadSw();
  msg('swMsg',`Saved - ${sw.filter(w=>w.v).length} on the touchscreen now.`);refresh();}catch(e){msg('swMsg',e.message,1);}}

// ---------- network (DHCP / static) ----------
let ipCurrent={};
function ipShow(){const f=$('cfgForm'),st=f.ipMode.value==='static';
  $('ipStatic').style.display=st?'':'none';$('ipCopyBox').style.display=st&&ipCurrent.ip?'':'none';}
function ipCopy(){const f=$('cfgForm'),k=ipCurrent;f.ipAddr.value=k.ip||'';f.ipMask.value=k.mask||'';f.ipGw.value=k.gw||'';
  f.ipDns1.value=k.dns1||'';f.ipDns2.value=k.dns2||'';msg('ipMsg','Copied - change the IP address if you want a different one.');}
const ipNum=v=>{const m=String(v).trim().match(/^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/);
  if(!m||m.slice(1).some(x=>+x>255))return null;return((+m[1]<<24)>>>0)+(+m[2]<<16)+(+m[3]<<8)+(+m[4]);};
function ipCheck(){                        // same rules as the device; '' = OK
  const f=$('cfgForm');if(f.ipMode.value!=='static')return '';
  const i=ipNum(f.ipAddr.value),m=ipNum(f.ipMask.value),g=ipNum(f.ipGw.value);
  if(i===null)return 'Static IP: the IP address is not valid (e.g. 192.168.1.50)';
  if(m===null)return 'Static IP: the subnet mask is not valid (e.g. 255.255.255.0)';
  if(g===null)return 'Static IP: the gateway is not valid (e.g. 192.168.1.1)';
  for(const [n,l] of [['ipDns1','DNS 1'],['ipDns2','DNS 2']])if(f[n].value.trim()&&ipNum(f[n].value)===null)return `Static IP: ${l} is not valid`;
  const inv=(~m)>>>0;
  if(!m||((inv&(inv+1))>>>0)!==0||inv<3)return 'Static IP: the subnet mask is not valid (e.g. 255.255.255.0)';
  if(((i&m)>>>0)!==((g&m)>>>0))return 'Static IP: the gateway is not in the same subnet as the IP address';
  if(((i&inv)>>>0)===0||((i&inv)>>>0)===inv)return 'Static IP: the IP address is the network or broadcast address of the subnet';
  if(((g&inv)>>>0)===0||((g&inv)>>>0)===inv)return 'Static IP: the gateway is the network or broadcast address of the subnet';
  if(i===g)return 'Static IP: the IP address and the gateway must be different';
  const a=i>>>24;if(a===0||a===127||a>=224)return 'Static IP: the IP address is not usable';
  return '';
}
// ---------- config ----------
// Timezones as POSIX TZ strings (what the ESP32 uses); daylight-saving rules are built in.
const TZS=[
 ['Asia / Pacific',[['Philippines - Manila (UTC+8)','PHT-8'],['Singapore (UTC+8)','SGT-8'],['Malaysia - Kuala Lumpur (UTC+8)','MYT-8'],
  ['China - Beijing, Shanghai (UTC+8)','CST-8'],['Hong Kong (UTC+8)','HKT-8'],['Taiwan - Taipei (UTC+8)','CST-8'],['Australia - Perth (UTC+8)','AWST-8'],
  ['Indonesia - Jakarta (UTC+7)','WIB-7'],['Thailand, Vietnam (UTC+7)','ICT-7'],['Bangladesh - Dhaka (UTC+6)','BST-6'],['Nepal (UTC+5:45)','NPT-5:45'],
  ['India, Sri Lanka (UTC+5:30)','IST-5:30'],['Pakistan (UTC+5)','PKT-5'],['Japan - Tokyo (UTC+9)','JST-9'],['Korea - Seoul (UTC+9)','KST-9'],
  ['Australia - Darwin (UTC+9:30)','ACST-9:30'],['Australia - Adelaide (UTC+9:30, DST)','ACST-9:30ACDT,M10.1.0,M4.1.0/3'],
  ['Australia - Brisbane (UTC+10)','AEST-10'],['Australia - Sydney, Melbourne (UTC+10, DST)','AEST-10AEDT,M10.1.0,M4.1.0/3'],
  ['Guam (UTC+10)','ChST-10'],['New Zealand - Auckland (UTC+12, DST)','NZST-12NZDT,M9.5.0,M4.1.0/3']]],
 ['Middle East / Africa',[['UAE - Dubai (UTC+4)','GST-4'],['Iran - Tehran (UTC+3:30)','IRST-3:30'],['Saudi Arabia - Riyadh (UTC+3)','AST-3'],
  ['Turkey - Istanbul (UTC+3)','TRT-3'],['Kenya - Nairobi (UTC+3)','EAT-3'],['Egypt - Cairo (UTC+2, DST)','EET-2EEST,M4.5.5/0,M10.5.4/24'],
  ['South Africa (UTC+2)','SAST-2'],['Nigeria - Lagos (UTC+1)','WAT-1']]],
 ['Europe',[['UK - London (UTC+0, DST)','GMT0BST,M3.5.0/1,M10.5.0'],['Ireland - Dublin (UTC+0, DST)','GMT0IST,M3.5.0/1,M10.5.0'],
  ['Portugal - Lisbon (UTC+0, DST)','WET0WEST,M3.5.0/1,M10.5.0'],['Central Europe - Paris, Berlin, Rome (UTC+1, DST)','CET-1CEST,M3.5.0,M10.5.0/3'],
  ['Eastern Europe - Athens, Kyiv (UTC+2, DST)','EET-2EEST,M3.5.0/3,M10.5.0/4'],['Russia - Moscow (UTC+3)','MSK-3']]],
 ['Americas',[['US Eastern - New York (UTC-5, DST)','EST5EDT,M3.2.0,M11.1.0'],['US Central - Chicago (UTC-6, DST)','CST6CDT,M3.2.0,M11.1.0'],
  ['US Mountain - Denver (UTC-7, DST)','MST7MDT,M3.2.0,M11.1.0'],['US Arizona - Phoenix (UTC-7)','MST7'],['US Pacific - Los Angeles (UTC-8, DST)','PST8PDT,M3.2.0,M11.1.0'],
  ['US Alaska (UTC-9, DST)','AKST9AKDT,M3.2.0,M11.1.0'],['US Hawaii (UTC-10)','HST10'],['Canada Atlantic - Halifax (UTC-4, DST)','AST4ADT,M3.2.0,M11.1.0'],
  ['Canada Newfoundland (UTC-3:30, DST)','NST3:30NDT,M3.2.0,M11.1.0'],['Mexico - Mexico City (UTC-6)','CST6'],['Colombia, Peru (UTC-5)','COT5'],
  ['Brazil - Sao Paulo (UTC-3)','BRT3'],['Argentina - Buenos Aires (UTC-3)','ART3']]],
 ['Fixed UTC offset (no DST)',[['UTC (UTC+0)','UTC0']].concat(Array.from({length:26},(_,i)=>i-12).filter(h=>h).map(h=>[`UTC${h>0?'+':''}${h}`,`UTC${h>0?'-':'+'}${Math.abs(h)}`]))]];
function fillTz(){const S=$('tzSel');if(S.options.length)return;
  S.innerHTML=TZS.map(([g,l])=>`<optgroup label="${g}">`+l.map(([n,v])=>`<option value="${esc(v)}">${esc(n)}</option>`).join('')+'</optgroup>').join('')
   +'<option value="custom">Custom (type a POSIX TZ string)...</option>';}
function setTz(v){fillTz();const S=$('tzSel');S.value=v;if(S.selectedIndex<0||S.value!==v)S.value='custom';$('tzCustom').value=v;tzShow();}
function tzPick(){const S=$('tzSel');if(S.value!=='custom')$('tzCustom').value=S.value;tzShow();if(S.value==='custom')$('tzCustom').focus();}
function tzShow(){const c=$('tzSel').value==='custom';$('tzCustom').style.display=c?'':'none';
  $('tzHint').textContent=c?'e.g. PHT-8, UTC0, CET-1CEST,M3.5.0,M10.5.0/3 (sign is reversed: UTC+8 is written -8)':'';$('tzHint').style.display=c?'':'none';}
let nets=[],maxNets=5;                       // {ssid, pass, open, set}; set = the panel has a password for it
function drawNets(){
  $('maxW').textContent=maxNets;
  $('nets').innerHTML=nets.map((n,k)=>`<div class="wrow"><span class="mut">${k+1}</span>
   <input type="text" aria-label="Network name" maxlength="32" placeholder="network name (SSID)" value="${esc(n.ssid)}" autocomplete="off" oninput="nets[${k}].ssid=this.value">
   <input type="password" aria-label="Password" maxlength="63" placeholder="${n.open?'open network':n.set?'saved - leave blank to keep':'password'}" value="${esc(n.pass)}" ${n.open?'disabled':''} autocomplete="new-password" oninput="nets[${k}].pass=this.value">
   <label class="mut"><input type="checkbox" ${n.open?'checked':''} onchange="nets[${k}].open=this.checked;drawNets()"> Open</label>
   <button type="button" class="b sec" ${k?'':'disabled'} onclick="[nets[${k}],nets[${k-1}]]=[nets[${k-1}],nets[${k}]];drawNets()" title="Move up">&#8593;</button>
   <button type="button" class="b bad" onclick="nets.splice(${k},1);drawNets()" title="Remove">&times;</button></div>`).join('')
   ||'<div class="mut" style="margin:8px 0">No networks yet. Scan, or add one by name.</div>';
}
function addNet(ssid,open){
  if(ssid&&nets.some(n=>n.ssid===ssid))return;
  if(nets.length>=maxNets)return alert(`At most ${maxNets} networks. Remove one first.`);
  nets.push({ssid,pass:'',open:!!open,set:false});drawNets();
  const row=$('nets').lastElementChild.querySelectorAll('input');(ssid?row[1]:row[0]).focus();
}
const bars=r=>r>=-55?'\u2582\u2584\u2586\u2588':r>=-67?'\u2582\u2584\u2586_':r>=-78?'\u2582\u2584__':'\u2582___';
async function wifiScan(){
  const L=$('wifiList'),B=$('scanBtn');
  B.disabled=true;L.innerHTML='<div class="mut">Scanning nearby networks (a few seconds)... If you are on the AP, the page may pause briefly.</div>';
  const fail=t=>{L.innerHTML=`<div class="msg" style="color:#f87171">${esc(t)}</div>`;B.disabled=false;};
  try{await api('/api/wifi/scan',{});}catch(e){return fail(e.message);}
  const t0=Date.now();
  const poll=async()=>{
    let j;try{j=await api('/api/wifi/scan');}catch(e){if(Date.now()-t0<20000)return setTimeout(poll,1000);return fail('Lost connection during scan - try again');}
    if(j.state==='scanning'&&Date.now()-t0<20000)return setTimeout(poll,800);
    B.disabled=false;
    if(j.state!=='done')return fail('Scan failed - try again');
    L.innerHTML=j.networks.map(w=>`<button type="button" class="net" data-s="${esc(w.ssid)}" data-o="${w.open?1:''}">
      <span><span class="bars">${bars(w.rssi)}</span>${esc(w.ssid)} ${w.open?'':'&#128274;'}</span><span class="meta">${w.rssi} dBm · ch ${w.ch}</span></button>`).join('')
      ||'<div class="mut">No networks found. Hidden networks must be added by name.</div>';
    L.querySelectorAll('.net').forEach(b=>b.onclick=()=>addNet(b.dataset.s,b.dataset.o));
  };
  setTimeout(poll,1500);
}
async function loadCfg(){try{const c=await api('/api/config');const f=$('cfgForm'),d=$('dispForm');
  for(const k of ['deviceId','deviceName','location','mqttHost','mqttPort','mqttUser','ntp','timeTopic','ipAddr','ipMask','ipGw','ipDns1','ipDns2'])f[k].value=c[k]??'';
  setTz(c.tz||'UTC0');
  nets=c.wifi.map(n=>({ssid:n.ssid,pass:'',open:!n.set,set:n.set}));maxNets=c.maxWifi;drawNets();$('wifiList').innerHTML='';
  f.ipMode.value=c.ipMode;if(!f.ipMask.value)f.ipMask.value='255.255.255.0';
  ipCurrent=c.ipCur||{};const k=ipCurrent;
  $('ipCur').textContent=k.ip?`${k.mode==='static'?'Static':'DHCP'} on ${k.ssid}: IP ${k.ip} · mask ${k.mask} · gateway ${k.gw}`
    +(k.dns1?` · DNS ${k.dns1}${k.dns2?', '+k.dns2:''}`:''):'Not connected to WiFi';
  ipShow();
  f.apAutoOff.value=c.apAutoOff?'1':'0';f.mqttEn.value=c.mqttEn?'1':'0';f.mqttPass.value='';f.apPass.value='';f.clearMqttPass.checked=false;
  $('defId').textContent='Default: '+c.defaultId;$('mpSet').textContent=c.mqttPassSet?'(set)':'(not set)';
  d.grid.value=c.disp.cols+'x'+c.disp.rows;d.flip.value=c.disp.flip;for(const x of ['bri','dim','dimS'])d[x].value=c.disp[x];
 }catch(e){msg('cfgMsg',e.message,1);}}
$('dispForm').onsubmit=async e=>{e.preventDefault();const f=e.target,[cols,rows]=f.grid.value.split('x');
  try{await api('/api/display',{cols,rows,flip:f.flip.value,bri:f.bri.value,dim:f.dim.value,dimS:f.dimS.value});msg('dispMsg','Saved - applied now.');}
  catch(err){msg('dispMsg',err.message,1);}};
$('cfgForm').onsubmit=async e=>{e.preventDefault();
  const ipErr=ipCheck();if(ipErr){msg('ipMsg',ipErr,1);msg('cfgMsg',ipErr,1);return;}msg('ipMsg','');
  if(!nets.length&&!confirm('No WiFi network is listed: the panel will only be reachable on its own setup AP. Continue?'))return;
  if(!confirm('Save configuration and reboot?'+lostSw()))return;
  const fd=new FormData(e.target);fd.set('wifi',JSON.stringify(nets.map(n=>({ssid:n.ssid,pass:n.pass,open:n.open}))));
  try{const j=await api('/api/config',Object.fromEntries(fd));
    waitRestart('Saved. Rebooting...',['http://'+j.deviceId+'.local',fd.get('ipMode')==='static'?'http://'+fd.get('ipAddr').trim():'']);}
  catch(err){msg('cfgMsg',err.message,1);}};
const lostSw=()=>swDirty?'\n\nUnsaved changes to the switch list will be lost.':'';
async function sys(what){const reset=what==='factory-reset';
  if(!confirm((reset?'ERASE ALL SETTINGS and reboot?':'Reboot now?')+lostSw()))return;
  try{await api('/api/'+what,{});waitRestart(reset?'Settings erased. Rebooting...':'Rebooting...',[reset?'http://192.168.4.1':'http://'+S.id+'.local'],reset);}catch(e){alert(e.message);}}

// ---------- restart ----------
// Leave the app, wait until the panel is back, then open its login page. The panel may return at another
// address (new Device ID or static IP), so those are tried as well as the current one.
function waitRestart(title,others,reset){
  busy=true;swDirty=false;                    // stops the 2 s refresh
  const t0=Date.now(),here=location.origin,ap=esc(S.mac);
  const urls=[...new Set([...others,location.hostname.endsWith('.local')&&S.ip&&!reset?'http://'+S.ip:''])].filter(u=>u&&u!==here);
  document.title='Rebooting...';
  document.body.innerHTML=`<div id="wait" role="status"><img class="hlogo" src="/logo.png" alt="DEC"><h2>${title}</h2>
    <div>Reconnect at ${others.filter(u=>u).map(u=>`<a href="${esc(u)}/login">${esc(u)}</a>`).join(' or ')}</div>
    <div class="spin"></div><div class="mut">The login page opens by itself when the panel is ready. This can take up to a minute.</div>
    ${reset?`<p>Join the panel's setup WiFi <b>${ap}</b> (password 12345678) to continue.</p>`:''}
    <div id="waitHelp" style="display:none"><p>This is taking longer than usual. Still trying...</p>
     <p class="mut">Check that this device is on the same network as the panel, then try
      ${[here,...urls].map(u=>`<a href="${esc(u)}/login">${esc(u)}</a>`).join(' or ')}.<br>The panel's Info page shows its address.
      If it can't join your WiFi, connect to its setup WiFi <b>${ap}</b> and open <a href="http://192.168.4.1/login">http://192.168.4.1</a>.</p></div></div>`;
  let done=false;
  const go=u=>{if(!done){done=true;location.replace(u+'/login');}};
  // Same address: sessions are lost in a restart, so "login required" proves that it has restarted.
  const tryHere=async()=>{const c=new AbortController(),t=setTimeout(()=>c.abort(),4000);
    try{if((await fetch('/api/state',{cache:'no-store',signal:c.signal})).status===401)go(here);}catch(e){}clearTimeout(t);};
  // Other address: the browser only lets us load an image from it, so look for the panel's logo.
  const tryOther=u=>new Promise(ok=>{const i=new Image(),t=setTimeout(()=>{i.src='';ok();},4000);
    i.onload=()=>{clearTimeout(t);if(i.naturalWidth===240)go(u);ok();};i.onerror=()=>{clearTimeout(t);ok();};i.src=u+'/logo.png?'+Date.now();});
  const poll=async()=>{
    if(Date.now()-t0>45000)$('waitHelp').style.display='';
    await tryHere();
    if(!done)await Promise.all(urls.map(tryOther));
    if(!done)setTimeout(poll,2000);};
  setTimeout(poll,5000);                      // it restarts 1.5 s after answering: no old replies by then
}

// ---------- users ----------
async function loadUsers(){try{const u=await api('/api/users');
  const me=S&&S.user;
  $('usersBody').innerHTML=u.map(x=>`<tr><td class="u-name">${esc(x.user)}${x.user===me?' <span class="mut">(you)</span>':''}</td><td class="u-role"><span class="mlabel">Role: </span>${x.role}</td>
   <td class="u-act">${x.user===me?'':`<button class="b sec" onclick="resetPw('${esc(x.user)}')">Reset password</button>
   <button class="b bad" onclick="delUser('${esc(x.user)}')">Delete</button>`}</td></tr>`).join('');}catch(e){msg('usersMsg',e.message,1);}}
async function resetPw(u){
  if(!confirm(`Reset the password of ${u}?\n\nThey will be logged out and get a temporary password, which you then give to them.`))return;
  $('tempBox').innerHTML='';
  try{const j=await api('/api/users/reset',{user:u});msg('usersMsg','');
    $('tempBox').innerHTML=`<div class="banner" style="background:#14532d;margin-top:8px">Temporary password for <b>${esc(u)}</b>:<br>
      <span class="temp">${esc(j.tempPass)}</span><br>Give it to ${esc(u)} now - it is not shown again. They can change it on their Account tab.</div>`;
    loadUsers();}catch(e){msg('usersMsg',e.message,1);}}
async function delUser(u){if(!confirm('Delete user '+u+'?'))return;try{await api('/api/users/delete',{user:u});loadUsers();}catch(e){msg('usersMsg',e.message,1);}}
$('addUser').onsubmit=async e=>{e.preventDefault();try{await api('/api/users',Object.fromEntries(new FormData(e.target)));e.target.reset();msg('usersMsg','Saved');loadUsers();}catch(err){msg('usersMsg',err.message,1);}};

// ---------- account ----------
function pwMatch(){const f=$('pwForm');if(!f.confirm.value)return msg('pwMsg','');
  f.new.value===f.confirm.value?msg('pwMsg','Passwords match'):msg('pwMsg','The new passwords don\'t match',1);}
$('pwForm').new.oninput=pwMatch;$('pwForm').confirm.oninput=pwMatch;
$('pwForm').onsubmit=async e=>{e.preventDefault();const f=e.target;
  if(f.new.value!==f.confirm.value){msg('pwMsg','The new passwords don\'t match - type them again',1);f.confirm.focus();return;}
  try{await api('/api/password',Object.fromEntries(new FormData(f)));f.reset();msg('pwMsg','Password changed');refresh();}catch(err){msg('pwMsg',err.message,1);}};
async function logout(){await fetch('/api/logout',{method:'POST'});location='/login';}
window.onbeforeunload=e=>{if(swDirty)e.preventDefault();};
refresh().then(()=>syncTime(false));   // browser clock -> device clock (applied only if it is off by > 5 s)
setInterval(refresh,2000);
</script></body></html>)rawliteral";
