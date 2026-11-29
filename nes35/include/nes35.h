#pragma once
#include <stdint.h>
#include <stdbool.h>

// Gemeinsame Funktionen zwischen C-Teil (osd.c, nofrendo) und C++-Teil.

#ifdef __cplusplus
extern "C" {
#endif

// Bildschirm
void screen_begin(void);
void screen_nes_frame(const uint8_t* lines[]);   // 256x240 Palettenindizes
extern uint16_t myPalette[256];                  // NES-Palette in RGB565 (osd.c)

// Gamepad (Touch). Bits: 1 = gedrueckt
enum {
  PAD_UP = 1 << 0, PAD_DOWN = 1 << 1, PAD_LEFT = 1 << 2, PAD_RIGHT = 1 << 3,
  PAD_SELECT = 1 << 4, PAD_START = 1 << 5, PAD_A = 1 << 6, PAD_B = 1 << 7,
  PAD_MENU = 1 << 8,
};
uint32_t pad_read(void);
void     pad_menu(void);         // Pausen-Menue (blockiert bis Auswahl)

// Ton
int  sound_begin(void);
void sound_frame(void);
void sound_set_callback(void (*cb)(void* buffer, int length));
int  sound_rate(void);

// Zurueck zur Fernbedienung (anderer App-Bereich im Flash)
void back_to_remote(void);

#ifdef __cplusplus
}
#endif
