// ============================================================
// FreeMote 3.5" – Fernbedienung fuer Guition JC3248W535C
// Meilenstein 1: Display + Touch laufen, Tastendruck -> UDP an den Hub
// ============================================================
#include <Arduino.h>
#include <lvgl.h>

#include "display.h"
#include "hub_link.h"
#include "ui.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== FreeMote 3.5\" startet ===");
  Serial.printf("PSRAM: %u KB frei\n", ESP.getFreePsram() / 1024);

  if (!display_begin()) {
    Serial.println("Display-Start fehlgeschlagen – bitte Log pruefen.");
  }

  hub_begin();
  ui_begin();

  lv_timer_handler();            // erstes Bild zeichnen ...
  display_set_brightness(200);   // ... dann Licht an
}

void loop() {
  hub_loop();
  display_loop();

  static uint32_t lastStatus = 0;
  if (millis() - lastStatus > 1000) {
    lastStatus = millis();
    ui_update_status();
  }
  delay(5);
}
