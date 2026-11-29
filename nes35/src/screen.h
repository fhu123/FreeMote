#pragma once
#include <Arduino_GFX_Library.h>

// C++-Zugriff auf Zeichenflaeche und Touch (fuer Menues in main.cpp)

extern Arduino_Canvas* canvas;      // 320x480 Bild im PSRAM, flush() schickt es ans Display

void screen_flush();                // Bild sicher ans Display senden
bool touch_get(int16_t& x, int16_t& y);    // erster Finger, true = beruehrt
void touch_wait_tap(int16_t& x, int16_t& y);  // wartet auf Antippen + Loslassen
void draw_button(int16_t x, int16_t y, int16_t w, int16_t h, const char* text, uint16_t color);
void draw_gamepad();                // Steuerung im unteren Bereich zeichnen
