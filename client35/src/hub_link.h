#pragma once
#include <Arduino.h>

// WLAN + Verbindung zum FreeMote-Hub (UDP)

bool hub_begin();                 // false = noch kein WLAN eingerichtet
void hub_loop();                  // regelmaessig aufrufen (Empfang, Suche, Zeit)
bool hub_send(uint8_t deviceId, uint16_t command);

// WLAN-Einrichtung
void   hub_wifi_try(const char* ssid, const char* pass);   // nur verbinden, nicht speichern
void   hub_wifi_save(const char* ssid, const char* pass);  // nach Erfolg dauerhaft merken
void   hub_wifi_restore();        // Abbruch: wieder mit gespeichertem WLAN verbinden
String hub_wifi_ssid();           // gespeichertes WLAN ("" = keins)

bool        hub_wifi_ok();
bool        hub_found();          // Hub hat sich in den letzten 70 s gemeldet
const char* hub_time();           // "HH:MM" (Internet oder Hub) oder "--:--"
void        hub_set_needed(bool needed);  // Hub nur suchen, wenn ein Geraet HYBRID/BLE ist
bool        hub_needed();
String      hub_ip_text();
