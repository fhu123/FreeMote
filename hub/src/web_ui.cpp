#include <WiFiManager.h>
#include "config.h"
#include "web_ui.h"
#include <IRutils.h>

void saveSettings();
void saveIRCodes();
void saveDevices();
void createBackup();
bool isLedEnabled();
bool isLedPulseEnabled();
String getStatusJson();

static String normalizeDeviceType(String type) {
  type.trim();
  type.toUpperCase();

  if (type == "HY") return "HYBRID";
  if (type == "IR") return "IR";
  if (type == "BLE") return "BLE";
  if (type == "HYBRID") return "HYBRID";

  return "IR";
}

static bool sendLastLearnedCode() {
  if (lastType == UNKNOWN || lastBits == 0) return false;

  if (lastType == NEC) irsend.sendNEC(lastValue, lastBits);
  else if (lastType == SAMSUNG) irsend.sendSAMSUNG(lastValue, lastBits);
  else if (lastType == SONY) irsend.sendSony(lastValue, lastBits, 2);
  else if (lastType == LG) irsend.sendLG(lastValue, lastBits);
  else if (lastType == JVC) irsend.sendJVC(lastValue, lastBits, false);
  else if (lastType == PANASONIC) irsend.sendPanasonic64(lastValue, lastBits);
  else if (lastType == RC5) irsend.sendRC5(lastValue, lastBits);
  else if (lastType == RC6) irsend.sendRC6(lastValue, lastBits);
  else return false;

  return true;
}

static JsonArray ensureDevicesArray() {
  JsonArray arr = devices.as<JsonArray>();
  if (arr.isNull()) {
    devices.clear();
    arr = devices.to<JsonArray>();
  }
  return arr;
}

void setupRoutes() {
  server.on("/", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", index_html);
  });

  server.on("/status.json", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "application/json", getStatusJson());
  });

  server.on("/codes.json", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    String out;
    serializeJson(irCodes, out);
    request->send(200, "application/json", out);
  });

  server.on("/devices.json", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    JsonArray arr = ensureDevicesArray();
    String out;
    serializeJson(arr, out);
    request->send(200, "application/json", out);
  });

  server.on("/download/backup.json", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/backup.json", "application/json");
  });

  server.on("/download/codes.json", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/codes.json", "application/json");
  });

  server.on("/led/toggle", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    hubSettings["ledEnabled"] = !isLedEnabled();
    saveSettings();
    request->send(200, "text/plain", "OK");
  });

  server.on("/led/pulse", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    hubSettings["ledPulse"] = !isLedPulseEnabled();
    saveSettings();
    request->send(200, "text/plain", "OK");
  });

  server.on("/ble/pair", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    blePairingMode = true;
    blePairingStart = millis();
    request->send(200, "text/plain", "BLE Pairing-Fenster gestartet.");
  });

  server.on("/device/save", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("name") || !request->hasParam("id")) {
      request->send(400, "text/plain", "Param fehlt");
      return;
    }

    String name = request->getParam("name")->value();
    int id = request->getParam("id")->value().toInt();
    String color = request->hasParam("color") ? request->getParam("color")->value() : "#19C854";
    String type = request->hasParam("type") ? request->getParam("type")->value() : "IR";
    type = normalizeDeviceType(type);

    if (id <= 0) {
      request->send(400, "text/plain", "Ungueltige ID");
      return;
    }

    JsonArray arr = ensureDevicesArray();
    bool found = false;

    for (JsonObject obj : arr) {
      if ((obj["id"] | 0) == id) {
        obj["id"] = id;
        obj["name"] = name;
        obj["color"] = color;
        obj["type"] = type;
        found = true;
        break;
      }
    }

    if (!found) {
      JsonObject n = arr.add<JsonObject>();
      n["id"] = id;
      n["name"] = name;
      n["color"] = color;
      n["type"] = type;
    }

    saveDevices();
    createBackup();

    Serial.printf("[WEB] Device gespeichert: id=%d, name=%s, type=%s\n",
                  id, name.c_str(), type.c_str());

    request->send(200, "text/plain", "Geraet gespeichert!");
  });

  server.on("/device/reset", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    devices.clear();
    devices.to<JsonArray>();
    saveDevices();
    createBackup();
    Serial.println("[WEB] Alle Geraete geloescht.");
    request->send(200, "text/plain", "Geraete geloescht!");
  });

  server.on("/wifi/reset", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    WiFiManager wm;
    wm.resetSettings();
    request->send(200, "text/plain", "WLAN geloescht. Neustart...");
    delay(300);
    WiFi.disconnect(true, true);
    ESP.restart();
  });

  server.on("/learn/start", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    isLearningMode = true;
    lastType = UNKNOWN;
    lastValue = 0;
    lastBits = 0;
    request->send(200, "text/plain", "OK");
  });

  server.on("/learn/status", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (lastType != UNKNOWN) {
      char buf[32];
      snprintf(buf, sizeof(buf), "0x%llX", lastValue);
      request->send(200, "text/plain", buf);
    } else {
      request->send(200, "text/plain", "...");
    }
  });

  server.on("/learn/test", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!sendLastLearnedCode()) {
      request->send(400, "text/plain", "Kein gueltiger letzter Code.");
      return;
    }
    request->send(200, "text/plain", "Test gesendet.");
  });

  server.on("/learn/clear", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    lastType = UNKNOWN;
    lastValue = 0;
    lastBits = 0;
    isLearningMode = false;
    request->send(200, "text/plain", "Geloescht.");
  });

  server.on("/learn/save", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("dev") || !request->hasParam("cmd")) {
      request->send(400, "text/plain", "Param fehlt");
      return;
    }

    if (lastType == UNKNOWN || lastBits == 0) {
      request->send(400, "text/plain", "Noch kein IR-Code gelernt");
      return;
    }

    String key = request->getParam("dev")->value() + "_" + request->getParam("cmd")->value();
    irCodes[key]["proto"] = typeToString(lastType);

    char hb[24];
    snprintf(hb, sizeof(hb), "0x%llX", lastValue);
    irCodes[key]["code"] = hb;
    irCodes[key]["bits"] = lastBits;

    saveIRCodes();
    createBackup();

    Serial.printf("[WEB] IR-Code gespeichert: %s\n", key.c_str());
    request->send(200, "text/plain", "OK");
  });

  server.on("/learn/saveCustom", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("dev") || !request->hasParam("name")) {
      request->send(400, "text/plain", "Param fehlt");
      return;
    }

    if (lastType == UNKNOWN || lastBits == 0) {
      request->send(400, "text/plain", "Noch kein IR-Code gelernt");
      return;
    }

    String dev = request->getParam("dev")->value();
    String name = request->getParam("name")->value();

    int customId = 100;
    while (irCodes.containsKey(dev + "_" + String(customId))) customId++;

    String key = dev + "_" + String(customId);
    irCodes[key]["proto"] = typeToString(lastType);

    char hb[24];
    snprintf(hb, sizeof(hb), "0x%llX", lastValue);
    irCodes[key]["code"] = hb;
    irCodes[key]["bits"] = lastBits;
    irCodes[key]["name"] = name;

    saveIRCodes();
    createBackup();

    Serial.printf("[WEB] Benutzerdefinierter IR-Code gespeichert: %s (%s)\n",
                  key.c_str(), name.c_str());

    request->send(200, "text/plain", "OK");
  });

  server.on("/learn/delete", AsyncWebRequestMethod::HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("key")) {
      String key = request->getParam("key")->value();
      irCodes.remove(key);
      saveIRCodes();
      createBackup();
      Serial.printf("[WEB] IR-Code geloescht: %s\n", key.c_str());
    }

    request->send(200, "text/plain", "OK");
  });

  server.begin();
  Serial.println("[WEB] Web UI gestartet.");
}