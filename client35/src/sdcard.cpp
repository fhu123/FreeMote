#include "sdcard.h"

#include <SPI.h>
#include <SD.h>

#include "pins.h"

// Eigener SPI-Bus, damit die Karte dem Display nicht dazwischenfunkt
static SPIClass sdSpi(HSPI);
static bool     ready = false;
static bool     busStarted = false;

bool sd_mount() {
  if (ready) return true;
  if (!busStarted) {
    sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
    busStarted = true;
  }
  ready = SD.begin(PIN_SD_CS, sdSpi, 20000000);
  Serial.printf("[SD] %s\n", ready ? "Karte erkannt" : "Keine Karte / Fehler");
  return ready;
}

bool sd_remount() {
  ready = false;
  SD.end();
  return sd_mount();
}

bool sd_ready() { return ready; }
