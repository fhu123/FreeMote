#include "games.h"

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <lvgl.h>

#include "launcher.h"
#include "pins.h"

// ------------------------------------------------------------
// SD-Karte (SPI, eigener SPI-Bus, damit sie dem Display nicht dazwischenfunkt)
// Spiele liegen im Ordner /games auf der Karte.
// ------------------------------------------------------------
static SPIClass sdSpi(HSPI);
static bool     sdReady = false;

static bool sd_mount() {
  if (sdReady) return true;
  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  sdReady = SD.begin(PIN_SD_CS, sdSpi, 20000000);
  Serial.printf("[SD] %s\n", sdReady ? "Karte erkannt" : "Keine Karte / Fehler");
  return sdReady;
}

// Welche Dateien zeigen wir an?
static const char* game_kind(const String& name) {
  String n = name;
  n.toLowerCase();
  if (n.endsWith(".wad")) return "Doom (WAD)";
  if (n.endsWith(".nes")) return "NES";
  if (n.endsWith(".gb"))  return "Game Boy";
  if (n.endsWith(".gbc")) return "Game Boy Color";
  if (n.endsWith(".sms")) return "Master System";
  if (n.endsWith(".bin")) return "Firmware";
  return nullptr;
}

// ------------------------------------------------------------
static lv_obj_t* scrGames = nullptr;
static lv_obj_t* scrBack  = nullptr;   // Bildschirm, zu dem wir zurueckgehen
static lv_obj_t* listSd   = nullptr;
static lv_obj_t* lblInfo  = nullptr;

static void back_event(lv_event_t*) {
  if (scrBack) lv_scr_load(scrBack);
}

// Fortschritt beim Kopieren sofort anzeigen
static void show_progress(const char* text) {
  lv_label_set_text(lblInfo, text);
  lv_refr_now(nullptr);
}

// Firmware von der SD-Karte starten (kehrt bei Erfolg nicht zurueck)
static void launch(const String& path) {
  if (!sd_mount()) {
    lv_label_set_text(lblInfo, "Keine SD-Karte gefunden.");
    return;
  }
  String err = launcher_start(path.c_str(), show_progress);
  lv_label_set_text(lblInfo, err.c_str());
}

static void nes_event(lv_event_t*) { launch("/games/nes.bin"); }

static void sd_file_event(lv_event_t* e) {
  String name = lv_list_get_btn_text(listSd, lv_event_get_target(e));
  String lower = name;
  lower.toLowerCase();
  if (lower.endsWith(".bin")) {
    launch("/games/" + name);
  } else if (lower.endsWith(".nes")) {
    lv_label_set_text(lblInfo, "NES-Spiele gehoeren nach /games/nes/.\nDann oben auf \"NES\" tippen.");
  } else {
    lv_label_set_text_fmt(lblInfo, "%s\nDafuer gibt es noch keinen Emulator.", name.c_str());
  }
}

static void sd_scan() {
  lv_obj_clean(listSd);

  if (!sd_mount()) {
    lv_label_set_text(lblInfo, "Keine SD-Karte gefunden.\n(FAT32, Ordner /games)");
    return;
  }

  File dir = SD.open("/games");
  if (!dir || !dir.isDirectory()) {
    lv_label_set_text(lblInfo, "Ordner /games fehlt auf der Karte.");
    return;
  }

  int count = 0;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    if (f.isDirectory()) continue;
    String name = f.name();
    const char* kind = game_kind(name);
    if (!kind) continue;
    lv_obj_t* b = lv_list_add_btn(listSd, LV_SYMBOL_FILE, name.c_str());
    lv_obj_add_event_cb(b, sd_file_event, LV_EVENT_CLICKED, nullptr);
    Serial.printf("[SD] %s (%s, %u KB)\n", name.c_str(), kind, (unsigned)(f.size() / 1024));
    count++;
  }
  dir.close();

  if (count == 0) lv_label_set_text(lblInfo, "Keine Spiele in /games.");
  else            lv_label_set_text_fmt(lblInfo, "%d Datei(en) gefunden.", count);
}

static void sd_refresh_event(lv_event_t*) {
  sdReady = false;   // Karte koennte gewechselt worden sein
  SD.end();
  sd_scan();
}

static void soon_event(lv_event_t*) {
  lv_label_set_text(lblInfo, "Eingebaute Spiele kommen spaeter :)");
}

static lv_obj_t* make_tile(lv_obj_t* parent, int x, int y, const char* text,
                           lv_color_t color, lv_event_cb_t cb) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, 148, 64);
  lv_obj_set_style_bg_color(b, color, 0);
  lv_obj_set_style_radius(b, 12, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(l);
  return b;
}

static void build() {
  scrGames = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scrGames, lv_color_hex(0x101418), 0);
  lv_obj_set_style_text_color(scrGames, lv_color_white(), 0);
  lv_obj_clear_flag(scrGames, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* back = lv_btn_create(scrGames);
  lv_obj_set_pos(back, 8, 6);
  lv_obj_set_size(back, 90, 36);
  lv_obj_set_style_bg_color(back, lv_color_hex(0x2A3038), 0);
  lv_obj_add_event_cb(back, back_event, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* bl = lv_label_create(back);
  lv_label_set_text(bl, LV_SYMBOL_LEFT " Zurueck");
  lv_obj_center(bl);

  lv_obj_t* title = lv_label_create(scrGames);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
  lv_label_set_text(title, "Spiele");
  lv_obj_align(title, LV_ALIGN_TOP_RIGHT, -12, 12);

  // Kacheln: eingebaute Spiele (Platzhalter) + SD-Karte
  make_tile(scrGames, 8,   52, LV_SYMBOL_PLAY " NES\n(von SD-Karte)", lv_color_hex(0xB03A2E), nes_event);
  make_tile(scrGames, 164, 52, "Snake\n(bald)", lv_color_hex(0x1E8449), soon_event);
  make_tile(scrGames, 8,  124, LV_SYMBOL_SD_CARD " Von SD-Karte\nneu einlesen",
            lv_color_hex(0x5B2C6F), sd_refresh_event);
  make_tile(scrGames, 164, 124, "Pong\n(bald)", lv_color_hex(0x1F618D), soon_event);

  // Liste der Spieldateien auf der SD-Karte
  listSd = lv_list_create(scrGames);
  lv_obj_set_pos(listSd, 8, 198);
  lv_obj_set_size(listSd, 304, 210);

  lblInfo = lv_label_create(scrGames);
  lv_obj_set_width(lblInfo, 304);
  lv_obj_set_style_text_font(lblInfo, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblInfo, lv_color_hex(0x9AA5B1), 0);
  lv_obj_set_pos(lblInfo, 8, 418);
  lv_label_set_text(lblInfo, "");
}

void games_open() {
  scrBack = lv_scr_act();
  if (!scrGames) build();
  lv_scr_load(scrGames);
  sd_scan();
}
