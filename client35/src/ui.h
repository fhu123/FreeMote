#pragma once
#include <Arduino.h>

void ui_begin();
void ui_update_status();     // Statuszeile auffrischen (ca. 1x pro Sekunde)
void ui_refresh_devices();   // Geraete-Kacheln neu aufbauen
void ui_show_main();         // zurueck zum Fernbedienungs-Bildschirm
