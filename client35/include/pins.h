#pragma once

// ============================================================
// Pinbelegung Guition JC3248W535C (ESP32-S3, 3,5" 320x480)
// Quellen: done.land, atomic14.com, Spotpear-Forum (siehe README)
// ============================================================

// --- Display: AXS15231B ueber QSPI (fest verdrahtet) ---
#define PIN_LCD_CS    45
#define PIN_LCD_SCK   47
#define PIN_LCD_D0    21
#define PIN_LCD_D1    48
#define PIN_LCD_D2    40
#define PIN_LCD_D3    39
#define PIN_LCD_BL     1   // Hintergrundlicht, HIGH = an (PWM moeglich)

#define LCD_WIDTH    320   // Hochformat (nativ)
#define LCD_HEIGHT   480

// --- Touch: im AXS15231B eingebaut, I2C (fest verdrahtet) ---
#define PIN_TOUCH_SDA  4
#define PIN_TOUCH_SCL  8
#define PIN_TOUCH_INT  3   // laut Schaltplan; wird bisher nicht benutzt
#define TOUCH_I2C_ADDR 0x3B

// Falls Touch-Punkte verdreht/gespiegelt sind: hier umstellen.
// Im seriellen Monitor siehst du die Rohwerte ("[Touch] x=.. y=..").
#define TOUCH_SWAP_XY   0
#define TOUCH_INVERT_X  0
#define TOUCH_INVERT_Y  0

// --- SD-Karte (SPI, fest verdrahtet) ---
#define PIN_SD_CS    10
#define PIN_SD_MOSI  11
#define PIN_SD_SCK   12
#define PIN_SD_MISO  13

// --- Fest belegt, NICHT fuer eigene Sachen nutzen ---
// Audio I2S: DIN 41, BCLK 42, LRCLK 2
// Akku-Spannung: GPIO 5 (Spannungsteiler, Faktor ca. 1,33)
// USB: 19/20, BOOT-Taste: 0, UART0 (Stecker P1): 43/44

// --- Freie Pins fuer spaetere Erweiterungen (geplant) ---
// Stecker P2: GPIO 6, 7, 15, 16, 9, 14  (46 = Strapping-Pin, meiden)
// Stecker P3/P4 (QWIIC): GPIO 17, 18
#define PIN_TOUCHPAD_LEFT   6   // ESP32-Touch-Kanal T6 (seitliches Touch-Pad)
#define PIN_TOUCHPAD_RIGHT  7   // ESP32-Touch-Kanal T7 (seitliches Touch-Pad)
#define PIN_IR_TX           9   // IR-LED(s) ueber Transistor! 2 LEDs in Reihe am selben Transistor
#define PIN_IR_RX          15   // IR-Empfaenger (TSOP38238 / VS1838B) zum Anlernen, an 3,3 V
#define PIN_EXT_SDA        17   // z. B. PCF8575 fuer echte Tasten
#define PIN_EXT_SCL        18
