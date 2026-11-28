#include "config.h"

void createBackup();

static bool loadJsonFromFile(const char* path, JsonDocument& doc) {
  File f = LittleFS.open(path, "r");
  if (!f) {
    Serial.printf("[STORAGE] Datei %s konnte nicht geoeffnet werden.\n", path);
    return false;
  }

  DeserializationError err = deserializeJson(doc, f);
  f.close();

  if (err) {
    Serial.printf("[STORAGE] JSON in %s ungueltig: %s\n", path, err.c_str());
    return false;
  }

  return true;
}

void saveSettings() {
  File f = LittleFS.open("/settings.json", "w");
  if (!f) {
    Serial.println("[STORAGE] /settings.json konnte nicht geschrieben werden.");
    return;
  }

  serializeJson(hubSettings, f);
  f.close();
}

void saveIRCodes() {
  File f = LittleFS.open("/codes.json", "w");
  if (!f) {
    Serial.println("[STORAGE] /codes.json konnte nicht geschrieben werden.");
    return;
  }

  serializeJson(irCodes, f);
  f.close();
}

void saveDevices() {
  File f = LittleFS.open("/devices.json", "w");
  if (!f) {
    Serial.println("[STORAGE] /devices.json konnte nicht geschrieben werden.");
    return;
  }

  serializeJson(devices, f);
  f.close();
}

void createBackup() {
  File f = LittleFS.open("/codes.bak.json", "w");
  if (f) {
    serializeJson(irCodes, f);
    f.close();
  }

  f = LittleFS.open("/devices.bak.json", "w");
  if (f) {
    serializeJson(devices, f);
    f.close();
  }

  StaticJsonDocument<8192> backup;
  backup["timestamp"] = millis();
  backup["codes"] = irCodes.as<JsonObject>();
  backup["devices"] = devices.as<JsonArray>();
  backup["settings"] = hubSettings.as<JsonObject>();
  backup["firmware"] = "FreeMote Hub v1.0";

  f = LittleFS.open("/backup.json", "w");
  if (f) {
    serializeJson(backup, f);
    f.close();
  }
}

void ensureFiles() {
  if (!LittleFS.exists("/devices.json")) {
    File f = LittleFS.open("/devices.json", "w");
    if (f) {
      f.println("[]");
      f.close();
      Serial.println("[STORAGE] /devices.json neu angelegt.");
    }
  }

  if (!LittleFS.exists("/codes.json")) {
    File f = LittleFS.open("/codes.json", "w");
    if (f) {
      f.println("{}");
      f.close();
      Serial.println("[STORAGE] /codes.json neu angelegt.");
    }
  }

  if (!LittleFS.exists("/settings.json")) {
    hubSettings.clear();
    hubSettings["bgColor"] = "#121212";
    hubSettings["ledEnabled"] = true;
    hubSettings["ledPulse"] = true;
    saveSettings();
    Serial.println("[STORAGE] /settings.json neu angelegt.");
  }

  createBackup();
}

void loadJSONs() {
  irCodes.clear();
  devices.clear();
  hubSettings.clear();

  if (!loadJsonFromFile("/codes.json", irCodes)) {
    irCodes.to<JsonObject>();
    Serial.println("[STORAGE] /codes.json -> leeres Objekt verwendet.");
  } else if (!irCodes.is<JsonObject>()) {
    irCodes.clear();
    irCodes.to<JsonObject>();
    Serial.println("[STORAGE] /codes.json hatte falsches Format -> leeres Objekt gesetzt.");
  }

  if (!loadJsonFromFile("/devices.json", devices)) {
    devices.to<JsonArray>();
    Serial.println("[STORAGE] /devices.json -> leeres Array verwendet.");
  } else if (!devices.is<JsonArray>()) {
    devices.clear();
    devices.to<JsonArray>();
    Serial.println("[STORAGE] /devices.json hatte falsches Format -> leeres Array gesetzt.");
  }

  if (!loadJsonFromFile("/settings.json", hubSettings)) {
    hubSettings.to<JsonObject>();
    Serial.println("[STORAGE] /settings.json -> Defaults verwendet.");
  } else if (!hubSettings.is<JsonObject>()) {
    hubSettings.clear();
    hubSettings.to<JsonObject>();
    Serial.println("[STORAGE] /settings.json hatte falsches Format -> Defaults gesetzt.");
  }

  if (!hubSettings.containsKey("bgColor")) {
    hubSettings["bgColor"] = "#121212";
  }

  if (!hubSettings.containsKey("ledEnabled")) {
    hubSettings["ledEnabled"] = true;
  }

  if (!hubSettings.containsKey("ledPulse")) {
    hubSettings["ledPulse"] = true;
  }

  Serial.printf("[STORAGE] devices: %u Eintraege\n", (unsigned)devices.size());
  Serial.printf("[STORAGE] irCodes: %u Eintraege\n", (unsigned)irCodes.size());
  Serial.printf("[STORAGE] hubSettings: %u Eintraege\n", (unsigned)hubSettings.size());
}