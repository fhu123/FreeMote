#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// IR senden (LED an PIN_IR_TX) und anlernen (Empfaenger an PIN_IR_RX)

void ir_begin();

// Gespeicherten Code senden. false = kein Code fuer diese Taste.
bool ir_send(uint8_t deviceId, uint16_t command);

// Einen Code (JSON wie in codes.json) direkt senden, z. B. zum Testen.
bool ir_send_code(JsonObjectConst code);

// Anlernen: Empfaenger an, dann regelmaessig ir_learn_poll() fragen.
void ir_learn_start();
void ir_learn_stop();
// true = Signal empfangen. code wird gefuellt, text beschreibt es kurz.
bool ir_learn_poll(JsonDocument& code, String& text);
