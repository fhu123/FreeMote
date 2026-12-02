#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// ============================================================
// Geraete und IR-Codes, gespeichert im Flash (LittleFS).
// Gleiches Format wie beim FreeMote-Hub, damit Backups passen:
//   /devices.json  [{"id":1,"name":"TV","color":"#2E86DE","type":"IR"}, ...]
//   /codes.json    {"1_20":{"proto":"NEC","code":"0x20DF10EF","bits":32}, ...}
// Zusaetzlich (nur FreeMote 3.5"): Roh-Signale
//   {"1_20":{"proto":"RAW","raw":[9000,4500,560,...],"khz":38}}
// ============================================================

struct Device {
  uint8_t id;
  String  name;
  String  color;   // "#RRGGBB"
  String  type;    // "IR", "HYBRID", "BLE"
};

bool store_begin();                       // LittleFS starten, Dateien laden

int    store_device_count();
Device store_device(int index);
int    store_device_index(uint8_t id);    // -1 = nicht gefunden
uint8_t store_device_add(const Device& d); // neue ID zurueck
void   store_device_update(const Device& d);
void   store_device_remove(uint8_t id);   // loescht auch seine Codes

bool   store_has_code(uint8_t dev, uint16_t cmd);
JsonObject store_code(uint8_t dev, uint16_t cmd);   // null, wenn keiner
void   store_set_code(uint8_t dev, uint16_t cmd, JsonDocument& code);
void   store_delete_code(uint8_t dev, uint16_t cmd);
int    store_code_count(uint8_t dev);

// Fuer Geraete, die selbst lernen koennen (z. B. Apple TV):
// eindeutige NEC-Codes fuer alle Standardtasten erzeugen.
void   store_generate_codes(uint8_t dev);

uint32_t store_color(const String& hex);  // "#RRGGBB" -> 0xRRGGBB

// --- Webinterface / Backup ---
#define STORE_DEVICES_FILE "/devices.json"
#define STORE_CODES_FILE   "/codes.json"

// JSON-Datei uebernehmen. Erkannt werden:
//   [ ... ]                          devices.json (Hub)  -> ersetzt die Geraete
//   {"name":..,"codes":{"20":{..}}}  Geraete-Vorlage     -> neues Geraet mit Codes
//   {"1_20":{..}, ...}               codes.json (Hub)    -> Codes ergaenzen/ueberschreiben
// msg beschreibt das Ergebnis.
bool store_import(JsonDocument& doc, String& msg);

// Kopie von devices.json + codes.json nach /freemote/backup auf der SD-Karte.
// Passiert automatisch nach jeder Aenderung, wenn eine Karte steckt.
bool store_backup_sd();
