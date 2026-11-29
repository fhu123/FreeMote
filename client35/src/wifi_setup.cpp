#include "wifi_setup.h"

#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>

#include "hub_link.h"

// ------------------------------------------------------------
// Zwei Bildschirme:
//   1) Liste der gefundenen WLANs  (scrList)
//   2) Passwort-Eingabe mit Tastatur (scrPass)
// ------------------------------------------------------------
static lv_obj_t* scrList   = nullptr;
static lv_obj_t* scrPass   = nullptr;
static lv_obj_t* scrReturn = nullptr;   // Fernbedienungs-Bildschirm

static lv_obj_t* list      = nullptr;
static lv_obj_t* lblList   = nullptr;
static lv_obj_t* lblPassTitle = nullptr;
static lv_obj_t* taPass    = nullptr;
static lv_obj_t* kb        = nullptr;
static lv_obj_t* lblPass   = nullptr;

static lv_timer_t* scanTimer    = nullptr;
static lv_timer_t* connectTimer = nullptr;

static constexpr int MAX_NETS = 20;
static String  netSsid[MAX_NETS];
static bool    netOpen[MAX_NETS];
static int     netCount = 0;
static int     chosen   = -1;
static uint32_t connectStart = 0;
static bool    active = false;

static constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;

#define COL_BG  lv_color_hex(0x101418)
#define COL_BTN lv_color_hex(0x2A3038)

// ------------------------------------------------------------
static void close_setup() {
  if (scanTimer)    { lv_timer_del(scanTimer);    scanTimer = nullptr; }
  if (connectTimer) { lv_timer_del(connectTimer); connectTimer = nullptr; }
  WiFi.scanDelete();
  active = false;
  if (scrReturn) lv_scr_load(scrReturn);
}

static const char* signal_text(int rssi) {
  if (rssi > -55) return "****";
  if (rssi > -67) return "***";
  if (rssi > -78) return "**";
  return "*";
}

// --- Scan ---------------------------------------------------
static void net_clicked(lv_event_t* e);

static void scan_poll(lv_timer_t*) {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;

  lv_timer_del(scanTimer);
  scanTimer = nullptr;
  lv_obj_clean(list);
  netCount = 0;

  if (n <= 0) {
    lv_label_set_text(lblList, "Kein WLAN gefunden. \"Neu suchen\" antippen.");
    WiFi.scanDelete();
    return;
  }

  // Nach Signalstaerke sortieren (staerkstes zuerst)
  int idx[64];
  int total = min(n, 64);
  for (int i = 0; i < total; i++) idx[i] = i;
  for (int i = 0; i < total; i++)
    for (int j = i + 1; j < total; j++)
      if (WiFi.RSSI(idx[j]) > WiFi.RSSI(idx[i])) { int t = idx[i]; idx[i] = idx[j]; idx[j] = t; }

  for (int k = 0; k < total && netCount < MAX_NETS; k++) {
    int i = idx[k];
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;             // verstecktes Netz
    bool dup = false;
    for (int d = 0; d < netCount; d++) if (netSsid[d] == ssid) { dup = true; break; }
    if (dup) continue;                        // gleiches Netz, mehrere Router

    netSsid[netCount] = ssid;
    netOpen[netCount] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);

    String text = ssid + "   " + signal_text(WiFi.RSSI(i));
    lv_obj_t* b = lv_list_add_btn(list, netOpen[netCount] ? LV_SYMBOL_WIFI : LV_SYMBOL_EYE_CLOSE,
                                  text.c_str());
    lv_obj_add_event_cb(b, net_clicked, LV_EVENT_CLICKED, (void*)(intptr_t)netCount);
    netCount++;
  }
  WiFi.scanDelete();

  String cur = hub_wifi_ssid();
  if (cur.isEmpty()) lv_label_set_text(lblList, "Waehle dein WLAN:");
  else lv_label_set_text_fmt(lblList, "Aktuell: %s", cur.c_str());
}

static void start_scan() {
  lv_obj_clean(list);
  lv_label_set_text(lblList, "Suche WLANs ...");
  WiFi.disconnect();                 // waehrend Verbindungsversuchen klappt Scan nicht
  WiFi.scanNetworks(true /* im Hintergrund */);
  if (!scanTimer) scanTimer = lv_timer_create(scan_poll, 300, nullptr);
}

static void rescan_event(lv_event_t*) { start_scan(); }

static void cancel_event(lv_event_t*) {
  hub_wifi_restore();
  close_setup();
}

// --- Verbinden ------------------------------------------------
static void connect_poll(lv_timer_t*) {
  wl_status_t st = WiFi.status();

  if (st == WL_CONNECTED) {
    lv_timer_del(connectTimer);
    connectTimer = nullptr;
    hub_wifi_save(netSsid[chosen].c_str(), lv_textarea_get_text(taPass));
    lv_label_set_text_fmt(lblPass, LV_SYMBOL_OK " Verbunden! IP %s",
                          WiFi.localIP().toString().c_str());
    lv_timer_t* t = lv_timer_create([](lv_timer_t* tt) { close_setup(); }, 1500, nullptr);
    lv_timer_set_repeat_count(t, 1);
    return;
  }

  bool failed = (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL);
  if (failed || millis() - connectStart > CONNECT_TIMEOUT_MS) {
    lv_timer_del(connectTimer);
    connectTimer = nullptr;
    WiFi.disconnect();
    lv_label_set_text(lblPass, LV_SYMBOL_WARNING " Klappt nicht. Passwort pruefen\nund nochmal OK druecken.");
    lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
  }
}

static void do_connect() {
  if (chosen < 0 || connectTimer) return;
  const char* pass = netOpen[chosen] ? "" : lv_textarea_get_text(taPass);
  if (!netOpen[chosen] && strlen(pass) < 8) {
    lv_label_set_text(lblPass, "WLAN-Passwoerter haben mind. 8 Zeichen.");
    return;
  }
  lv_label_set_text_fmt(lblPass, "Verbinde mit %s ...", netSsid[chosen].c_str());
  hub_wifi_try(netSsid[chosen].c_str(), pass);
  connectStart = millis();
  connectTimer = lv_timer_create(connect_poll, 250, nullptr);
}

static void kb_event(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_READY) do_connect();          // Haken-Taste
  else if (code == LV_EVENT_CANCEL) {                // Tastatur-Symbol
    if (connectTimer) { lv_timer_del(connectTimer); connectTimer = nullptr; }
    lv_scr_load(scrList);
    start_scan();
  }
}

static void show_event(lv_event_t* e) {
  lv_obj_t* cb = lv_event_get_target(e);
  lv_textarea_set_password_mode(taPass, !lv_obj_has_state(cb, LV_STATE_CHECKED));
}

static void back_to_list_event(lv_event_t*) {
  if (connectTimer) { lv_timer_del(connectTimer); connectTimer = nullptr; }
  lv_scr_load(scrList);
  start_scan();
}

static void net_clicked(lv_event_t* e) {
  chosen = (int)(intptr_t)lv_event_get_user_data(e);
  if (scanTimer) { lv_timer_del(scanTimer); scanTimer = nullptr; }

  lv_label_set_text_fmt(lblPassTitle, "%s", netSsid[chosen].c_str());
  lv_textarea_set_text(taPass, "");
  lv_label_set_text(lblPass, "");
  lv_scr_load(scrPass);

  if (netOpen[chosen]) {   // offenes Netz: kein Passwort noetig
    lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    do_connect();
  } else {
    lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(lblPass, "Passwort eingeben, dann " LV_SYMBOL_OK " druecken.");
  }
}

// --- Aufbau ---------------------------------------------------
static lv_obj_t* small_btn(lv_obj_t* parent, int x, int y, int w, const char* text,
                           lv_event_cb_t cb) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, 38);
  lv_obj_set_style_bg_color(b, COL_BTN, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

static lv_obj_t* new_screen() {
  lv_obj_t* s = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(s, COL_BG, 0);
  lv_obj_set_style_text_color(s, lv_color_white(), 0);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  return s;
}

static void build() {
  // ---- Liste ----
  scrList = new_screen();
  lv_obj_t* t = lv_label_create(scrList);
  lv_obj_set_style_text_font(t, &lv_font_montserrat_20, 0);
  lv_label_set_text(t, LV_SYMBOL_WIFI " WLAN einrichten");
  lv_obj_set_pos(t, 10, 12);

  small_btn(scrList, 8, 46, 148, LV_SYMBOL_REFRESH " Neu suchen", rescan_event);
  small_btn(scrList, 164, 46, 148, LV_SYMBOL_CLOSE " Abbrechen", cancel_event);

  lblList = lv_label_create(scrList);
  lv_obj_set_width(lblList, 300);
  lv_obj_set_pos(lblList, 10, 94);

  list = lv_list_create(scrList);
  lv_obj_set_pos(list, 8, 120);
  lv_obj_set_size(list, 304, 352);

  // ---- Passwort ----
  scrPass = new_screen();
  small_btn(scrPass, 8, 6, 100, LV_SYMBOL_LEFT " Liste", back_to_list_event);

  lblPassTitle = lv_label_create(scrPass);
  lv_obj_set_style_text_font(lblPassTitle, &lv_font_montserrat_20, 0);
  lv_label_set_long_mode(lblPassTitle, LV_LABEL_LONG_DOT);
  lv_obj_set_width(lblPassTitle, 196);
  lv_obj_set_pos(lblPassTitle, 116, 14);

  taPass = lv_textarea_create(scrPass);
  lv_textarea_set_one_line(taPass, true);
  lv_textarea_set_password_mode(taPass, true);
  lv_textarea_set_max_length(taPass, 63);
  lv_textarea_set_placeholder_text(taPass, "Passwort");
  lv_obj_set_pos(taPass, 8, 54);
  lv_obj_set_width(taPass, 304);

  lv_obj_t* cb = lv_checkbox_create(scrPass);
  lv_checkbox_set_text(cb, "Passwort anzeigen");
  lv_obj_set_pos(cb, 10, 108);
  lv_obj_add_event_cb(cb, show_event, LV_EVENT_VALUE_CHANGED, nullptr);

  lblPass = lv_label_create(scrPass);
  lv_obj_set_width(lblPass, 300);
  lv_obj_set_style_text_font(lblPass, &lv_font_montserrat_14, 0);
  lv_obj_set_pos(lblPass, 10, 146);

  kb = lv_keyboard_create(scrPass);
  lv_obj_set_size(kb, 320, 250);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_keyboard_set_textarea(kb, taPass);
  lv_obj_add_event_cb(kb, kb_event, LV_EVENT_ALL, nullptr);
}

// ------------------------------------------------------------
void wifisetup_open() {
  if (!scrList) build();
  if (!active) scrReturn = lv_scr_act();
  active = true;
  lv_scr_load(scrList);
  start_scan();
}

bool wifisetup_active() { return active; }
