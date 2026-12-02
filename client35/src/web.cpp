#include "web.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <SD.h>
#include <ArduinoJson.h>

#include "sdcard.h"
#include "store.h"
#include "ui.h"

// ------------------------------------------------------------
// Die Seite selbst (HTML + JS). Alles andere sind kleine JSON-Schnittstellen.
// ------------------------------------------------------------
static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FreeMote 3.5</title>
<style>
body{font-family:system-ui,sans-serif;background:#101418;color:#e8ecef;margin:0;padding:16px;max-width:760px;margin:auto}
h1{font-size:22px;margin:4px 0 12px}h2{font-size:17px;margin:0 0 10px}
section{background:#1b2128;border-radius:12px;padding:14px;margin-bottom:14px}
button,select{background:#2a3038;color:#e8ecef;border:0;border-radius:8px;padding:8px 12px;font-size:14px;cursor:pointer}
button.p{background:#2e86de}button.d{background:#8e1b1b}
table{width:100%;border-collapse:collapse;font-size:14px}td{padding:6px 4px;border-bottom:1px solid #2a3038}
td.r{text-align:right;white-space:nowrap}.m{color:#9aa5b1;font-size:13px}
#drop{border:2px dashed #3a4450;border-radius:10px;padding:18px;text-align:center;margin:10px 0}
#drop.on{border-color:#2e86de;background:#16202a}
progress{width:100%}.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.dot{display:inline-block;width:12px;height:12px;border-radius:6px;margin-right:6px;vertical-align:-1px}
</style></head><body>
<h1>FreeMote 3.5"</h1>

<section><h2>Spiele auf der SD-Karte</h2>
<div class="row"><select id="dir" onchange="list()">
<option>/games</option><option>/games/nes</option></select>
<button onclick="list()">Neu laden</button><span id="sdinfo" class="m"></span></div>
<div id="drop">Dateien hierher ziehen oder <input type="file" id="file" multiple onchange="up(this.files)"></div>
<progress id="prog" value="0" max="100" hidden></progress>
<table id="files"></table></section>

<section><h2>Geraete und IR-Codes</h2>
<table id="devs"></table>
<p class="row"><a href="/backup/devices.json" download><button>devices.json sichern</button></a>
<a href="/backup/codes.json" download><button>codes.json sichern</button></a></p>
<p class="m">Importieren: devices.json oder codes.json vom Hub, oder eine Geraete-Vorlage (z. B. tcl_google_tv.json).</p>
<div class="row"><input type="file" id="imp" accept=".json"><button class="p" onclick="imp()">Importieren</button></div>
<p id="impmsg" class="m"></p></section>

<section><h2>Info</h2><div id="info" class="m"></div></section>

<script>
const $=id=>document.getElementById(id);
const kb=n=>n>1048576?(n/1048576).toFixed(1)+' MB':Math.ceil(n/1024)+' KB';
async function list(){
 const d=$('dir').value;const r=await fetch('/api/list?dir='+encodeURIComponent(d));
 const j=await r.json();$('sdinfo').textContent=j.ok?'':j.msg;
 $('files').innerHTML=(j.files||[]).map(f=>`<tr><td>${f.dir?'&#128193; ':''}${f.name}</td>
 <td class="r m">${f.dir?'':kb(f.size)}</td><td class="r">${f.dir?'':
 `<button class="d" onclick="del('${d}/${f.name}')">Loeschen</button>`}</td></tr>`).join('')
 ||'<tr><td class="m">Leer</td></tr>';}
async function del(p){if(!confirm(p+' loeschen?'))return;
 await fetch('/api/delete?path='+encodeURIComponent(p),{method:'POST'});list();}
function up(files){const q=[...files];const next=()=>{if(!q.length){$('prog').hidden=true;list();return}
 const f=q.shift();const fd=new FormData();fd.append('f',f,f.name);const x=new XMLHttpRequest();
 x.open('POST','/api/upload?dir='+encodeURIComponent($('dir').value));$('prog').hidden=false;
 x.upload.onprogress=e=>$('prog').value=e.loaded/e.total*100;
 x.onload=()=>{if(x.status!=200)alert(f.name+': '+x.responseText);next()};x.send(fd)};next();}
const dr=$('drop');
dr.ondragover=e=>{e.preventDefault();dr.classList.add('on')};
dr.ondragleave=()=>dr.classList.remove('on');
dr.ondrop=e=>{e.preventDefault();dr.classList.remove('on');up(e.dataTransfer.files)};
async function devs(){const j=await (await fetch('/api/devices')).json();
 $('devs').innerHTML=j.map(d=>`<tr><td><span class="dot" style="background:${d.color}"></span>${d.name}</td>
 <td class="m">${d.type}</td><td class="r m">${d.codes} Codes</td>
 <td class="r"><button class="d" onclick="ddel(${d.id},'${d.name}')">Loeschen</button></td></tr>`).join('');}
async function ddel(id,n){if(!confirm('Geraet '+n+' mit allen Codes loeschen?'))return;
 await fetch('/api/device_delete?id='+id,{method:'POST'});devs();}
async function imp(){const f=$('imp').files[0];if(!f)return;const fd=new FormData();fd.append('f',f,f.name);
 const r=await fetch('/api/import',{method:'POST',body:fd});$('impmsg').textContent=await r.text();devs();}
async function info(){const j=await (await fetch('/api/info')).json();
 $('info').innerHTML=`Freier RAM: ${kb(j.heap)} &middot; PSRAM frei: ${kb(j.psram)}<br>
 SD-Karte: ${j.sd?kb(j.sdUsed)+' von '+kb(j.sdTotal)+' belegt':'keine'}<br>Backup der Codes: /freemote/backup auf der SD-Karte`;}
list();devs();info();
</script></body></html>)HTML";

// ------------------------------------------------------------
static WebServer server(80);
static bool      active = false;
static File      upFile;
static String    upError;
static String    importBuf;

// Nur Pfade unterhalb von / ohne ".." zulassen
static bool safe_path(const String& p) {
  return p.startsWith("/") && p.indexOf("..") < 0;
}

static void send_json(JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

static void handle_list() {
  JsonDocument doc;
  String dir = server.hasArg("dir") ? server.arg("dir") : "/games";
  if (!safe_path(dir) || !sd_mount()) {
    doc["ok"] = false;
    doc["msg"] = "Keine SD-Karte";
    send_json(doc);
    return;
  }
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) {
    SD.mkdir(dir);   // Ordner fehlt: anlegen, dann ist er beim naechsten Mal da
    doc["ok"] = true;
    doc["files"].to<JsonArray>();
    send_json(doc);
    return;
  }
  doc["ok"] = true;
  JsonArray arr = doc["files"].to<JsonArray>();
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = String(f.name());
    o["size"] = f.size();
    o["dir"]  = f.isDirectory();
  }
  d.close();
  send_json(doc);
}

static void handle_delete() {
  String p = server.arg("path");
  if (!safe_path(p) || !sd_mount()) { server.send(400, "text/plain", "Ungueltig"); return; }
  bool ok = SD.remove(p);
  server.send(ok ? 200 : 500, "text/plain", ok ? "Geloescht" : "Fehler beim Loeschen");
}

// Upload in Stuecken direkt auf die SD-Karte schreiben
static void handle_upload_chunk() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upError = "";
    String dir = server.hasArg("dir") ? server.arg("dir") : "/games";
    String name = up.filename;
    name.replace("/", "_");
    if (!safe_path(dir) || name.length() == 0) { upError = "Ungueltiger Pfad"; return; }
    if (!sd_mount()) { upError = "Keine SD-Karte"; return; }
    SD.mkdir(dir);
    String path = dir + "/" + name;
    SD.remove(path);
    upFile = SD.open(path, FILE_WRITE);
    if (!upFile) upError = "Datei kann nicht angelegt werden";
    Serial.printf("[Web] Upload %s\n", path.c_str());
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upFile && upFile.write(up.buf, up.currentSize) != up.currentSize) upError = "SD-Karte voll?";
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    if (up.status == UPLOAD_FILE_ABORTED) upError = "Abgebrochen";
    Serial.printf("[Web] Upload fertig: %u Bytes %s\n", (unsigned)up.totalSize, upError.c_str());
  }
}

static void handle_upload_done() {
  if (upError.length()) server.send(500, "text/plain", upError);
  else server.send(200, "text/plain", "OK");
}

static void handle_devices() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < store_device_count(); i++) {
    Device d = store_device(i);
    JsonObject o = arr.add<JsonObject>();
    o["id"] = d.id;
    o["name"] = d.name;
    o["color"] = d.color;
    o["type"] = d.type;
    o["codes"] = store_code_count(d.id);
  }
  send_json(doc);
}

static void handle_device_delete() {
  int id = server.arg("id").toInt();
  if (id <= 0 || store_device_index(id) < 0) { server.send(404, "text/plain", "Nicht gefunden"); return; }
  store_device_remove(id);
  ui_refresh_devices();
  server.send(200, "text/plain", "Geloescht");
}

static void handle_backup_file(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) { server.send(404, "text/plain", "Noch keine Datei"); return; }
  server.sendHeader("Content-Disposition", String("attachment; filename=") + (path + 1));
  server.streamFile(f, "application/json");
  f.close();
}

// Import: Datei erst in den Speicher sammeln, dann als JSON auswerten
static void handle_import_chunk() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    importBuf = "";
    importBuf.reserve(16 * 1024);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (importBuf.length() + up.currentSize < 512 * 1024)
      importBuf.concat((const char*)up.buf, up.currentSize);
  }
}

static void handle_import_done() {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, importBuf);
  importBuf = "";
  if (err) { server.send(400, "text/plain", String("Kein gueltiges JSON: ") + err.c_str()); return; }
  String msg;
  bool ok = store_import(doc, msg);
  ui_refresh_devices();
  server.send(ok ? 200 : 400, "text/plain", msg);
}

static void handle_info() {
  JsonDocument doc;
  doc["heap"]  = ESP.getFreeHeap();
  doc["psram"] = ESP.getFreePsram();
  bool sd = sd_mount();
  doc["sd"] = sd;
  if (sd) {
    doc["sdTotal"] = SD.totalBytes();
    doc["sdUsed"]  = SD.usedBytes();
  }
  send_json(doc);
}

// ------------------------------------------------------------
bool web_start() {
  if (active) return true;
  if (WiFi.status() != WL_CONNECTED) return false;

  static bool routes = false;
  if (!routes) {
    routes = true;
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
    server.on("/api/list", HTTP_GET, handle_list);
    server.on("/api/delete", HTTP_POST, handle_delete);
    server.on("/api/upload", HTTP_POST, handle_upload_done, handle_upload_chunk);
    server.on("/api/devices", HTTP_GET, handle_devices);
    server.on("/api/device_delete", HTTP_POST, handle_device_delete);
    server.on("/api/import", HTTP_POST, handle_import_done, handle_import_chunk);
    server.on("/api/info", HTTP_GET, handle_info);
    server.on("/backup/devices.json", HTTP_GET, [] { handle_backup_file(STORE_DEVICES_FILE); });
    server.on("/backup/codes.json", HTTP_GET, [] { handle_backup_file(STORE_CODES_FILE); });
    server.onNotFound([] { server.send(404, "text/plain", "Nicht gefunden"); });
  }
  server.begin();
  if (MDNS.begin("freemote")) MDNS.addService("http", "tcp", 80);
  active = true;
  Serial.printf("[Web] an: %s  (http://freemote.local/)\n", web_url().c_str());
  return true;
}

void web_stop() {
  if (!active) return;
  server.stop();
  MDNS.end();
  active = false;
  Serial.println("[Web] aus");
}

void web_loop() {
  if (!active) return;
  if (WiFi.status() != WL_CONNECTED) { web_stop(); return; }
  server.handleClient();
}

bool web_active() { return active; }

String web_url() {
  return "http://" + WiFi.localIP().toString() + "/";
}
