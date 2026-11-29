#include <Arduino.h>
#include <ESP_I2S.h>

#include "nes35.h"

// Ton ueber den eingebauten I2S-Verstaerker (Lautsprecher an Stecker P6)
static constexpr int PIN_I2S_BCLK  = 42;
static constexpr int PIN_I2S_LRCLK = 2;
static constexpr int PIN_I2S_DOUT  = 41;

static constexpr int SAMPLE_RATE = 22050;
static constexpr int NES_FPS     = 60;
static constexpr int FRAME_SAMPLES = SAMPLE_RATE / NES_FPS;   // 367

// Lautstaerke: 0 (stumm) .. 8 (voll). Der Verstaerker ist recht laut.
static int volume = 3;

static I2SClass i2s;
static bool     ok = false;
static void (*callback)(void* buffer, int length) = nullptr;
static int16_t  samples[FRAME_SAMPLES];

extern "C" int sound_begin() {
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRCLK, PIN_I2S_DOUT);
  ok = i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
  Serial.printf("[Ton] I2S %s\n", ok ? "bereit" : "Fehler");
  return 0;
}

extern "C" void sound_set_callback(void (*cb)(void*, int)) { callback = cb; }

extern "C" int sound_rate() { return SAMPLE_RATE; }

// Wird einmal pro NES-Bild aufgerufen. Das blockierende Schreiben
// sorgt nebenbei dafuer, dass das Spiel in Originalgeschwindigkeit laeuft.
extern "C" void sound_frame() {
  if (!ok || !callback) return;
  callback(samples, FRAME_SAMPLES);
  for (int i = 0; i < FRAME_SAMPLES; i++) {
    samples[i] = (int16_t)((int32_t)samples[i] * volume / 8);
  }
  i2s.write((uint8_t*)samples, sizeof(samples));
}
