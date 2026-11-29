#pragma once
#include <Arduino.h>

// WLAN + Verbindung zum FreeMote-Hub (UDP)

void hub_begin();                 // WLAN starten, Hub-Adresse aus Speicher laden
void hub_loop();                  // regelmaessig aufrufen (Empfang, Suche, Zeit)
bool hub_send(uint8_t deviceId, uint16_t command);

bool        hub_wifi_ok();
bool        hub_found();          // Hub hat sich in den letzten 70 s gemeldet
const char* hub_time();           // "HH:MM" vom Hub oder "--:--"
String      hub_ip_text();
