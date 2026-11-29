#include "ir.h"

#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRrecv.h>
#include <IRutils.h>

#include "pins.h"
#include "store.h"

static IRsend irsend(PIN_IR_TX);
// Grosser Puffer + 50 ms Pause, damit auch lange Signale (z. B. Klima, RAW) passen
static IRrecv irrecv(PIN_IR_RX, 1024, 50, true);
static decode_results results;
static bool learning = false;

void ir_begin() {
  irsend.begin();
  irrecv.setUnknownThreshold(12);   // kurze Stoersignale ignorieren
}

// ------------------------------------------------------------
bool ir_send_code(JsonObjectConst code) {
  if (code.isNull()) return false;
  String proto = code["proto"] | "";

  bool wasLearning = learning;
  if (wasLearning) irrecv.disableIRIn();   // nicht das eigene Signal "lernen"

  bool ok = false;
  if (proto == "RAW") {
    JsonArrayConst raw = code["raw"];
    uint16_t khz = code["khz"] | 38;
    size_t n = raw.size();
    if (n > 0) {
      uint16_t* buf = new uint16_t[n];
      for (size_t i = 0; i < n; i++) buf[i] = raw[i] | 0;
      irsend.sendRaw(buf, n, khz);
      delete[] buf;
      ok = true;
    }
  } else {
    decode_type_t type = strToDecodeType(proto.c_str());
    const char* hex = code["code"] | "";
    uint16_t bits = code["bits"] | 0;
    uint64_t value = strtoull(hex, nullptr, 16);
    if (type != UNKNOWN && bits > 0) {
      ok = irsend.send(type, value, bits);
    }
    if (!ok) Serial.printf("[IR] Protokoll %s nicht sendbar\n", proto.c_str());
  }

  if (wasLearning) irrecv.enableIRIn();
  return ok;
}

bool ir_send(uint8_t deviceId, uint16_t command) {
  JsonObject code = store_code(deviceId, command);
  if (code.isNull()) return false;
  bool ok = ir_send_code(code);
  Serial.printf("[IR] Geraet %u Taste %u -> %s\n", deviceId, command, ok ? "gesendet" : "FEHLER");
  return ok;
}

// ------------------------------------------------------------
void ir_learn_start() {
  if (learning) return;
  irrecv.enableIRIn();
  learning = true;
  Serial.println("[IR] Anlernen: warte auf Signal ...");
}

void ir_learn_stop() {
  if (!learning) return;
  irrecv.disableIRIn();
  learning = false;
}

bool ir_learn_poll(JsonDocument& code, String& text) {
  if (!learning || !irrecv.decode(&results)) return false;

  bool got = false;
  code.clear();

  if (results.repeat) {
    // Wiederhol-Signal (Taste gehalten) -> ignorieren
  } else if (results.decode_type != UNKNOWN && results.bits >= 12) {
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%llX", (unsigned long long)results.value);
    code["proto"] = typeToString(results.decode_type);
    code["code"]  = hex;
    code["bits"]  = results.bits;
    text = typeToString(results.decode_type) + " " + hex + " (" + results.bits + " Bit)";
    got = true;
  } else if (results.rawlen > 12) {
    // Unbekanntes Protokoll: Roh-Signal speichern (Zeiten in Mikrosekunden)
    uint16_t* raw = resultToRawArray(&results);
    uint16_t len = getCorrectedRawLength(&results);
    code["proto"] = "RAW";
    code["khz"]   = 38;
    JsonArray arr = code["raw"].to<JsonArray>();
    for (uint16_t i = 0; i < len; i++) arr.add(raw[i]);
    delete[] raw;
    text = String("Roh-Signal (") + len + " Werte)";
    got = true;
  }

  if (got) Serial.printf("[IR] Gelernt: %s\n", text.c_str());
  irrecv.resume();
  return got;
}
