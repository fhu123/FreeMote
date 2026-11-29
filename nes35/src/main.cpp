// ============================================================
// FreeMote NES – NES-Emulator fuer das Guition JC3248W535C
//
// Start: Die Fernbedienung (client35) kopiert diese Firmware von
// /games/nes.bin in den zweiten App-Bereich und startet neu.
// Spiele: /games/nes/*.nes auf der SD-Karte (FAT32).
// Zurueck: Menue-Taste "=" -> "Fernbedienung", oder BOOT beim Start halten.
// ============================================================
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include <esp_system.h>

// Der Emulator laeuft im Arduino-Haupttask: etwas mehr Stack geben
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

#include "nes35.h"
#include "pins.h"
#include "screen.h"

extern "C" {
#include <nofrendo.h>
}

static SPIClass sdSpi(HSPI);
static constexpr const char* ROM_DIR = "/games/nes";
static constexpr int MAX_ROMS = 64;
static String roms[MAX_ROMS];
static int romCount = 0;

// ------------------------------------------------------------
// Zurueck zur Fernbedienung: im anderen App-Bereich booten
// ------------------------------------------------------------
extern "C" void back_to_remote() {
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t desc;
  if (other && esp_ota_get_partition_description(other, &desc) == ESP_OK &&
      esp_ota_set_boot_partition(other) == ESP_OK) {
    Serial.printf("[Start] Zurueck zur Fernbedienung (%s)\n", other->label);
    delay(100);
    esp_restart();
  }
  canvas->fillScreen(RGB565_BLACK);
  canvas->setTextColor(RGB565_RED);
  canvas->setTextSize(2);
  canvas->setCursor(10, 200);
  canvas->println("Keine Fernbedienungs-");
  canvas->setCursor(10, 222);
  canvas->println("Firmware gefunden.");
  canvas->setCursor(10, 250);
  canvas->println("Bitte client35 flashen.");
  screen_flush();
  for (;;) delay(1000);
}

// ------------------------------------------------------------
static void message(const char* line1, const char* line2 = nullptr) {
  canvas->fillScreen(RGB565(16, 20, 24));
  canvas->setTextColor(RGB565_WHITE);
  canvas->setTextSize(2);
  canvas->setCursor(10, 180);
  canvas->println(line1);
  if (line2) {
    canvas->setCursor(10, 210);
    canvas->println(line2);
  }
  draw_button(10, 400, 300, 60, "Fernbedienung", RGB565(91, 44, 111));
  screen_flush();
  int16_t x, y;
  for (;;) {
    touch_wait_tap(x, y);
    if (y >= 400) back_to_remote();
  }
}

static bool is_rom(const String& n) {
  String l = n;
  l.toLowerCase();
  return l.endsWith(".nes");
}

static void scan_roms() {
  File dir = SD.open(ROM_DIR);
  if (!dir || !dir.isDirectory()) return;
  for (File f = dir.openNextFile(); f && romCount < MAX_ROMS; f = dir.openNextFile()) {
    if (f.isDirectory()) continue;
    String n = f.name();
    if (is_rom(n)) roms[romCount++] = n;
  }
  dir.close();
  // alphabetisch sortieren
  for (int i = 0; i < romCount; i++)
    for (int j = i + 1; j < romCount; j++)
      if (roms[j].compareTo(roms[i]) < 0) { String t = roms[i]; roms[i] = roms[j]; roms[j] = t; }
}

// Spieleliste: 8 pro Seite, darunter Blaettern und "Fernbedienung"
static int choose_rom() {
  const int perPage = 8, rowH = 42, top = 50;
  int page = 0;
  int pages = (romCount + perPage - 1) / perPage;

  for (;;) {
    canvas->fillScreen(RGB565(16, 20, 24));
    canvas->setTextColor(RGB565_WHITE);
    canvas->setTextSize(3);
    canvas->setCursor(10, 12);
    canvas->print("NES");
    canvas->setTextSize(2);
    canvas->setCursor(90, 18);
    canvas->printf("%d Spiele  %d/%d", romCount, page + 1, pages);

    for (int i = 0; i < perPage; i++) {
      int idx = page * perPage + i;
      if (idx >= romCount) break;
      String name = roms[idx];
      name = name.substring(0, name.length() - 4);    // ".nes" weg
      if (name.length() > 22) name = name.substring(0, 21) + "~";
      canvas->fillRoundRect(8, top + i * rowH, 304, rowH - 6, 8, RGB565(42, 48, 56));
      canvas->setCursor(18, top + i * rowH + 11);
      canvas->print(name);
    }

    const int navY = top + perPage * rowH + 6;   // 392
    if (pages > 1) {
      draw_button(8, navY, 148, 36, "< Zurueck", RGB565(42, 48, 56));
      draw_button(164, navY, 148, 36, "Weiter >", RGB565(42, 48, 56));
    }
    draw_button(8, 436, 304, 40, "Fernbedienung", RGB565(91, 44, 111));
    screen_flush();

    int16_t x, y;
    touch_wait_tap(x, y);
    if (y >= 436) back_to_remote();
    if (y >= navY && y < navY + 36 && pages > 1) {
      page = (x < 160) ? (page + pages - 1) % pages : (page + 1) % pages;
      continue;
    }
    if (y >= top && y < top + perPage * rowH) {
      int idx = page * perPage + (y - top) / rowH;
      if (idx < romCount) return idx;
    }
  }
}

// ------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== FreeMote NES ===");
  Serial.printf("[Start] Grund des letzten Neustarts: %d (1=Einschalten, 4=Absturz, 5-7=Watchdog)\n",
                (int)esp_reset_reason());

  // Watchdog fuer die Leerlauf-Tasks abschalten: Emulator und Display
  // lasten beide Kerne voll aus (so macht es auch das nofrendo-Beispiel).
  esp_task_wdt_delete(xTaskGetIdleTaskHandleForCore(0));
  esp_task_wdt_delete(xTaskGetIdleTaskHandleForCore(1));

  // Notausgang: BOOT-Taste beim Start gehalten -> Fernbedienung
  pinMode(0, INPUT_PULLUP);
  screen_begin();
  if (digitalRead(0) == LOW) back_to_remote();

  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS, sdSpi, 20000000)) {
    message("Keine SD-Karte gefunden.", "(FAT32 noetig)");
  }

  scan_roms();
  if (romCount == 0) message("Keine Spiele gefunden.", "Ordner: /games/nes/*.nes");

  int idx = choose_rom();
  static char path[300];
  snprintf(path, sizeof(path), "/sd%s/%s", ROM_DIR, roms[idx].c_str());
  Serial.printf("[NES] Starte %s\n", path);

  canvas->fillScreen(RGB565_BLACK);
  draw_gamepad();
  screen_flush();

  char* argv[1] = {path};
  nofrendo_main(1, argv);   // kehrt erst beim Beenden zurueck

  // Spiel beendet -> Neustart zeigt wieder die Liste
  ESP.restart();
}

void loop() {}
