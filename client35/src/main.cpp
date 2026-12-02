// ============================================================
// FreeMote 3.5" – Fernbedienung fuer Guition JC3248W535C
// Fernbedienung mit eigenem IR (senden + anlernen); Hub nur noch optional
// ============================================================
#include <Arduino.h>
#include <lvgl.h>

#include "display.h"
#include "hub_link.h"
#include "ir.h"
#include "store.h"
#include "sdcard.h"
#include "ui.h"
#include "web.h"
#include "wifi_setup.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== FreeMote 3.5\" startet ===");
  Serial.printf("PSRAM: %u KB frei\n", ESP.getFreePsram() / 1024);

  if (!display_begin()) {
    Serial.println("Display-Start fehlgeschlagen – bitte Log pruefen.");
  }

  store_begin();                  // Geraete + IR-Codes aus dem Flash
  if (sd_mount()) store_backup_sd();   // Kopie der Codes auf der SD-Karte
  ir_begin();
  bool hasWifi = hub_begin();
  ui_begin();
  if (!hasWifi) wifisetup_open();   // erster Start: WLAN am Bildschirm einrichten

  lv_timer_handler();            // erstes Bild zeichnen ...
  display_set_brightness(200);   // ... dann Licht an
}

void loop() {
  hub_loop();
  web_loop();
  display_loop();

  static uint32_t lastStatus = 0;
  if (millis() - lastStatus > 1000) {
    lastStatus = millis();
    ui_update_status();
  }
  delay(5);
}
