#include "store.h"

#include <LittleFS.h>
#include <SD.h>
#include <IRsend.h>

#include "keys.h"
#include "sdcard.h"

static JsonDocument devicesDoc;   // Array
static JsonDocument codesDoc;     // Objekt

// ------------------------------------------------------------
static bool load(const char* path, JsonDocument& doc) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) Serial.printf("[Speicher] %s ungueltig: %s\n", path, err.c_str());
  return !err;
}

static void save(const char* path, JsonDocument& doc) {
  File f = LittleFS.open(path, "w");
  if (!f) {
    Serial.printf("[Speicher] %s konnte nicht geschrieben werden!\n", path);
    return;
  }
  serializeJson(doc, f);
  f.close();
}

static void saveDevices() { save(STORE_DEVICES_FILE, devicesDoc); store_backup_sd(); }
static void saveCodes()   { save(STORE_CODES_FILE, codesDoc); store_backup_sd(); }

static String key(uint8_t dev, uint16_t cmd) { return String(dev) + "_" + String(cmd); }

// ------------------------------------------------------------
bool store_begin() {
  if (!LittleFS.begin(true)) {   // true = beim ersten Mal formatieren
    Serial.println("[Speicher] LittleFS-Start fehlgeschlagen!");
    return false;
  }

  if (!load(STORE_DEVICES_FILE, devicesDoc) || !devicesDoc.is<JsonArray>()) {
    devicesDoc.clear();
    devicesDoc.to<JsonArray>();
  }
  if (!load(STORE_CODES_FILE, codesDoc) || !codesDoc.is<JsonObject>()) {
    codesDoc.clear();
    codesDoc.to<JsonObject>();
  }

  // Erster Start: drei Beispielgeraete anlegen (umbenennen geht jederzeit)
  if (devicesDoc.as<JsonArray>().size() == 0) {
    store_device_add({0, "TV", "#2E86DE", "IR"});
    store_device_add({0, "Apple TV", "#7F8C8D", "IR"});
    store_device_add({0, "Soundbar", "#E67E22", "IR"});
    Serial.println("[Speicher] Beispielgeraete angelegt.");
  }

  Serial.printf("[Speicher] %d Geraete, %d Codes\n", store_device_count(),
                (int)codesDoc.as<JsonObject>().size());
  return true;
}

// ------------------------------------------------------------
int store_device_count() { return devicesDoc.as<JsonArray>().size(); }

Device store_device(int index) {
  JsonObject o = devicesDoc[index];
  Device d;
  d.id    = o["id"] | 0;
  d.name  = o["name"] | "Geraet";
  d.color = o["color"] | "#19C854";
  d.type  = o["type"] | "IR";
  return d;
}

int store_device_index(uint8_t id) {
  int i = 0;
  for (JsonObject o : devicesDoc.as<JsonArray>()) {
    if ((o["id"] | 0) == id) return i;
    i++;
  }
  return -1;
}

uint8_t store_device_add(const Device& d) {
  uint8_t id = 1;
  while (store_device_index(id) >= 0 && id < 250) id++;
  JsonObject o = devicesDoc.as<JsonArray>().add<JsonObject>();
  o["id"]    = id;
  o["name"]  = d.name;
  o["color"] = d.color;
  o["type"]  = d.type;
  saveDevices();
  return id;
}

void store_device_update(const Device& d) {
  int i = store_device_index(d.id);
  if (i < 0) return;
  JsonObject o = devicesDoc[i];
  o["name"]  = d.name;
  o["color"] = d.color;
  o["type"]  = d.type;
  saveDevices();
}

void store_device_remove(uint8_t id) {
  int i = store_device_index(id);
  if (i < 0) return;
  devicesDoc.as<JsonArray>().remove(i);
  saveDevices();

  // Codes dieses Geraets entfernen
  String prefix = String(id) + "_";
  JsonObject codes = codesDoc.as<JsonObject>();
  bool again = true;
  while (again) {
    again = false;
    for (JsonPair p : codes) {
      if (String(p.key().c_str()).startsWith(prefix)) {
        codes.remove(p.key());
        again = true;
        break;
      }
    }
  }
  saveCodes();
}

// ------------------------------------------------------------
bool store_has_code(uint8_t dev, uint16_t cmd) {
  return !codesDoc[key(dev, cmd)].isNull();
}

JsonObject store_code(uint8_t dev, uint16_t cmd) {
  return codesDoc[key(dev, cmd)].as<JsonObject>();
}

void store_set_code(uint8_t dev, uint16_t cmd, JsonDocument& code) {
  codesDoc[key(dev, cmd)] = code;
  saveCodes();
}

void store_delete_code(uint8_t dev, uint16_t cmd) {
  codesDoc.as<JsonObject>().remove(key(dev, cmd));
  saveCodes();
}

int store_code_count(uint8_t dev) {
  String prefix = String(dev) + "_";
  int n = 0;
  for (JsonPair p : codesDoc.as<JsonObject>())
    if (String(p.key().c_str()).startsWith(prefix)) n++;
  return n;
}

// NEC-Adresse 0xB0 + Geraete-ID: sehr unwahrscheinlich, dass ein echtes
// Geraet im Wohnzimmer dieselbe Adresse benutzt.
void store_generate_codes(uint8_t dev) {
  IRsend enc(0);
  for (int i = 0; i < KEY_COUNT; i++) {
    uint16_t cmd = KEYS[i].cmd;
    uint32_t value = enc.encodeNEC(0xB0 + dev, cmd & 0xFF);
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%lX", (unsigned long)value);
    codesDoc[key(dev, cmd)]["proto"] = "NEC";
    codesDoc[key(dev, cmd)]["code"]  = hex;
    codesDoc[key(dev, cmd)]["bits"]  = 32;
  }
  saveCodes();
}

uint32_t store_color(const String& hex) {
  String h = hex;
  if (h.startsWith("#")) h = h.substring(1);
  return strtoul(h.c_str(), nullptr, 16);
}

// ------------------------------------------------------------
// Import (Webinterface) und Backup auf die SD-Karte
// ------------------------------------------------------------
bool store_import(JsonDocument& doc, String& msg) {
  if (doc.is<JsonArray>()) {
    // devices.json vom Hub: Geraeteliste ersetzen
    int n = 0;
    devicesDoc.clear();
    JsonArray dst = devicesDoc.to<JsonArray>();
    for (JsonObject o : doc.as<JsonArray>()) {
      if (!o["id"].is<int>()) continue;
      JsonObject d = dst.add<JsonObject>();
      d["id"]    = o["id"];
      d["name"]  = o["name"] | "Geraet";
      d["color"] = o["color"] | "#16A085";
      d["type"]  = o["type"] | "IR";
      n++;
    }
    saveDevices();
    msg = String(n) + " Geraete uebernommen";
    return n > 0;
  }
  if (!doc.is<JsonObject>()) {
    msg = "Unbekanntes Format";
    return false;
  }

  JsonObject src = doc.as<JsonObject>();
  if (src["codes"].is<JsonObject>()) {
    // Geraete-Vorlage: neues Geraet mit allen Codes anlegen
    Device d{0, src["name"] | "Neues Geraet", src["color"] | "#16A085", src["type"] | "IR"};
    uint8_t id = store_device_add(d);
    int n = 0;
    for (JsonPair p : src["codes"].as<JsonObject>()) {
      codesDoc[String(id) + "_" + p.key().c_str()] = p.value();
      n++;
    }
    saveCodes();
    msg = "Geraet \"" + d.name + "\" mit " + String(n) + " Codes angelegt";
    return true;
  }

  // codes.json vom Hub: Schluessel "Geraet_Befehl"
  int n = 0;
  for (JsonPair p : src) {
    String k = p.key().c_str();
    if (k.indexOf('_') < 1 || !p.value().is<JsonObject>()) continue;
    codesDoc[k] = p.value();
    n++;
  }
  saveCodes();
  msg = String(n) + " Codes uebernommen";
  return n > 0;
}

static bool copyToSd(const char* from, const char* to) {
  File in = LittleFS.open(from, "r");
  if (!in) return false;
  File out = SD.open(to, FILE_WRITE);
  if (!out) { in.close(); return false; }
  uint8_t buf[512];
  size_t n;
  while ((n = in.read(buf, sizeof(buf))) > 0) out.write(buf, n);
  in.close();
  out.close();
  return true;
}

bool store_backup_sd() {
  if (!sd_ready()) return false;   // nur, wenn schon eine Karte gemountet ist
  SD.mkdir("/freemote");
  SD.mkdir("/freemote/backup");
  bool ok = copyToSd(STORE_DEVICES_FILE, "/freemote/backup/devices.json");
  ok &= copyToSd(STORE_CODES_FILE, "/freemote/backup/codes.json");
  return ok;
}
