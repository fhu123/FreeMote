#include "web_ui.h"

#include <lvgl.h>

#include "hub_link.h"
#include "sdcard.h"
#include "ui.h"
#include "web.h"

static lv_obj_t* scr     = nullptr;
static lv_obj_t* sw      = nullptr;
static lv_obj_t* lblUrl  = nullptr;
static lv_obj_t* lblHint = nullptr;
static lv_obj_t* qr      = nullptr;

static void refresh() {
  if (web_active()) {
    lv_obj_add_state(sw, LV_STATE_CHECKED);
    String url = web_url();
    lv_label_set_text_fmt(lblUrl, "%s\nhttp://freemote.local/", url.c_str());
    lv_qrcode_update(qr, url.c_str(), url.length());
    lv_obj_clear_flag(qr, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(lblHint,
        "Mit dem Handy scannen oder die Adresse\n"
        "im Browser oeffnen (gleiches WLAN).\n\n"
        "Danach wieder ausschalten - spart\nAkku und Speicher.");
  } else {
    lv_obj_clear_state(sw, LV_STATE_CHECKED);
    lv_label_set_text(lblUrl, "Aus");
    lv_obj_add_flag(qr, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(lblHint,
        "Einschalten, dann kannst du im Browser:\n"
        "- Spiele auf die SD-Karte laden\n"
        "- Geraete und Codes sichern\n"
        "- Codes vom Hub oder Vorlagen importieren");
  }
}

static void switch_event(lv_event_t*) {
  if (lv_obj_has_state(sw, LV_STATE_CHECKED)) {
    sd_mount();   // damit Uploads und Backups gleich klappen
    if (!web_start()) {
      lv_obj_clear_state(sw, LV_STATE_CHECKED);
      lv_label_set_text(lblUrl, "Kein WLAN - erst WLAN einrichten");
      return;
    }
  } else {
    web_stop();
  }
  refresh();
  ui_update_status();
}

static void build() {
  scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x101418), 0);
  lv_obj_set_style_text_color(scr, lv_color_white(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* back = lv_btn_create(scr);
  lv_obj_set_pos(back, 8, 6);
  lv_obj_set_size(back, 90, 36);
  lv_obj_set_style_bg_color(back, lv_color_hex(0x2A3038), 0);
  lv_obj_add_event_cb(back, [](lv_event_t*) { ui_show_main(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* bl = lv_label_create(back);
  lv_label_set_text(bl, LV_SYMBOL_LEFT " Zurueck");
  lv_obj_center(bl);

  lv_obj_t* title = lv_label_create(scr);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
  lv_label_set_text(title, "Webinterface");
  lv_obj_align(title, LV_ALIGN_TOP_RIGHT, -12, 12);

  lv_obj_t* l = lv_label_create(scr);
  lv_label_set_text(l, "Webserver");
  lv_obj_set_pos(l, 16, 64);

  sw = lv_switch_create(scr);
  lv_obj_set_size(sw, 70, 36);
  lv_obj_set_pos(sw, 234, 56);
  lv_obj_add_event_cb(sw, switch_event, LV_EVENT_VALUE_CHANGED, nullptr);

  lblUrl = lv_label_create(scr);
  lv_obj_set_width(lblUrl, 304);
  lv_obj_set_style_text_align(lblUrl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_font(lblUrl, &lv_font_montserrat_16, 0);
  lv_obj_set_pos(lblUrl, 8, 104);

  qr = lv_qrcode_create(scr, 180, lv_color_black(), lv_color_white());
  lv_obj_set_style_border_color(qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(qr, 8, 0);
  lv_obj_align(qr, LV_ALIGN_TOP_MID, 0, 152);

  lblHint = lv_label_create(scr);
  lv_obj_set_width(lblHint, 304);
  lv_obj_set_style_text_font(lblHint, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblHint, lv_color_hex(0x9AA5B1), 0);
  lv_obj_set_pos(lblHint, 8, 352);
}

void webui_open() {
  if (!scr) build();
  refresh();
  lv_scr_load(scr);
}
