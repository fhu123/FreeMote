#pragma once
#include <Arduino.h>

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FreeMote Hub UDP</title>
<style>
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;background:#121212;color:#fff;margin:0;padding:10px;font-size:13px;}
h2{text-align:center;margin:0 0 10px;font-size:18px;letter-spacing:1px;}
h3{margin:0 0 8px 0;font-size:14px;}
.container{display:grid;grid-template-columns:290px minmax(0,1fr);gap:12px;max-width:1600px;margin:0 auto;align-items:start;padding:0 12px;}
.left-col{display:flex;flex-direction:column;gap:8px;}
.right-col{padding:10px;background:rgba(30,30,30,.9);border-radius:10px;box-shadow:0 4px 12px rgba(0,0,0,.4);min-width:0;}
.card{padding:10px;background:rgba(40,40,40,.82);border-radius:8px;box-shadow:0 2px 8px rgba(0,0,0,.3);}
.status-card{background:rgba(20,20,20,.9);border:1px solid #333;}
.btn{background:#19C854;color:white;border:none;padding:6px 10px;border-radius:6px;cursor:pointer;font-weight:bold;font-size:12px;transition:.2s;display:inline-block;text-align:center;text-decoration:none;}
.btn:hover{filter:brightness(1.1)}
.btn-blue{background:#46A7F5;width:100%;padding:6px;margin-top:4px;}
.btn-red{background:#FF3B30;width:100%;padding:6px;}
.btn-orange{background:#F28F18;width:100%;padding:6px;margin-top:4px;}
.btn-purple{background:#A462C9;width:100%;padding:6px;margin-top:4px;}
.btn-learn{width:100%;padding:8px;font-size:13px;background:#19C854;}
.btn-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:8px;}
.row{display:flex;justify-content:space-between;align-items:center;background:rgba(44,44,46,.8);padding:6px 8px;margin-bottom:4px;border-radius:6px;font-size:12px;gap:6px;}
.code-display{color:#F28F18;font-family:monospace;font-size:12px;margin-left:8px;}
.status-box{color:#46A7F5;font-family:monospace;background:#000;padding:6px;border-radius:6px;margin-bottom:6px;text-align:center;font-size:13px;min-height:32px;display:flex;align-items:center;justify-content:center;}
.status-line{display:flex;justify-content:space-between;gap:8px;padding:3px 0;border-bottom:1px solid #2f2f2f;font-size:12px;}
.status-line:last-child{border-bottom:none;}
.label{color:#9a9a9a;}
.value{color:#fff;font-family:monospace;word-break:break-all;text-align:right;}
.download-row{display:grid;grid-template-columns:1fr 1fr;gap:6px;margin-top:6px;}
input,input[type=number],select{padding:6px;margin:2px 0 6px;width:100%;background:#333;color:white;border:1px solid #555;border-radius:6px;box-sizing:border-box;font-size:12px;}
input[type=color]{width:100%;height:28px;border:none;border-radius:6px;cursor:pointer;margin-bottom:6px;background:none;padding:0;}
@media(max-width:900px){.container{grid-template-columns:1fr;padding:0;}.btn-grid{grid-template-columns:1fr;}}
</style>
</head>
<body>
<h2>🚀 FREEMOTE HUB UDP v1.0</h2>
<div class="container">
  <div class="left-col">
    <div class="card status-card">
      <h3 style="color:#46A7F5">📊 Hub Status</h3>
      <div class="status-line"><span class="label">SSID:</span><span class="value" id="wifi-ssid">-</span></div>
      <div class="status-line"><span class="label">IP:</span><span class="value" id="wifi-ip">-</span></div>
      <div class="status-line"><span class="label">Kanal:</span><span class="value" id="wifi-channel">-</span></div>
      <div class="status-line"><span class="label">UDP Client:</span><span class="value" id="udp-client">-</span></div>
      <div class="status-line"><span class="label">Letztes Paket:</span><span class="value" id="udp-last">-</span></div>
      <div class="status-line"><span class="label">Lernmodus:</span><span class="value" id="wifi-learning">-</span></div>
      <div class="status-line"><span class="label">BLE:</span><span class="value" id="ble-state">-</span></div>
    </div>
    <div class="card status-card">
      <h3 style="color:#19C854">💡 Link LED</h3>
      <div class="status-line"><span class="label">LED:</span><span class="value" id="led-enabled">-</span></div>
      <div class="status-line"><span class="label">Pulsieren:</span><span class="value" id="led-pulse">-</span></div>
      <div class="status-line"><span class="label">WiFi RSSI:</span><span class="value" id="led-rssi">-</span></div>
      <div class="status-line"><span class="label">Qualität:</span><span class="value" id="led-level">-</span></div>
      <div style="display:flex; gap:6px; margin-top:6px;">
        <button class="btn btn-orange" style="margin:0;flex:1" onclick="toggleLed()">LED an/aus</button>
        <button class="btn btn-purple" style="margin:0;flex:1" onclick="togglePulse()">Pulsieren</button>
      </div>
    </div>
    <div class="card">
      <h3 style="color:#A462C9">⚙️ Einstellungen</h3>
      <button class="btn btn-orange" style="margin:0;width:100%" onclick="startBlePairing()">BLE Pairing</button>
      <div style="display:flex; gap:6px; margin-top:6px;">
        <button class="btn btn-red" style="margin:0;flex:1" onclick="resetDevices()">Geräte löschen</button>
        <button class="btn btn-red" style="margin:0;flex:1" onclick="resetWiFi()">WLAN Reset</button>
      </div>
    </div>
    <div class="card">
      <h3 style="color:#46A7F5">📥 Backup</h3>
      <div class="download-row">
        <a class="btn btn-blue" href="/download/backup.json">Backup</a>
        <a class="btn btn-blue" href="/download/codes.json">Codes</a>
      </div>
    </div>
  </div>
  <div class="right-col">
    <div class="card" style="margin-bottom:10px">
      <h3 style="color:#19C854">🎯 IR Scanner</h3>
      <div style="display:flex; gap:10px; align-items:center;">
        <p class="status-box" id="status" style="margin:0;flex:1;">Bereit</p>
        <button class="btn btn-learn" style="flex:1" onclick="startLearn()">Lernen</button>
        <button class="btn btn-purple" style="flex:1" onclick="testLastCode()">Testen</button>
        <button class="btn btn-orange" style="flex:1" onclick="clearLastCode()">Löschen</button>
      </div>
    </div>
    <div class="card">
      <h3 style="color:#F28F18">📱 Gerät (ID: <span id="currentDevId">1</span>)</h3>
      <div style="display:flex;gap:10px;margin-bottom:10px">
        <input type="number" id="devId" value="1" min="1" style="width:50px" onchange="updateDevId()">
        <input type="text" id="devName" placeholder="Name z.B. TV" style="min-width:180px;max-width:220px;flex:1">
        <input type="color" id="devColor" value="#19C854" style="width:40px">
        <select id="devType" style="background:#333;color:#fff;border-radius:5px">
          <option value="IR">IR</option>
          <option value="HYBRID">Hybrid</option>
          <option value="BLE">BLE</option>
        </select>
        <button class="btn btn-blue" onclick="saveDevice()" style="width:90px;flex:unset">Speichern</button>
      </div>
      <div id="codesGrid" class="btn-grid" style="max-height:400px;overflow-y:auto;"></div>
    </div>
    <div class="card" style="margin-top:10px">
      <h3 style="color:#A462C9">⭐ Eigene Tasten</h3>
      <div style="display:flex;gap:10px">
        <input type="text" id="customName" placeholder="Name" style="min-width:180px;max-width:220px;flex:1" maxlength="15">
        <button class="btn btn-purple" onclick="saveCustom()" style="width:90px;flex:unset">Speichern</button>
      </div>
      <div id="customList" class="btn-grid" style="margin-top:8px"></div>
    </div>
  </div>
</div>
<script>
let currentDevId = 1;
let deviceList = [];
let learnPollTimer = null;

function normalizeDevId(v){let n=parseInt(v,10);return isFinite(n)&&n>0?n:1;}

function updateDevId(){
  currentDevId = normalizeDevId(document.getElementById('devId').value);
  document.getElementById('currentDevId').textContent = currentDevId;
  let found = deviceList.find(d => Number(d.id) === Number(currentDevId));
  if(found){
    document.getElementById('devName').value = found.name || "";
    document.getElementById('devColor').value = found.color || "#19C854";
    document.getElementById('devType').value = found.type || "IR";
  }else{
    document.getElementById('devName').value = "";
    document.getElementById('devColor').value = "#19C854";
    document.getElementById('devType').value = "IR";
  }
  loadCodes();
}

function loadDevices(){
  fetch('/devices.json').then(r=>r.json()).then(data=>{
    deviceList = Array.isArray(data) ? data : [];
    updateDevId();
  });
}

function saveDevice(){
  let name = document.getElementById('devName').value.trim();
  let id = normalizeDevId(document.getElementById('devId').value);
  let color = document.getElementById('devColor').value;
  let type = document.getElementById('devType').value;
  if(!name) return alert('Name fehlt!');
  fetch(`/device/save?name=${encodeURIComponent(name)}&id=${id}&color=${encodeURIComponent(color)}&type=${type}`)
    .then(r=>r.text()).then(msg=>{alert(msg); loadDevices();});
}

function startLearn(){
  document.getElementById('status').innerHTML='Drücken...';
  fetch('/learn/start').then(()=>checkLearn());
}

function checkLearn(){
  if(learnPollTimer) clearInterval(learnPollTimer);
  learnPollTimer = setInterval(()=>{
    fetch('/learn/status').then(r=>r.text()).then(t=>{
      if(t.includes('0x')){
        document.getElementById('status').innerHTML=t;
        clearInterval(learnPollTimer);
      }
    });
  },1500);
}

function testLastCode(){fetch('/learn/test').then(r=>r.text()).then(alert);}
function clearLastCode(){fetch('/learn/clear').then(()=>{document.getElementById('status').textContent='Bereit';});}
function saveBtn(cmd){fetch(`/learn/save?dev=${currentDevId}&cmd=${cmd}`).then(()=>loadCodes());}

function saveCustom(){
  let n=document.getElementById('customName').value.trim();
  if(!n)return;
  fetch(`/learn/saveCustom?dev=${currentDevId}&name=${encodeURIComponent(n)}`)
    .then(()=>{document.getElementById('customName').value='';loadCodes();});
}

function deleteCode(key){
  if(confirm('Löschen?')) fetch(`/learn/delete?key=${encodeURIComponent(key)}`).then(()=>loadCodes());
}

function resetDevices(){
  if(confirm('Alles löschen?')) fetch('/device/reset').then(()=>loadDevices());
}

function resetWiFi(){
  if(confirm('WLAN Reset?')) fetch('/wifi/reset').then(r=>r.text()).then(alert);
}

function startBlePairing(){
  fetch('/ble/pair').then(r=>r.text()).then(alert);
}

function toggleLed(){fetch('/led/toggle').then(()=>loadStatus());}
function togglePulse(){fetch('/led/pulse').then(()=>loadStatus());}

function loadCodes(){
  fetch(`/codes.json?dev=${currentDevId}`).then(r=>r.json()).then(data=>{
    let html='';
    const std=[
      {n:'Power',c:20},{n:'Home',c:26},{n:'Vol+',c:16},{n:'Vol-',c:17},
      {n:'Up',c:22},{n:'Down',c:23},{n:'Left',c:24},{n:'Right',c:25},{n:'OK',c:21}
    ];
    std.forEach(b=>{
      let k=`${currentDevId}_${b.c}`;
      let co=data[k]?data[k].code:'';
      html+=`<div class="row"><b>${b.n}</b><span class="code-display">CMD ${b.c} | ${co||'leer'}</span><div><button class="btn" style="width:32px;font-size:16px;padding:6px 0;" onclick="saveBtn(${b.c})">✔️</button>${co?`<button class="btn" style="background:red;width:32px;font-size:16px;padding:6px 0;" onclick="deleteCode('${k}')">X</button>`:''}</div></div>`;
    });
    document.getElementById('codesGrid').innerHTML=html;

    let ch='';
    for(let k in data){
      let p=k.split('_');
      if(p.length==2 && Number(p[1])>=100 && Number(p[0])===Number(currentDevId)) {
        let code = data[k].code || '';
        let name = data[k].name || '';
        ch += `<div class="row"><b>${name}</b><span class="code-display">CMD ${p[1]} | ${code||'leer'}</span><div><button class="btn" style="width:32px;font-size:16px;padding:6px 0;" onclick="saveBtn(${p[1]})">✔️</button><button class="btn" style="background:red;width:32px;font-size:16px;padding:6px 0;" onclick="deleteCode('${k}')">X</button></div></div>`;
      }
    }
    document.getElementById('customList').innerHTML=ch;
  });
}

function loadStatus(){
  fetch('/status.json').then(r=>r.json()).then(d=>{
    document.getElementById('wifi-ssid').textContent=d.ssid||'-';
    document.getElementById('wifi-ip').textContent=d.ip||'-';
    document.getElementById('wifi-channel').textContent=d.channel ?? '-';
    document.getElementById('udp-client').textContent=d.udpClientPort ? `${d.udpClientIp}:${d.udpClientPort}` : '-';
    document.getElementById('udp-last').textContent=(typeof d.udpLastSeenMs==='number' && d.udpLastSeenMs>=0) ? `${d.udpLastSeenMs} ms` : 'nie';
    document.getElementById('wifi-learning').textContent=d.learning?'AKTIV':'aus';
    document.getElementById('ble-state').textContent=d.bleConnected?'Verbunden':(d.blePairing?'Pairing-Fenster':'aus');
    document.getElementById('led-enabled').textContent=d.ledEnabled?'AN':'AUS';
    document.getElementById('led-pulse').textContent=d.ledPulse?'AN':'aus';
    document.getElementById('led-rssi').textContent=(typeof d.lastRssi==='number') ? `${d.lastRssi} dBm` : '-';
    document.getElementById('led-level').textContent=d.ledLevel||'-';
  });
}

loadDevices();
loadStatus();
setInterval(loadStatus,5000);
</script>
</body>
</html>
)rawliteral";