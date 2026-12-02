#include "ui.h"

#include <lvgl.h>
#include <Preferences.h>

#include "device_ui.h"
#include "games.h"
#include "hub_link.h"
#include "ir.h"
#include "protocol.h"
#include "store.h"
#include "web.h"
#include "web_ui.h"
#include "wifi_setup.h"

// ------------------------------------------------------------
// Aufbau (Hochformat 320 x 480):
//   Statuszeile: Uhrzeit, (Hub), WLAN
//   [TV] [Apple TV] [Soundbar] [+]   <- Geraete-Kacheln (wischbar)
//   [Power]   [Anlernen]   [Mute]
//   [Vol+]   Steuerkreuz [CH+]
//   [Vol-]   mit OK      [CH-]
//   [Zurueck]        [Home]
//   [Apps] [Netflix] [Prime] [Spiele]
//   Letzter Befehl
//
// Kachel antippen = Geraet waehlen, lange druecken = bearbeiten.
// ------------------------------------------------------------

static lv_obj_t* scrMain;
static lv_obj_t* lblTime;
static lv_obj_t* lblWifi;
static lv_obj_t* lblWeb;
static lv_obj_t* lblHub;
static lv_obj_t* lblLast;
static lv_obj_t* strip;   // Leiste mit Geraete-Kacheln

static uint8_t currentId = 0;

#define COL_BG      lv_color_hex(0x101418)
#define COL_BTN     lv_color_hex(0x2A3038)
#define COL_POWER   lv_color_hex(0xC0392B)
#define COL_OK      lv_color_hex(0x2E86DE)

// ------------------------------------------------------------
// Senden: je nach Geraete-Typ per IR oder ueber den Hub
// ------------------------------------------------------------
static void send_cmd(uint16_t cmd) {
  int idx = store_device_index(currentId);
  if (idx < 0) {
    lv_label_set_text(lblLast, "Kein Geraet gewaehlt");
    return;
  }
  Device d = store_device(idx);

  bool ok = false;
  const char* via = "IR";
  if (d.type == "BLE") {
    via = "Hub";
    ok = hub_send(d.id, cmd);
  } else {
    ok = ir_send(d.id, cmd);
    if (!ok && d.type == "HYBRID") {
      via = "Hub";
      ok = hub_send(d.id, cmd);
    }
  }

  if (ok) {
    lv_label_set_text_fmt(lblLast, "%s: Taste %u per %s", d.name.c_str(), cmd, via);
  } else if (strcmp(via, "IR") == 0) {
    lv_label_set_text_fmt(lblLast, "%s: Taste nicht angelernt", d.name.c_str());
  } else {
    lv_label_set_text_fmt(lblLast, "%s: Hub nicht erreichbar", d.name.c_str());
  }
}

static void btn_event(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_PRESSED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;

  // Wiederholen beim Festhalten nur fuer Tasten mit Flag
  lv_obj_t* btn = lv_event_get_target(e);
  if (code == LV_EVENT_LONG_PRESSED_REPEAT && !lv_obj_has_flag(btn, LV_OBJ_FLAG_USER_1)) return;

  send_cmd((uint16_t)(uintptr_t)lv_event_get_user_data(e));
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

static lv_obj_t* make_action(lv_obj_t* parent, int x, int y, int w, int h,
                             const char* text, lv_color_t color, lv_event_cb_t cb) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, color, 0);
  lv_obj_set_style_radius(b, 12, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

// ------------------------------------------------------------
// Geraete-Kacheln
// ------------------------------------------------------------
static void save_current() {
  Preferences p;
  p.begin("freemote35", false);
  p.putUChar("device", currentId);
  p.end();
}

// Hub nur suchen, wenn ein Geraet ihn braucht
static void update_hub_need() {
  bool need = false;
  for (int i = 0; i < store_device_count(); i++)
    if (store_device(i).type != "IR") need = true;
  hub_set_needed(need);
}

static void tile_event(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  uint8_t id = (uint8_t)(uintptr_t)lv_event_get_user_data(e);

  if (code == LV_EVENT_SHORT_CLICKED) {
    currentId = id;
    save_current();
    ui_refresh_devices();
  } else if (code == LV_EVENT_LONG_PRESSED) {
    currentId = id;
    save_current();
    devui_open_settings(id);
  }
}

static void add_event(lv_event_t*) {
  uint8_t id = store_device_add({0, "Neues Geraet", "#16A085", "IR"});
  currentId = id;
  save_current();
  devui_open_settings(id);
}

void ui_refresh_devices() {
  lv_obj_clean(strip);
  update_hub_need();

  if (store_device_index(currentId) < 0 && store_device_count() > 0) {
    currentId = store_device(0).id;
  }

  lv_obj_t* selected = nullptr;
  for (int i = 0; i < store_device_count(); i++) {
    Device d = store_device(i);
    lv_obj_t* t = lv_btn_create(strip);
    lv_obj_set_size(t, 96, 42);
    lv_obj_set_style_bg_color(t, lv_color_hex(store_color(d.color)), 0);
    lv_obj_set_style_radius(t, 10, 0);
    lv_obj_set_style_shadow_width(t, 0, 0);
    if (d.id == currentId) {
      lv_obj_set_style_border_width(t, 3, 0);
      lv_obj_set_style_border_color(t, lv_color_white(), 0);
      selected = t;
    } else {
      lv_obj_set_style_bg_opa(t, LV_OPA_60, 0);
    }
    lv_obj_add_event_cb(t, tile_event, LV_EVENT_ALL, (void*)(uintptr_t)d.id);

    lv_obj_t* l = lv_label_create(t);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_width(l, 84);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, d.name.c_str());
    lv_obj_center(l);
  }

  // "+" fuer ein neues Geraet
  lv_obj_t* plus = lv_btn_create(strip);
  lv_obj_set_size(plus, 42, 42);
  lv_obj_set_style_bg_color(plus, COL_BTN, 0);
  lv_obj_set_style_radius(plus, 10, 0);
  lv_obj_add_event_cb(plus, add_event, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* pl = lv_label_create(plus);
  lv_label_set_text(pl, LV_SYMBOL_PLUS);
  lv_obj_center(pl);

  if (selected) lv_obj_scroll_to_view(selected, LV_ANIM_OFF);
}

static void learn_event(lv_event_t*) {
  if (store_device_index(currentId) >= 0) devui_open_learn(currentId);
}

static void games_event(lv_event_t*) { games_open(); }

// ------------------------------------------------------------
void ui_show_main() {
  ui_refresh_devices();
  lv_scr_load(scrMain);
}

void ui_begin() {
  Preferences p;
  p.begin("freemote35", true);
  currentId = p.getUChar("device", 1);
  p.end();

  scrMain = lv_scr_act();
  lv_obj_t* scr = scrMain;
  lv_obj_set_style_bg_color(scr, COL_BG, 0);
  lv_obj_set_style_text_color(scr, lv_color_white(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // --- Statuszeile ---
  lblTime = lv_label_create(scr);
  lv_obj_set_style_text_font(lblTime, &lv_font_montserrat_20, 0);
  lv_obj_align(lblTime, LV_ALIGN_TOP_LEFT, 10, 9);
  lv_label_set_text(lblTime, "--:--");

  lblHub = lv_label_create(scr);
  lv_obj_align(lblHub, LV_ALIGN_TOP_RIGHT, -126, 11);
  lv_label_set_text(lblHub, "");

  // WLAN-Symbol: antippen oeffnet die WLAN-Einrichtung
  lv_obj_t* wifiBtn = lv_btn_create(scr);
  lv_obj_set_size(wifiBtn, 48, 34);
  lv_obj_align(wifiBtn, LV_ALIGN_TOP_RIGHT, -8, 4);
  lv_obj_set_style_bg_color(wifiBtn, COL_BTN, 0);
  lv_obj_set_style_shadow_width(wifiBtn, 0, 0);
  lv_obj_add_event_cb(wifiBtn, [](lv_event_t*) { wifisetup_open(); },
                      LV_EVENT_CLICKED, nullptr);
  lblWifi = lv_label_create(wifiBtn);
  lv_obj_center(lblWifi);

  // Web-Kachel: Webinterface ein/aus (Spiele hochladen, Codes sichern)
  lv_obj_t* webBtn = lv_btn_create(scr);
  lv_obj_set_size(webBtn, 58, 34);
  lv_obj_align(webBtn, LV_ALIGN_TOP_RIGHT, -62, 4);
  lv_obj_set_style_bg_color(webBtn, COL_BTN, 0);
  lv_obj_set_style_shadow_width(webBtn, 0, 0);
  lv_obj_add_event_cb(webBtn, [](lv_event_t*) { webui_open(); }, LV_EVENT_CLICKED, nullptr);
  lblWeb = lv_label_create(webBtn);
  lv_label_set_text(lblWeb, "WEB");
  lv_obj_center(lblWeb);

  // --- Geraete-Kacheln (waagerecht wischbar) ---
  strip = lv_obj_create(scr);
  lv_obj_set_pos(strip, 4, 42);
  lv_obj_set_size(strip, 312, 52);
  lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(strip, 0, 0);
  lv_obj_set_style_pad_all(strip, 4, 0);
  lv_obj_set_style_pad_column(strip, 6, 0);
  lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
  lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_OFF);

  // --- Power, Anlernen, Mute ---
  make_btn(scr, 8, 98, 96, 40, LV_SYMBOL_POWER, CMD_POWER, COL_POWER);
  make_action(scr, 112, 98, 96, 40, LV_SYMBOL_EDIT " Lernen", lv_color_hex(0x16A085), learn_event);
  make_btn(scr, 216, 98, 96, 40, LV_SYMBOL_MUTE, CMD_MUTE, COL_BTN);

  // --- Lautstaerke links, Kanal rechts ---
  make_btn(scr, 8, 146, 66, 76, "VOL\n" LV_SYMBOL_PLUS, CMD_VOL_UP, COL_BTN, true);
  make_btn(scr, 8, 228, 66, 76, "VOL\n" LV_SYMBOL_MINUS, CMD_VOL_DOWN, COL_BTN, true);
  make_btn(scr, 246, 146, 66, 76, "CH\n" LV_SYMBOL_PLUS, CMD_NEXT, COL_BTN, true);
  make_btn(scr, 246, 228, 66, 76, "CH\n" LV_SYMBOL_MINUS, CMD_PREV, COL_BTN, true);

  // --- Steuerkreuz mit OK (Mitte) ---
  make_btn(scr, 134, 146, 52, 52, LV_SYMBOL_UP, CMD_UP, COL_BTN, true);
  make_btn(scr, 82, 200, 50, 52, LV_SYMBOL_LEFT, CMD_LEFT, COL_BTN, true);
  make_btn(scr, 134, 200, 52, 52, "OK", CMD_OK, COL_OK);
  make_btn(scr, 188, 200, 50, 52, LV_SYMBOL_RIGHT, CMD_RIGHT, COL_BTN, true);
  make_btn(scr, 134, 254, 52, 52, LV_SYMBOL_DOWN, CMD_DOWN, COL_BTN, true);

  // --- Zurueck / Home ---
  make_btn(scr, 8, 314, 148, 46, LV_SYMBOL_LEFT " Zurueck", CMD_BACK, COL_BTN);
  make_btn(scr, 164, 314, 148, 46, LV_SYMBOL_HOME " Home", CMD_HOME, COL_BTN);

  // --- Apps-Reihe + Spiele ---
  make_btn(scr, 8, 368, 72, 46, "Menue", CMD_APPS, COL_BTN);
  make_btn(scr, 84, 368, 72, 46, "Netflix", CMD_NETFLIX, lv_color_hex(0x8E1B1B));
  make_btn(scr, 160, 368, 72, 46, "Prime", CMD_PRIME, lv_color_hex(0x1B4F8E));
  make_action(scr, 236, 368, 76, 46, LV_SYMBOL_PLAY " Spiele", lv_color_hex(0x5B2C6F), games_event);

  // --- Letzter Befehl ---
  lblLast = lv_label_create(scr);
  lv_obj_set_style_text_font(lblLast, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblLast, lv_color_hex(0x9AA5B1), 0);
  lv_obj_align(lblLast, LV_ALIGN_BOTTOM_MID, 0, -20);
  lv_label_set_text(lblLast, "Bereit - Kachel lange druecken = bearbeiten");

  ui_refresh_devices();
  ui_update_status();
}

void ui_update_status() {
  lv_label_set_text(lblTime, hub_time());

  lv_label_set_text(lblWifi, LV_SYMBOL_WIFI);
  lv_obj_set_style_text_color(lblWifi,
      hub_wifi_ok() ? lv_color_hex(0x2ECC71) : lv_color_hex(0x7F8C8D), 0);

  lv_obj_set_style_text_color(lblWeb,
      web_active() ? lv_color_hex(0x2ECC71) : lv_color_hex(0x9AA5B1), 0);

  // Hinweis, wenn das WLAN laenger nicht klappt (z. B. neues Passwort)
  static bool hintShown = false;
  if (!hub_wifi_ok() && millis() > 20000 && !hintShown) {
    lv_label_set_text(lblLast, "Kein WLAN - oben auf " LV_SYMBOL_WIFI " tippen");
    hintShown = true;
  } else if (hub_wifi_ok()) {
    hintShown = false;
  }

  // Hub-Anzeige nur, wenn ein Geraet den Hub braucht
  if (!hub_needed()) {
    lv_label_set_text(lblHub, "");
  } else {
    lv_label_set_text(lblHub, hub_found() ? "Hub " LV_SYMBOL_OK : "Hub ?");
    lv_obj_set_style_text_color(lblHub,
        hub_found() ? lv_color_hex(0x2ECC71) : lv_color_hex(0xE67E22), 0);
  }
}
