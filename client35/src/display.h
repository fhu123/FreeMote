#pragma once
#include <Arduino.h>

// Display (AXS15231B/QSPI) + Touch + LVGL fuer das JC3248W535C

bool display_begin();               // false = Fehler (z. B. kein PSRAM)
void display_loop();                // lv_timer_handler()
void display_set_brightness(uint8_t level);   // 0..255
