#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "FT6336U.h"
#include "ui/ui_main.h"

// --------------------------------------------------------
// Kompatibilität zu bestehender UI behalten
// --------------------------------------------------------
uint8_t hubAddress[6] = {0};
int espnow_channel = 0;
bool hubFound = false;
bool isScanningHub = false;

uint8_t current_device_id = 1;
uint8_t current_device_protocol = 0;

WiFiUDP udp;
Preferences preferences;

// --------------------------------------------------------
// WLAN / UDP / mDNS Konfiguration
// --------------------------------------------------------
// WLAN-Zugangsdaten stehen in include/secrets.h (nicht in Git).
// Vorlage: include/secrets.example.h kopieren und als secrets.h speichern.
#include "secrets.h"
static const char* WIFI_SSID = FREEMOTE_WIFI_SSID;
static const char* WIFI_PASS = FREEMOTE_WIFI_PASS;

static const char* HUB_MDNS_HOSTNAME = "freemote-hub";

static const uint16_t HUB_UDP_PORT_DEFAULT = 4210;
static const uint16_t CLIENT_UDP_PORT      = 4211;

IPAddress hubIp(0, 0, 0, 0);
uint16_t  hubPort            = HUB_UDP_PORT_DEFAULT;
bool      hubIpLoadedFromPrefs = false;
bool      udpStarted         = false;
bool      mdnsStarted        = false;

unsigned long lastHubPacketMs  = 0;
unsigned long lastWifiRetryMs  = 0;

// --------------------------------------------------------
// UDP Protokoll
// --------------------------------------------------------
static constexpr uint16_t UDP_PORT             = 4210;
static constexpr uint8_t  UDP_CMD_DISCOVER     = 254;
static constexpr uint8_t  UDP_CMD_DISCOVER_REPLY = 255;
static constexpr uint16_t UDP_CMD_TIME_REQUEST = 0;
static constexpr uint16_t UDP_CMD_TIME_REPLY   = 99;
static constexpr uint8_t  UDP_SYNC_DEVICE_ID   = 253;
static constexpr uint16_t UDP_CMD_SYNC_REQUEST = 251;
static constexpr uint8_t  UDP_CMD_SYNC_CHUNK   = 252;

typedef struct __attribute__((packed)) {
    uint8_t  deviceId;
    uint16_t command;
    uint8_t  protocol;
} remote_cmd_t;

typedef struct __attribute__((packed)) {
    uint16_t command;
    char     timeStr[6];
} time_reply_t;

typedef struct __attribute__((packed)) {
    uint8_t command;
    uint8_t reserved;
} discovery_cmd_t;

typedef struct __attribute__((packed)) {
    uint8_t  command;
    uint8_t  channel;
    uint8_t  ip[4];
    uint16_t port;
    char     hostname[16];
} discovery_reply_t;

typedef struct __attribute__((packed)) {
    uint8_t command;
    uint8_t chunk_idx;
    uint8_t total_chunks;
    char    payload[230];
} sync_chunk_t;

String sync_json_buffer   = "";
bool   sync_completed_flag = false;

// --------------------------------------------------------
// Display / Touch / IO
// --------------------------------------------------------
TFT_eSPI tft = TFT_eSPI();
FT6336U  ft6336u(16, 15, 18, 17);

#define PCF_ADDRESS 0x20
uint16_t      pcfLastState     = 0xFFFF;
unsigned long pcfLastPress[16] = {0};

static lv_disp_draw_buf_t draw_buf;
static lv_color_t         buf[240 * 20];

// =========================================================
// BACKLIGHT DIMMER
// =========================================================
#define BL_PIN          45
#define BL_LEDC_CH       0
#define BL_LEDC_FREQ  5000
#define BL_LEDC_RES      8      // 8-bit → 0..255
#define BL_FULL        255
#define BL_DIM_TIMEOUT (2UL * 60UL * 1000UL)   // 2 Minuten
#define BL_DIM_STEP_MS  50                      // alle 50 ms einen Schritt
#define BL_DIM_STEP      3                      // 3 Stufen pro Schritt → ~4 s Fade

static uint8_t       blLevel        = BL_FULL;
static bool          blAwake        = true;
static unsigned long blLastTouchMs  = 0;
static unsigned long blLastStepMs   = 0;

void bl_set(uint8_t brightness) {
    blLevel = brightness;
    ledcWrite(BL_PIN, brightness);   // v3.x: Pin statt Channel
}

// Gibt true zurueck wenn der Screen SCHLAFEND war (Touch ignorieren!)
bool bl_touch_activity() {
    blLastTouchMs = millis();
    if (!blAwake) {
        blAwake = true;
        bl_set(BL_FULL);
        Serial.println("[BL] Aufgewacht - Touch ignoriert");
        return true;
    }
    return false;
}

void bl_loop_tick() {
    if (!blAwake) return;
    if (millis() - blLastTouchMs < BL_DIM_TIMEOUT) return;
    if (millis() - blLastStepMs  < BL_DIM_STEP_MS) return;

    blLastStepMs = millis();
    int next = (int)blLevel - BL_DIM_STEP;
    if (next <= 0) {
        next    = 0;
        blAwake = false;
        Serial.println("[BL] Screen off (2 min Inaktivitaet)");
    }
    bl_set((uint8_t)next);
}

// ↓↓↓ NEU EINFÜGEN ↓↓↓
void ui_reset_backlight_timer() {
    blLastTouchMs = millis();
    if (!blAwake) {
        blAwake = true;
        bl_set(BL_FULL);
        Serial.println("[BL] UI-Touch: Aufgewacht");
    }
    if (blLevel < BL_FULL) {
        bl_set(BL_FULL);
        Serial.println("[BL] UI-Touch: Helligkeit wiederhergestellt");
    }
}

// --------------------------------------------------------
// Hilfsfunktionen
// --------------------------------------------------------
uint32_t ipToUint32(const IPAddress& ip) {
    return ((uint32_t)ip[0] << 24) |
           ((uint32_t)ip[1] << 16) |
           ((uint32_t)ip[2] << 8)  |
           (uint32_t)ip[3];
}

IPAddress uint32ToIp(uint32_t raw) {
    return IPAddress(
        (raw >> 24) & 0xFF,
        (raw >> 16) & 0xFF,
        (raw >> 8)  & 0xFF,
        raw & 0xFF
    );
}

void setHubStatus(bool ok) {
    hubFound = ok;
    ui_update_hub_status(ok);
    if (ok) lastHubPacketMs = millis();
}

void saveHubConfig() {
    preferences.begin("freemote", false);
    preferences.putUInt("hubIp",   ipToUint32(hubIp));
    preferences.putUInt("hubPort", hubPort);
    preferences.end();
    Serial.printf("[Prefs] Hub gespeichert: %s:%u\n",
                  hubIp.toString().c_str(), hubPort);
}

void loadHubConfig() {
    preferences.begin("freemote", true);
    uint32_t rawIp = preferences.getUInt("hubIp", 0);
    hubPort        = preferences.getUInt("hubPort", HUB_UDP_PORT_DEFAULT);

    if (rawIp != 0) {
        hubIp = uint32ToIp(rawIp);
        hubIpLoadedFromPrefs = true;
        Serial.printf("[Prefs] Hub-IP geladen: %s:%u\n",
                      hubIp.toString().c_str(), hubPort);
    } else {
        hubIpLoadedFromPrefs = false;
        hubIp   = IPAddress(0, 0, 0, 0);
        hubPort = HUB_UDP_PORT_DEFAULT;
        Serial.println("[Prefs] Keine Hub-IP gespeichert.");
    }
    preferences.end();
}

bool startMdnsIfNeeded() {
    if (mdnsStarted) return true;
    if (!MDNS.begin("freemoteclient")) {
        Serial.println("[mDNS] Client-mDNS Start fehlgeschlagen.");
        mdnsStarted = false;
        return false;
    }
    mdnsStarted = true;
    Serial.println("[mDNS] Client-mDNS gestartet.");
    return true;
}

bool startUdpIfNeeded() {
    if (udpStarted) return true;
    udp.stop();
    if (udp.begin(CLIENT_UDP_PORT)) {
        udpStarted = true;
        Serial.printf("[UDP] Gestartet auf Port %u\n", CLIENT_UDP_PORT);
        return true;
    }
    udpStarted = false;
    Serial.println("[UDP] Start fehlgeschlagen!");
    return false;
}

bool ensureWiFiConnected() {
    if (WiFi.status() == WL_CONNECTED) {
        startUdpIfNeeded();
        startMdnsIfNeeded();
        return true;
    }

    Serial.println("[WiFi] Verbinde...");
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
        delay(250);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] Verbunden. IP: %s\n", WiFi.localIP().toString().c_str());
        startUdpIfNeeded();
        startMdnsIfNeeded();
        return true;
    }

    Serial.println("[WiFi] Verbindung fehlgeschlagen.");
    udpStarted  = false;
    mdnsStarted = false;
    setHubStatus(false);
    return false;
}

bool resolveHubByMdns(bool saveIfFound = true) {
    if (!ensureWiFiConnected()) return false;
    if (!startMdnsIfNeeded())   return false;

    static IPAddress lastResolvedIp(0, 0, 0, 0);

    IPAddress resolved = MDNS.queryHost(HUB_MDNS_HOSTNAME);

    if (resolved == IPAddress(0, 0, 0, 0)) {
        if (lastResolvedIp != IPAddress(0, 0, 0, 0)) {
            Serial.println("[mDNS] Hub nicht mehr erreichbar.");
            lastResolvedIp = IPAddress(0, 0, 0, 0);
        }
        return false;
    }

    if (resolved != lastResolvedIp) {
        Serial.printf("[mDNS] Hub gefunden: %s -> %s:%u\n",
                      HUB_MDNS_HOSTNAME,
                      resolved.toString().c_str(),
                      HUB_UDP_PORT_DEFAULT);
        lastResolvedIp = resolved;
    }

    hubIp = resolved;
    hubPort = HUB_UDP_PORT_DEFAULT;
    hubIpLoadedFromPrefs = true;

    if (saveIfFound) saveHubConfig();
    return true;
}

bool ensureHubResolved() {
    if (hubIp != IPAddress(0, 0, 0, 0)) return true;
    return resolveHubByMdns(true);
}

bool sendUdpPacket(const uint8_t* data, size_t len) {
    if (!ensureWiFiConnected()) return false;
    if (!ensureHubResolved())   return false;

    if (!udp.beginPacket(hubIp, hubPort)) {
        Serial.println("[UDP] beginPacket fehlgeschlagen.");
        setHubStatus(false);
        return false;
    }

    size_t written = udp.write(data, len);
    bool   ok      = udp.endPacket();

    if (written != len || !ok) {
        Serial.println("[UDP] Senden fehlgeschlagen.");
        setHubStatus(false);
        return false;
    }
    return true;
}

template <typename T>
bool sendUdpStruct(const T& packet) {
    return sendUdpPacket(reinterpret_cast<const uint8_t*>(&packet), sizeof(T));
}

bool sendRemoteCommand(uint8_t deviceId, uint16_t command, uint8_t protocol) {
    remote_cmd_t cmd = {};
    cmd.deviceId = deviceId;
    cmd.command  = command;
    cmd.protocol = protocol;
    return sendUdpStruct(cmd);
}

void initEspNowPeer() {}

void initEspNowStack() {
    ensureWiFiConnected();
}

bool requestHubDiscoveryReply() {
    discovery_cmd_t discover = {};
    discover.command  = UDP_CMD_DISCOVER;
    discover.reserved = 0;

    if (!sendUdpStruct(discover)) {
        Serial.println("[UDP] Discover senden fehlgeschlagen.");
        return false;
    }

    unsigned long start = millis();
    while (millis() - start < 1500) {
        int packetSize = udp.parsePacket();
        if (packetSize == (int)sizeof(discovery_reply_t)) {
            discovery_reply_t reply;
            int len = udp.read(reinterpret_cast<uint8_t*>(&reply), sizeof(reply));

            if (len == (int)sizeof(reply) && reply.command == UDP_CMD_DISCOVER_REPLY) {
                hubIp   = IPAddress(reply.ip[0], reply.ip[1], reply.ip[2], reply.ip[3]);
                hubPort = reply.port;
                hubIpLoadedFromPrefs = true;
                saveHubConfig();

                Serial.printf("[UDP] Discovery-Reply: Hub=%s:%u Hostname=%s Kanal=%u\n",
                              hubIp.toString().c_str(), hubPort,
                              reply.hostname, reply.channel);

                setHubStatus(true);
                return true;
            }
        }
        lv_timer_handler();
        delay(10);
    }

    Serial.println("[UDP] Keine Discovery-Reply vom Hub.");
    return false;
}

void startAutoDiscovery() {
    if (isScanningHub) return;

    isScanningHub = true;
    setHubStatus(false);
    Serial.println("[Discovery] Starte Hub-Suche...");

    if (!ensureWiFiConnected()) {
        isScanningHub = false;
        return;
    }

    if (!resolveHubByMdns(true)) {
        Serial.println("[Discovery] Hub per mDNS nicht gefunden.");
        isScanningHub = false;
        return;
    }

    if (!requestHubDiscoveryReply()) {
        Serial.println("[Discovery] Keine UDP-Antwort vom Hub.");
        setHubStatus(false);
    }

    isScanningHub = false;
}

// --------------------------------------------------------
// UDP Empfang
// --------------------------------------------------------
void handleUdpPacket(const uint8_t* data, int len, IPAddress remoteIp, uint16_t remotePort) {
    if (remoteIp != hubIp || remotePort != hubPort) {
        Serial.printf("[UDP] Hub-Endpunkt aktualisiert: %s:%u\n",
                      remoteIp.toString().c_str(), remotePort);
        hubIp   = remoteIp;
        hubPort = remotePort;
        hubIpLoadedFromPrefs = true;
        saveHubConfig();
    }

    setHubStatus(true);

    if (len == (int)sizeof(discovery_reply_t)) {
        discovery_reply_t reply;
        memcpy(&reply, data, sizeof(reply));
        if (reply.command == UDP_CMD_DISCOVER_REPLY) {
            hubIp   = IPAddress(reply.ip[0], reply.ip[1], reply.ip[2], reply.ip[3]);
            hubPort = reply.port;
            hubIpLoadedFromPrefs = true;
            saveHubConfig();
            Serial.printf("[UDP] Discovery-Reply: %s:%u Hostname=%s Kanal=%u\n",
                          hubIp.toString().c_str(), hubPort,
                          reply.hostname, reply.channel);
            return;
        }
    }

    if (len == (int)sizeof(time_reply_t)) {
        time_reply_t reply;
        memcpy(&reply, data, sizeof(reply));
        if (reply.command == UDP_CMD_TIME_REPLY) {
            ui_update_time(reply.timeStr);
            static unsigned long lastTimeLogMs = 0;
            if (millis() - lastTimeLogMs > 300000UL) {
                Serial.printf("[UDP] Zeit vom Hub: %s\n", reply.timeStr);
                lastTimeLogMs = millis();
            }
            return;
        }
    }

    if (len == (int)sizeof(sync_chunk_t)) {
        sync_chunk_t chunk;
        memcpy(&chunk, data, sizeof(chunk));
        if (chunk.command == UDP_CMD_SYNC_CHUNK) {
            if (chunk.chunk_idx == 0) {
                sync_json_buffer = "";
                Serial.printf("[Sync] Startet: %u Chunks\n", chunk.total_chunks);
            }
            sync_json_buffer += chunk.payload;
            Serial.printf("[Sync] Chunk %u/%u empfangen\n",
                          chunk.chunk_idx + 1, chunk.total_chunks);
            if (chunk.chunk_idx == chunk.total_chunks - 1) {
                sync_completed_flag = true;
                Serial.println("[Sync] Alle Chunks empfangen.");
            }
            return;
        }
    }

    if (len == (int)sizeof(remote_cmd_t)) {
        remote_cmd_t msg;
        memcpy(&msg, data, sizeof(msg));
        Serial.printf("[UDP] remote_cmd: deviceId=%u command=%u protocol=%u\n",
                      msg.deviceId, msg.command, msg.protocol);
        return;
    }

    Serial.printf("[UDP] Unbekanntes Paket, Laenge=%d\n", len);
}

void pollUdp() {
    if (!udpStarted || WiFi.status() != WL_CONNECTED) return;

    int packetSize = udp.parsePacket();
    while (packetSize > 0) {
        uint8_t packetBuffer[sizeof(sync_chunk_t)] = {0};
        int readLen = packetSize;
        if (readLen > (int)sizeof(packetBuffer)) readLen = sizeof(packetBuffer);

        int len = udp.read(packetBuffer, readLen);
        if (len > 0) {
            handleUdpPacket(packetBuffer, len, udp.remoteIP(), udp.remotePort());
        }
        packetSize = udp.parsePacket();
    }
}

// --------------------------------------------------------
// Timer
// --------------------------------------------------------
void espnow_ping_timer_cb(lv_timer_t * timer) {
    (void)timer;

    if (!ensureWiFiConnected()) {
        setHubStatus(false);
        return;
    }

    static unsigned long lastMdnsResolveMs = 0;
    if (millis() - lastMdnsResolveMs > 30000UL) {
        if (!resolveHubByMdns(false)) {
            setHubStatus(false);
            return;
        }
        lastMdnsResolveMs = millis();
    }

    if (millis() - lastHubPacketMs > 15000) {
        setHubStatus(false);
    }

    remote_cmd_t timeReq = {};
    timeReq.deviceId = 0;
    timeReq.command  = UDP_CMD_TIME_REQUEST;
    timeReq.protocol = 0;
    sendUdpStruct(timeReq);
}

void update_status_timer_cb(lv_timer_t * timer) {
    (void)timer;
    int percent = random(80, 100);
    ui_update_battery(percent);
}

// --------------------------------------------------------
// Sync
// --------------------------------------------------------
void request_tile_sync() {
    if (!ensureWiFiConnected()) {
        Serial.println("[Sync] Kein WLAN verfuegbar!");
        setHubStatus(false);
        return;
    }
    if (!ensureHubResolved()) {
        Serial.println("[Sync] Hub nicht aufloesbar.");
        setHubStatus(false);
        return;
    }

    remote_cmd_t syncRequest = {};
    syncRequest.deviceId = UDP_SYNC_DEVICE_ID;
    syncRequest.command  = UDP_CMD_SYNC_REQUEST;
    syncRequest.protocol = 0;

    Serial.println("[Sync] Fordere Kacheln an...");
    if (sendUdpStruct(syncRequest)) {
        Serial.println("[Sync] Request gesendet.");
    } else {
        Serial.println("[Sync] Request fehlgeschlagen.");
    }
}

// --------------------------------------------------------
// Buttons PCF8575
// Board-Label → Code-Index:  P0x = i0..7,  P1x = i8..15
//
// i0  (P00) │ CMD 20  │ POWER
// i1  (P01) │ CMD 22  │ UP         [repeat]
// i2  (P02) │ CMD 23  │ DOWN       [repeat]
// i3  (P03) │ CMD 24  │ LEFT       [repeat]
// i4  (P04) │ CMD 25  │ RIGHT      [repeat]
// i5  (P05) │ CMD 21  │ OK
// i6  (P06) │ CMD 26  │ HOME
// i7  (P07) │ CMD 28  │ BACK
// i8  (P10) │ CMD 16  │ VOL+       [repeat]
// i9  (P11) │ CMD 17  │ VOL-       [repeat]
// i10 (P12) │ CMD 27  │ APPS
// i11 (P13) │ CMD 18  │ NEXT TRACK [repeat]
// i12 (P14) │ CMD 19  │ PREV TRACK [repeat]
// i13 (P15) │ CMD 100 │ MUTE
// i14 (P16) │ frei
// i15 (P17) │ frei
// --------------------------------------------------------
void pcf_button_timer_cb(lv_timer_t * timer) {
    (void)timer;

    if (isScanningHub) return;

    Wire.beginTransmission(PCF_ADDRESS);
    if (Wire.endTransmission() != 0) return;

    Wire.requestFrom((uint16_t)PCF_ADDRESS, (uint8_t)2);
    if (Wire.available() == 2) {
        uint8_t  lowByte      = Wire.read();
        uint8_t  highByte     = Wire.read();
        uint16_t currentState = (highByte << 8) | lowByte;
        unsigned long now     = millis();

        for (int i = 0; i < 16; i++) {
            bool isPressed  = !((currentState >> i) & 1);
            bool wasPressed = !((pcfLastState  >> i) & 1);

            if (isPressed && !wasPressed) {
                // ── Flanke: frisch gedrückt ──────────────────────
                pcfLastPress[i] = now;
                blLastTouchMs   = now;

                remote_cmd_t cmdData = {};
                cmdData.deviceId = current_device_id;
                cmdData.protocol = current_device_protocol;
                bool sendCommand = true;

                switch (i) {
                    case 0:  cmdData.command = 20;  break;  // POWER
                    case 1:  cmdData.command = 22;  break;  // UP
                    case 2:  cmdData.command = 23;  break;  // DOWN
                    case 3:  cmdData.command = 24;  break;  // LEFT
                    case 4:  cmdData.command = 25;  break;  // RIGHT
                    case 5:  cmdData.command = 21;  break;  // OK
                    case 6:  cmdData.command = 26;  break;  // HOME
                    case 7:  cmdData.command = 28;  break;  // BACK  ← fix (war 29)
                    case 8:  cmdData.command = 16;  break;  // VOL+
                    case 9:  cmdData.command = 17;  break;  // VOL-
                    case 10: cmdData.command = 27;  break;  // APPS
                    case 11: cmdData.command = 18;  break;  // NEXT TRACK
                    case 12: cmdData.command = 19;  break;  // PREV TRACK
                    case 13: cmdData.command = 100; break;  // MUTE
                    default: sendCommand = false;   break;  // P16/P17 frei
                }

                if (sendCommand) {
                    if (sendUdpStruct(cmdData)) {
                        Serial.printf("[PCF] P%d Einzel-Druck (CMD:%u Dev:%u Proto:%u)\n",
                                      i, cmdData.command, cmdData.deviceId, cmdData.protocol);
                    }
                }

            } else if (isPressed && wasPressed) {
                // ── Dauerfeuer für Navigations- und Lautstärke-Tasten ──
                bool isRepeatKey =
                    (i == 1 || i == 2 || i == 3 || i == 4 ||   // UP/DOWN/LEFT/RIGHT
                     i == 8 || i == 9 ||                        // VOL+/VOL-
                     i == 11 || i == 12);                       // NEXT/PREV

                if (isRepeatKey && (now - pcfLastPress[i] > 400)) {
                    pcfLastPress[i] = now - 250;
                    blLastTouchMs   = now;

                    remote_cmd_t repCmd = {};
                    repCmd.deviceId = current_device_id;
                    repCmd.protocol = current_device_protocol;
                    bool sendRepeat = true;

                    switch (i) {
                        case 1:  repCmd.command = 22; break;  // UP
                        case 2:  repCmd.command = 23; break;  // DOWN
                        case 3:  repCmd.command = 24; break;  // LEFT
                        case 4:  repCmd.command = 25; break;  // RIGHT
                        case 8:  repCmd.command = 16; break;  // VOL+
                        case 9:  repCmd.command = 17; break;  // VOL-
                        case 11: repCmd.command = 18; break;  // NEXT TRACK
                        case 12: repCmd.command = 19; break;  // PREV TRACK
                        default: sendRepeat = false;  break;
                    }

                    if (sendRepeat) {
                        if (sendUdpStruct(repCmd)) {
                            Serial.printf("[PCF] P%d DAUERFEUER (CMD:%u Dev:%u Proto:%u)\n",
                                          i, repCmd.command, repCmd.deviceId, repCmd.protocol);
                        }
                    }
                }
            }
        }

        pcfLastState = currentState;
    }
}

// --------------------------------------------------------
// LVGL Display Flush
// --------------------------------------------------------
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)&color_p->full, w * h, true);
    tft.endWrite();

    lv_disp_flush_ready(disp);
}

// --------------------------------------------------------
// Touch - mit Backlight-Wake-Logik
// --------------------------------------------------------
void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    (void)indev_driver;

    Wire.beginTransmission(0x38);
    if (Wire.endTransmission() != 0) {
        data->state = LV_INDEV_STATE_REL;
        return;
    }

 FT6336U_TouchPointType tp = ft6336u.scan();
if (tp.touch_count > 0) {
    // Screen war aus -> aufwachen, Touch NICHT an LVGL weiterleiten
    if (bl_touch_activity()) {
        data->state = LV_INDEV_STATE_REL;
        return;
    }
    blLastTouchMs = millis();                          // Timer reset
    if (blLevel < BL_FULL && blAwake) bl_set(BL_FULL); // ← NEU: bei Dimm sofort hell
    data->state   = LV_INDEV_STATE_PR;
        data->point.x  = 240 - tp.tp[0].x;
        data->point.y  = 320 - tp.tp[0].y;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

// --------------------------------------------------------
// Discovery Hooks
// --------------------------------------------------------
extern "C" void start_ble_discovery() {
    Serial.println("[BLE] Discovery aktuell deaktiviert.");
}

extern "C" void start_wifi_discovery() {
    WiFi.scanNetworks(true);
}

// =========================================================
// SETUP
// =========================================================
void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println("\n\n--- FREEMOTE UDP CLIENT BOOTING ---");

    Wire.begin(16, 15);
    Wire.setClock(100000);

    Wire.beginTransmission(PCF_ADDRESS);
    Wire.write(0xFF);
    Wire.write(0xFF);
    if (Wire.endTransmission() == 0) {
        Serial.println("[PCF] PCF8575 Init OK.");
    }

    ft6336u.begin();

    tft.init();
    tft.setRotation(2);
    tft.fillScreen(TFT_BLACK);

    // --------------------------------------------------------
    // Backlight per LEDC-PWM initialisieren (ersetzt digitalWrite)
    // --------------------------------------------------------
    ledcAttach(BL_PIN, BL_LEDC_FREQ, BL_LEDC_RES);
    bl_set(BL_FULL);
    blLastTouchMs = millis();
    Serial.println("[BL] Backlight PWM bereit.");

    if (!LittleFS.begin(true)) {
        Serial.println("[FS] LittleFS Mount Failed!");
    }

    loadHubConfig();

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);
    ensureWiFiConnected();

    lv_init();
    lv_disp_draw_buf_init(&draw_buf, buf, NULL, 240 * 20);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res  = 240;
    disp_drv.ver_res  = 320;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    ui_init();

    randomSeed(millis());

    lv_timer_create(espnow_ping_timer_cb,   5000, NULL);
    lv_timer_create(update_status_timer_cb, 5000, NULL);
    lv_timer_create(pcf_button_timer_cb,      30, NULL);

    startAutoDiscovery();
}

// =========================================================
// LOOP
// =========================================================
void loop() {
    lv_timer_handler();
    pollUdp();

    // Backlight Dimmer - laeuft bei jedem Loop-Tick
    bl_loop_tick();

    if (WiFi.status() != WL_CONNECTED && millis() - lastWifiRetryMs > 10000) {
        lastWifiRetryMs = millis();
        ensureWiFiConnected();
    }

    if (sync_completed_flag) {
        sync_completed_flag = false;

        File f = LittleFS.open("/devices.json", "w");
        if (f) {
            f.print(sync_json_buffer);
            f.close();
            Serial.println("[Sync] devices.json geschrieben, update UI...");
            ui_sync_completed_action();
        } else {
            Serial.println("[Sync] Konnte /devices.json nicht schreiben!");
        }

        sync_json_buffer = "";
    }

    delay(5);
}
