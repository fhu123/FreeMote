#include "config.h"
#include "udp_protocol.h"
#include <nvs_flash.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>

// Vorwärtsdeklarationen
void ensureFiles();
void loadJSONs();
void initRgbOff();
void updateRssiLed();
void setupRoutes();
void applyBleDisconnectFix();
void initUdp();
void pollUdp();

// Globale Variablen
const char* APNAME   = "FreeMote-HUB-Setup";
const char* HOSTNAME = "freemote-hub";

IRsend irsend(IRSENDPIN);
IRrecv irrecv(IRRECVPIN, 1024, 50, true);
decode_results results;
BleKeyboard bleKeyboard("FreeMote-Hub", "FreeMote", 100);
AsyncWebServer server(8888);
Adafruit_NeoPixel pixels(NUMPIXELS, RGBPIN, NEO_GRB + NEO_KHZ800);
WiFiUDP udp;

StaticJsonDocument<6144> irCodes;
StaticJsonDocument<1024> hubSettings;
StaticJsonDocument<2048> devices;

bool isLearningMode = false;
bool blePairingMode = false;
unsigned long blePairingStart = 0;
decode_type_t lastType = UNKNOWN;
uint64_t lastValue = 0;
uint16_t lastBits = 0;
String currentSSID;
String currentIP;
int currentChannel = 0;
int lastRssi = -100;
unsigned long lastPacketMs = 0;

IPAddress lastRemoteIp(0, 0, 0, 0);
uint16_t lastRemotePort = 0;

void setup() {
  Serial.begin(115200);
  delay(1200);

  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    err = nvs_flash_init();
  }

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  pinMode(IRSENDPIN, OUTPUT);
  digitalWrite(IRSENDPIN, LOW);
  pinMode(IRRECVPIN, INPUT_PULLUP);

  initRgbOff();
  irsend.begin();
  irrecv.enableIRIn();

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS Fehler...");
    return;
  }

  ensureFiles();
  loadJSONs();

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);

  WiFiManager wm;
  wm.setConfigPortalBlocking(true);
  digitalWrite(LED_BUILTIN, LOW);

  if (!wm.autoConnect(APNAME)) {
    Serial.println("WiFiManager autoConnect fehlgeschlagen. Neustart...");
    delay(3000);
    ESP.restart();
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  digitalWrite(LED_BUILTIN, HIGH);

  currentSSID = WiFi.SSID();
  currentIP = WiFi.localIP().toString();
  currentChannel = WiFi.channel();
  lastRssi = WiFi.RSSI();

  configTime(3600, 3600, "pool.ntp.org");

  if (MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 8888);
    Serial.printf("mDNS aktiv: %s.local\n", HOSTNAME);
  } else {
    Serial.println("mDNS Start fehlgeschlagen.");
  }

  initUdp();
  setupRoutes();

  // BLE bewusst spaeter starten, wenn WLAN/FS/Web bereits sauber stehen
  bleKeyboard.begin();
  applyBleDisconnectFix();

  Serial.println();
  Serial.println("--- FREEMOTE HUB BOOT ---");
  Serial.printf("SSID: %s\n", currentSSID.c_str());
  Serial.printf("IP: %s\n", currentIP.c_str());
  Serial.printf("Channel: %d\n", currentChannel);
  Serial.printf("UDP bereit auf Port %u\n", UDP_PORT);
  Serial.println("Webserver gestartet.");
  Serial.println("BLE HID gestartet.");
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    currentSSID = WiFi.SSID();
    currentIP = WiFi.localIP().toString();
    currentChannel = WiFi.channel();
    lastRssi = WiFi.RSSI();
  }

  pollUdp();
  updateRssiLed();

  if (blePairingMode && millis() - blePairingStart > 30000) {
    blePairingMode = false;
    Serial.println("BLE Pairing Fenster beendet.");
  }

  if (irrecv.decode(&results)) {
    if (isLearningMode && results.decode_type != UNKNOWN && results.bits >= 12) {
      lastType = results.decode_type;
      lastValue = results.value;
      lastBits = results.bits;
      isLearningMode = false;
    }
    irrecv.resume();
  }

  yield();
}