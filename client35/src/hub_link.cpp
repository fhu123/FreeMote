#include "hub_link.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <Preferences.h>

#include "protocol.h"

// secrets.h ist optional: Wenn vorhanden, dienen die Daten nur als Vorbelegung.
// Normalerweise richtest du das WLAN direkt am Bildschirm ein.
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef FREEMOTE_WIFI_SSID
#define FREEMOTE_WIFI_SSID ""
#define FREEMOTE_WIFI_PASS ""
#endif

static WiFiUDP     udp;
static Preferences prefs;

static bool      udpStarted   = false;
static IPAddress hubIp(0, 0, 0, 0);
static uint16_t  hubPort      = HUB_UDP_PORT;
static uint32_t  lastHubMs    = 0;   // letzte Antwort vom Hub
static uint32_t  lastSearchMs = 0;
static uint32_t  lastTimeReqMs = 0;
static bool      everHeard    = false;
static bool      hubNeeded    = false;  // nur suchen, wenn ein Geraet den Hub braucht
static char      timeStr[6]   = "--:--";

static constexpr uint32_t HUB_TIMEOUT_MS   = 70000;
static constexpr uint32_t SEARCH_EVERY_MS  = 5000;
static constexpr uint32_t TIME_EVERY_MS    = 30000;

// ------------------------------------------------------------
static bool hubKnown() { return hubIp != IPAddress(0, 0, 0, 0); }

static void saveHub() {
  prefs.begin("freemote35", false);
  prefs.putUInt("hubIp", (uint32_t)hubIp);
  prefs.putUShort("hubPort", hubPort);
  prefs.end();
}

static void loadHub() {
  prefs.begin("freemote35", true);
  hubIp   = IPAddress(prefs.getUInt("hubIp", 0));
  hubPort = prefs.getUShort("hubPort", HUB_UDP_PORT);
  prefs.end();
  if (hubKnown()) Serial.printf("[Hub] Gespeicherte Adresse: %s:%u\n",
                                hubIp.toString().c_str(), hubPort);
}

static bool sendRaw(IPAddress ip, uint16_t port, const void* data, size_t len) {
  if (!udpStarted) return false;
  if (!udp.beginPacket(ip, port)) return false;
  udp.write(reinterpret_cast<const uint8_t*>(data), len);
  return udp.endPacket();
}

// Hub suchen: Discovery-Paket als Broadcast ins ganze WLAN.
// Der Hub antwortet mit seiner IP (discovery_reply_t).
static void searchHub() {
  discovery_cmd_t d{};
  d.command = UDP_CMD_DISCOVER;
  sendRaw(IPAddress(255, 255, 255, 255), HUB_UDP_PORT, &d, sizeof(d));
  if (hubKnown()) sendRaw(hubIp, hubPort, &d, sizeof(d));
  Serial.println("[Hub] Suche (Discovery-Broadcast) ...");
}

static void requestTime() {
  remote_cmd_t t{};
  t.deviceId = 0;
  t.command  = UDP_CMD_TIME_REQUEST;
  sendRaw(hubIp, hubPort, &t, sizeof(t));
}

static void receive() {
  int size = udp.parsePacket();
  while (size > 0) {
    uint8_t buf[64] = {0};
    int len = udp.read(buf, sizeof(buf));

    if (len == (int)sizeof(discovery_reply_t) && buf[0] == UDP_CMD_DISCOVER_REPLY) {
      discovery_reply_t r;
      memcpy(&r, buf, sizeof(r));
      IPAddress ip(r.ip[0], r.ip[1], r.ip[2], r.ip[3]);
      bool changed = (ip != hubIp) || (r.port != hubPort);
      hubIp   = ip;
      hubPort = r.port;
      if (changed) saveHub();
      lastHubMs = millis();
      everHeard = true;
      Serial.printf("[Hub] Gefunden: %s:%u (%s)\n",
                    hubIp.toString().c_str(), hubPort, r.hostname);
      requestTime();
    } else if (len == (int)sizeof(time_reply_t)) {
      time_reply_t r;
      memcpy(&r, buf, sizeof(r));
      if (r.command == UDP_CMD_TIME_REPLY) {
        memcpy(timeStr, r.timeStr, 5);
        timeStr[5] = '\0';
        lastHubMs = millis();
        everHeard = true;
      }
    }
    size = udp.parsePacket();
  }
}

// ------------------------------------------------------------
// ------------------------------------------------------------
// WLAN-Zugangsdaten: im Flash (Preferences "fm35wifi") gespeichert
// ------------------------------------------------------------
static String wifiSsid;
static String wifiPass;

static void loadWifi() {
  prefs.begin("fm35wifi", true);
  wifiSsid = prefs.getString("ssid", "");
  wifiPass = prefs.getString("pass", "");
  prefs.end();
  if (wifiSsid.isEmpty() && strlen(FREEMOTE_WIFI_SSID) > 0) {
    wifiSsid = FREEMOTE_WIFI_SSID;   // Vorbelegung aus secrets.h
    wifiPass = FREEMOTE_WIFI_PASS;
  }
}

bool hub_begin() {
  loadHub();
  loadWifi();
  WiFi.persistent(false);          // wir speichern selbst
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("freemote35");
  WiFi.setSleep(false);            // schnellere Reaktion auf Tasten
  WiFi.setAutoReconnect(true);
  if (wifiSsid.isEmpty()) {
    Serial.println("[WLAN] Noch kein WLAN eingerichtet.");
    return false;
  }
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  Serial.printf("[WLAN] Verbinde mit \"%s\" ...\n", wifiSsid.c_str());
  return true;
}

void hub_wifi_try(const char* ssid, const char* pass) {
  WiFi.disconnect();
  WiFi.begin(ssid, pass);
  Serial.printf("[WLAN] Teste \"%s\" ...\n", ssid);
}

void hub_wifi_save(const char* ssid, const char* pass) {
  wifiSsid = ssid;
  wifiPass = pass;
  prefs.begin("fm35wifi", false);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  prefs.end();
  Serial.printf("[WLAN] \"%s\" gespeichert.\n", ssid);
}

void hub_wifi_restore() {
  WiFi.disconnect();
  if (!wifiSsid.isEmpty()) WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
}

String hub_wifi_ssid() { return wifiSsid; }

void hub_loop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (udpStarted) {
      udp.stop();
      udpStarted = false;
      Serial.println("[WLAN] Verbindung verloren.");
    }
    return;
  }

  if (!udpStarted) {
    udpStarted = udp.begin(CLIENT_UDP_PORT);
    Serial.printf("[WLAN] Verbunden, IP %s. UDP-Port %u %s\n",
                  WiFi.localIP().toString().c_str(), CLIENT_UDP_PORT,
                  udpStarted ? "offen" : "FEHLER");
    lastSearchMs = 0;
    if (udpStarted && hubNeeded) searchHub();
    // Uhrzeit aus dem Internet (Deutschland, mit Sommerzeit)
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
  }

  receive();
  if (!hubNeeded) return;   // kein Geraet laeuft ueber den Hub

  uint32_t now = millis();
  if (!hub_found() && now - lastSearchMs > SEARCH_EVERY_MS) {
    lastSearchMs = now;
    searchHub();
  }
  if (hubKnown() && now - lastTimeReqMs > TIME_EVERY_MS) {
    lastTimeReqMs = now;
    requestTime();   // gleichzeitig "Lebenszeichen" fuer den Hub
  }
}

bool hub_send(uint8_t deviceId, uint16_t command) {
  if (!hubKnown()) {
    Serial.println("[Hub] Noch keine Hub-Adresse – Befehl nicht gesendet.");
    return false;
  }
  remote_cmd_t c{};
  c.deviceId = deviceId;
  c.command  = command;
  c.protocol = 0;
  bool ok = sendRaw(hubIp, hubPort, &c, sizeof(c));
  Serial.printf("[Hub] Sende Geraet %u Befehl %u -> %s\n", deviceId, command,
                ok ? "OK" : "FEHLER");
  return ok;
}

bool hub_wifi_ok() { return WiFi.status() == WL_CONNECTED; }

bool hub_found() {
  return everHeard && (millis() - lastHubMs < HUB_TIMEOUT_MS);
}

const char* hub_time() {
  // Zuerst Internet-Zeit (NTP), sonst die Zeit vom Hub
  static char ntpStr[6];
  struct tm t;
  if (getLocalTime(&t, 0) && t.tm_year > 120) {
    strftime(ntpStr, sizeof(ntpStr), "%H:%M", &t);
    return ntpStr;
  }
  return timeStr;
}

void hub_set_needed(bool needed) { hubNeeded = needed; }
bool hub_needed() { return hubNeeded; }

String hub_ip_text() {
  return hubKnown() ? hubIp.toString() : String("?");
}
