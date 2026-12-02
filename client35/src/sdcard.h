#pragma once
#include <Arduino.h>

// SD-Karte (eigener SPI-Bus). Spiele in /games, Backups in /freemote/backup.

bool sd_mount();     // mounten, falls noch nicht geschehen
bool sd_remount();   // Karte neu einlesen (z. B. nach Wechsel)
bool sd_ready();     // ist gerade eine Karte gemountet?
