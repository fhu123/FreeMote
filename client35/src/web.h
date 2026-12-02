#pragma once
#include <Arduino.h>

// Webinterface: Spiele auf die SD-Karte laden, Geraete/Codes sichern und
// importieren. Laeuft nur, wenn es am Bildschirm eingeschaltet wurde.

bool   web_start();     // false = kein WLAN
void   web_stop();
void   web_loop();      // aus loop() aufrufen
bool   web_active();
String web_url();       // "http://192.168.x.y/"
