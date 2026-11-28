#include "config.h"

#define LED_MIN_BRIGHTNESS    3
#define LED_MAX_BRIGHTNESS    8
#define LED_STEP_DELAY_MS     35
#define LED_SIGNAL_TIMEOUT_MS 3000
#define RSSI_GOOD_THRESHOLD   -67
#define RSSI_MEDIUM_THRESHOLD -75
#define RSSI_OFF_THRESHOLD    -88
#define WIFI_RSSI_REFRESH_MS  4000

int ledBrightness = LED_MIN_BRIGHTNESS;
int ledFadeDir = 1;
unsigned long lastLedStepMs = 0;
unsigned long lastWifiRssiReadMs = 0;

bool isLedEnabled() { return hubSettings["ledEnabled"].as<bool>(); }
bool isLedPulseEnabled() { return hubSettings["ledPulse"].as<bool>(); }

const char* getRssiLevelText(int rssi) {
  if (lastPacketMs == 0 || millis() - lastPacketMs > LED_SIGNAL_TIMEOUT_MS || WiFi.status() != WL_CONNECTED) return "AUS";
  if (rssi >= RSSI_GOOD_THRESHOLD) return "GRUEN";
  if (rssi >= RSSI_MEDIUM_THRESHOLD) return "GELB";
  if (rssi < RSSI_OFF_THRESHOLD) return "AUS";
  return "ROT";
}

String getStatusJson() {
  JsonDocument doc;
  doc["ssid"] = currentSSID;
  doc["ip"] = currentIP;
  doc["channel"] = currentChannel;
  doc["learning"] = isLearningMode;
  doc["bleConnected"] = bleKeyboard.isConnected();
  doc["blePairing"] = blePairingMode;
  doc["ledEnabled"] = isLedEnabled();
  doc["ledPulse"] = isLedPulseEnabled();
  doc["lastRssi"] = lastRssi;
  doc["ledLevel"] = getRssiLevelText(lastRssi);
  doc["udpClientIp"] = (lastRemotePort > 0) ? lastRemoteIp.toString() : "-";
  doc["udpClientPort"] = lastRemotePort;
  doc["udpLastSeenMs"] = (lastPacketMs > 0) ? (long)(millis() - lastPacketMs) : -1;
  doc["udpOnline"] = (lastPacketMs > 0 && millis() - lastPacketMs <= LED_SIGNAL_TIMEOUT_MS);

  String out;
  serializeJson(doc, out);
  return out;
}

void initRgbOff() {
  pixels.begin();
  pixels.clear();
  pixels.setBrightness(0);
  pixels.show();
}

void showRgbColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
  pixels.setBrightness(brightness);
  pixels.setPixelColor(0, pixels.Color(r, g, b));
  pixels.show();
}

void updateRssiLed() {
  if (WiFi.status() == WL_CONNECTED && millis() - lastWifiRssiReadMs >= WIFI_RSSI_REFRESH_MS) {
    lastRssi = WiFi.RSSI();
    lastWifiRssiReadMs = millis();
  } else if (WiFi.status() != WL_CONNECTED) {
    lastRssi = -100;
  }

  if (!isLedEnabled() || lastPacketMs == 0 || millis() - lastPacketMs > LED_SIGNAL_TIMEOUT_MS || lastRssi < RSSI_OFF_THRESHOLD) {
    pixels.clear();
    pixels.show();
    return;
  }

  if (millis() - lastLedStepMs < LED_STEP_DELAY_MS) return;
  lastLedStepMs = millis();

  int brightness = LED_MAX_BRIGHTNESS;
  if (isLedPulseEnabled()) {
    ledBrightness += ledFadeDir;
    if (ledBrightness >= LED_MAX_BRIGHTNESS) {
      ledBrightness = LED_MAX_BRIGHTNESS;
      ledFadeDir = -1;
    } else if (ledBrightness <= LED_MIN_BRIGHTNESS) {
      ledBrightness = LED_MIN_BRIGHTNESS;
      ledFadeDir = 1;
    }
    brightness = ledBrightness;
  }

  if (lastRssi >= RSSI_GOOD_THRESHOLD) showRgbColor(0, 255, 0, brightness);
  else if (lastRssi >= RSSI_MEDIUM_THRESHOLD) showRgbColor(255, 180, 0, brightness);
  else showRgbColor(255, 0, 0, brightness);
}