#include "ui.h"

#include <lvgl.h>
#include <Preferences.h>

#include "games.h"
#include "wifi_setup.h"
#include "hub_link.h"
#include "protocol.h"

// ------------------------------------------------------------
// Aufbau (Hochformat 320 x 480):
//   Statuszeile: Uhrzeit, WLAN, Hub
//   [Power]  [Geraet n]  [Mute]
//   [Vol+]   Steuerkreuz [CH+]
//   [Vol-]   mit OK      [CH-]
//   [Zurueck]       [Home]
//   [Apps] [Netflix] [Prime]
//   [Spiele]
//   Letzter Befehl
// ------------------------------------------------------------

static lv_obj_t* lblTime;
static lv_obj_t* lblWifi;
static lv_obj_t* lblHub;
static lv_obj_t* lblDevice;
static lv_obj_t* lblLast;

static uint8_t deviceId = 1;
static constexpr uint8_t DEVICE_MAX = 8;

// Farben
#define COL_BG      lv_color_hex(0x101418)
#define COL_BTN     lv_color_hex(0x2A3038)
#define COL_POWER   lv_color_hex(0xC0392B)
#define COL_OK      lv_color_hex(0x2E86DE)
#define COL_ACCENT  lv_color_hex(0x16A085)

// Jede Taste merkt sich ihren Befehlscode in den user_data
static void btn_event(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_PRESSED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;

  // Wiederholen beim Festhalten nur fuer Tasten mit Flag
  lv_obj_t* btn = lv_event_get_target(e);
  if (code == LV_EVENT_LONG_PRESSED_REPEAT && !lv_obj_has_flag(btn, LV_OBJ_FLAG_USER_1)) return;

  uint16_t cmd = (uint16_t)(uintptr_t)lv_event_get_user_data(e);
  bool ok = hub_send(deviceId, cmd);
  lv_label_set_text_fmt(lblLast, "Gesendet: Geraet %u, Code %u %s",
                        deviceId, cmd, ok ? "" : "(kein Hub!)");
}

static lv_obj_t* make_btn(lv_obj_t* parent, int x, int y, int w, int h,
                          const char* text, uint16_t cmd, lv_color_t color,
                          bool repeat = false) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, color, 0);
  lv_obj_set_style_radius(b, 12, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  if (repeat) lv_obj_add_flag(b, LV_OBJ_FLAG_USER_1);
  lv_obj_add_event_cb(b, btn_event, LV_EVENT_ALL, (void*)(uintptr_t)cmd);

  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

static void device_event(lv_event_t* e) {
  deviceId = (deviceId % DEVICE_MAX) + 1;
  lv_label_set_text_fmt(lblDevice, "Geraet %u", deviceId);
  Preferences p;
  p.begin("freemote35", false);
  p.putUChar("device", deviceId);
  p.end();
}

static void games_event(lv_event_t* e) {
  games_open();
}

void ui_begin() {
  Preferences p;
  p.begin("freemote35", true);
  deviceId = p.getUChar("device", 1);
  p.end();
  if (deviceId < 1 || deviceId > DEVICE_MAX) deviceId = 1;

  lv_obj_t* scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, COL_BG, 0);
  lv_obj_set_style_text_color(scr, lv_color_white(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // --- Statuszeile ---
  lblTime = lv_label_create(scr);
  lv_obj_set_style_text_font(lblTime, &lv_font_montserrat_20, 0);
  lv_obj_align(lblTime, LV_ALIGN_TOP_LEFT, 10, 8);
  lv_label_set_text(lblTime, "--:--");

  // WLAN-Symbol: antippen oeffnet die WLAN-Einrichtung
  lv_obj_t* wifiBtn = lv_btn_create(scr);
  lv_obj_set_size(wifiBtn, 48, 34);
  lv_obj_align(wifiBtn, LV_ALIGN_TOP_RIGHT, -80, 4);
  lv_obj_set_style_bg_color(wifiBtn, COL_BTN, 0);
  lv_obj_set_style_shadow_width(wifiBtn, 0, 0);
  lv_obj_add_event_cb(wifiBtn, [](lv_event_t*) { wifisetup_open(); },
                      LV_EVENT_CLICKED, nullptr);
  lblWifi = lv_label_create(wifiBtn);
  lv_obj_center(lblWifi);

  lblHub = lv_label_create(scr);
  lv_obj_align(lblHub, LV_ALIGN_TOP_RIGHT, -10, 10);

  // --- Reihe 1: Power, Geraet, Mute ---
  make_btn(scr, 8, 44, 96, 46, LV_SYMBOL_POWER, CMD_POWER, COL_POWER);
  lv_obj_t* dev = lv_btn_create(scr);
  lv_obj_set_pos(dev, 112, 44);
  lv_obj_set_size(dev, 96, 46);
  lv_obj_set_style_bg_color(dev, COL_ACCENT, 0);
  lv_obj_set_style_radius(dev, 12, 0);
  lv_obj_add_event_cb(dev, device_event, LV_EVENT_CLICKED, nullptr);
  lblDevice = lv_label_create(dev);
  lv_label_set_text_fmt(lblDevice, "Geraet %u", deviceId);
  lv_obj_center(lblDevice);
  make_btn(scr, 216, 44, 96, 46, LV_SYMBOL_MUTE, CMD_MUTE, COL_BTN);

  // --- Lautstaerke links, Kanal rechts ---
  make_btn(scr, 8, 102, 66, 76, "VOL\n" LV_SYMBOL_PLUS, CMD_VOL_UP, COL_BTN, true);
  make_btn(scr, 8, 184, 66, 76, "VOL\n" LV_SYMBOL_MINUS, CMD_VOL_DOWN, COL_BTN, true);
  make_btn(scr, 246, 102, 66, 76, "CH\n" LV_SYMBOL_PLUS, CMD_NEXT, COL_BTN, true);
  make_btn(scr, 246, 184, 66, 76, "CH\n" LV_SYMBOL_MINUS, CMD_PREV, COL_BTN, true);

  // --- Steuerkreuz mit OK (Mitte) ---
  make_btn(scr, 134, 102, 52, 52, LV_SYMBOL_UP, CMD_UP, COL_BTN, true);
  make_btn(scr, 82, 156, 50, 52, LV_SYMBOL_LEFT, CMD_LEFT, COL_BTN, true);
  make_btn(scr, 134, 156, 52, 52, "OK", CMD_OK, COL_OK);
  make_btn(scr, 188, 156, 50, 52, LV_SYMBOL_RIGHT, CMD_RIGHT, COL_BTN, true);
  make_btn(scr, 134, 210, 52, 52, LV_SYMBOL_DOWN, CMD_DOWN, COL_BTN, true);

  // --- Zurueck / Home ---
  make_btn(scr, 8, 272, 148, 50, LV_SYMBOL_LEFT " Zurueck", CMD_BACK, COL_BTN);
  make_btn(scr, 164, 272, 148, 50, LV_SYMBOL_HOME " Home", CMD_HOME, COL_BTN);

  // --- Apps-Reihe ---
  make_btn(scr, 8, 330, 96, 46, "Apps", CMD_APPS, COL_BTN);
  make_btn(scr, 112, 330, 96, 46, "Netflix", CMD_NETFLIX, lv_color_hex(0x8E1B1B));
  make_btn(scr, 216, 330, 96, 46, "Prime", CMD_PRIME, lv_color_hex(0x1B4F8E));

  // --- Spiele (Platzhalter) ---
  lv_obj_t* g = lv_btn_create(scr);
  lv_obj_set_pos(g, 8, 386);
  lv_obj_set_size(g, 304, 44);
  lv_obj_set_style_bg_color(g, lv_color_hex(0x5B2C6F), 0);
  lv_obj_set_style_radius(g, 12, 0);
  lv_obj_add_event_cb(g, games_event, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* gl = lv_label_create(g);
  lv_label_set_text(gl, LV_SYMBOL_PLAY " Spiele");
  lv_obj_center(gl);

  // --- Letzter Befehl ---
  lblLast = lv_label_create(scr);
  lv_obj_set_style_text_font(lblLast, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblLast, lv_color_hex(0x9AA5B1), 0);
  lv_obj_align(lblLast, LV_ALIGN_BOTTOM_MID, 0, -14);
  lv_label_set_text(lblLast, "Bereit");

  ui_update_status();
}

void ui_update_status() {
  lv_label_set_text(lblTime, hub_time());

  lv_label_set_text(lblWifi, LV_SYMBOL_WIFI);
  lv_obj_set_style_text_color(lblWifi,
      hub_wifi_ok() ? lv_color_hex(0x2ECC71) : lv_color_hex(0x7F8C8D), 0);

  // Hinweis, wenn das WLAN laenger nicht klappt (z. B. neues Passwort)
  static bool hintShown = false;
  if (!hub_wifi_ok() && millis() > 20000 && !hintShown) {
    lv_label_set_text(lblLast, "Kein WLAN - oben auf " LV_SYMBOL_WIFI " tippen");
    hintShown = true;
  } else if (hub_wifi_ok()) {
    hintShown = false;
  }

  lv_label_set_text(lblHub, hub_found() ? "Hub " LV_SYMBOL_OK : "Hub ?");
  lv_obj_set_style_text_color(lblHub,
      hub_found() ? lv_color_hex(0x2ECC71) : lv_color_hex(0xE67E22), 0);
}
