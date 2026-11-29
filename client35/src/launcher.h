#pragma once
#include <Arduino.h>

// Startet eine andere Firmware (z. B. den NES-Emulator) von der SD-Karte:
// Datei -> zweiter App-Bereich im Flash -> Neustart.
// Ist dieselbe Datei schon im Flash, wird nur umgeschaltet (geht sofort).
//
// progress(text) wird zwischendurch aufgerufen, damit man am Bildschirm
// den Fortschritt sieht. Bei Erfolg kehrt die Funktion nicht zurueck.
// Rueckgabe: Fehlermeldung.
String launcher_start(const char* path, void (*progress)(const char* text));
