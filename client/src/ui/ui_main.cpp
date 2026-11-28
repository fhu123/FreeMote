// =========================================================
// ABSCHNITT 1: INCLUDES & GLOBALE VARIABLEN
// =========================================================
#include "ui_main.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

extern uint8_t  current_device_id;
extern uint8_t  current_device_protocol;
extern bool     hubFound;
extern bool     isScanningHub;

extern void startAutoDiscovery();
extern bool sendRemoteCommand(uint8_t deviceId, uint16_t command, uint8_t protocol);
extern void request_tile_sync();
extern void ui_reset_backlight_timer();

static lv_obj_t * settings_panel = NULL;
static lv_obj_t * scan_popup     = NULL;
static lv_obj_t * main_scr       = NULL;
static lv_obj_t * device_list    = NULL;
static lv_obj_t * control_scr    = NULL;
static lv_obj_t * ui_StatusDot   = NULL;
static lv_obj_t * ui_TimeLabel   = NULL;
static lv_obj_t * ui_BatteryLabel= NULL;
static lv_obj_t * sync_mbox      = NULL;
static lv_obj_t * active_list_btn= NULL;

void load_devices_from_fs(lv_obj_t * dummy);

// Gerätename für Control-Screen Titel
static char current_device_name[32] = "Remote";

typedef struct {
    int      id;
    int      protocol;
    uint32_t color_val;
    char     name[32];
} tile_data_t;


// =========================================================
// ABSCHNITT 2: BEFEHL SENDEN
// =========================================================
static void send_command_explicit(int dev_id, int cmd_id, int proto) {
    ui_reset_backlight_timer();
    if (!hubFound || isScanningHub) {
        Serial.println("[HUB] Kein Hub - starte Discovery...");
        startAutoDiscovery();
        ui_update_hub_status(false);
        return;
    }
    bool result = sendRemoteCommand((uint8_t)dev_id, (uint16_t)cmd_id, (uint8_t)proto);
    if (!result) {
        hubFound = false;
        ui_update_hub_status(false);
        Serial.println("[UDP] Fehler - Hub als offline markiert.");
    } else {
        Serial.printf("[UDP] Gesendet: Dev=%d Cmd=%d Proto=%d\n", dev_id, cmd_id, proto);
    }
}

void send_command_to_hub(int dev_id, int cmd_id) {
    send_command_explicit(dev_id, cmd_id, (int)current_device_protocol);
}


// =========================================================
// ABSCHNITT 3: CONTROL SCREEN (FireTV / HYBRID)
// =========================================================
//
//  [← BACK]        Gerätename         [HOME]
//  [  PRIME  ]                    [ NETFLIX ]
//  [  WAIPU  ]                    [  APPS   ]
//  [  VOL-   ]      [ MUTE ]       [  VOL+  ]
//
// CMD-Mapping:
//   BACK    = 999  → zurück zum Hauptmenü (kein UDP)
//   HOME    = 26   proto 2  (BLE via Hub)
//   PRIME   = 101  proto 2  (IR 0xE0E09768)
//   NETFLIX = 102  proto 2  (IR - einlernen)
//   WAIPU   = 103  proto 2  (IR - einlernen)
//   APPS    = 27   proto 2  (BLE via Hub)
//   VOL+    = 16   proto 2  (IR 0xE0E0E01F)
//   VOL-    = 17   proto 2  (IR 0xE0E0D02F)
//   MUTE    = 100  proto 2  (IR 0xE0E0F00F)
//
// UP/DOWN/LEFT/RIGHT/OK → Hardware PCF8575 (P1/P2/P3/P4/P5)
// =========================================================

static void control_btn_event_cb(lv_event_t * e) {
    ui_reset_backlight_timer();
    lv_obj_t * btn = lv_event_get_target(e);
    int cmd = (int)(uintptr_t)lv_obj_get_user_data(btn);
    if (cmd == 999) {
        lv_scr_load_anim(main_scr, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
    } else {
        send_command_to_hub(current_device_id, cmd);
    }
}

static lv_obj_t* make_btn(lv_obj_t* parent, const char* label,
                           int cmd, lv_align_t align, int x, int y,
                           int w, int h, uint32_t color) {
    lv_obj_t * btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_align(btn, align, x, y);
    lv_obj_set_user_data(btn, (void*)(uintptr_t)cmd);
    lv_obj_add_event_cb(btn, control_btn_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_bg_color(btn, lv_color_hex(color), 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_t * lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
    lv_obj_center(lbl);
    return btn;
}

void build_control_screen() {
    control_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(control_scr, lv_color_hex(0x0D0D0D), 0);
    lv_obj_clear_flag(control_scr, LV_OBJ_FLAG_SCROLLABLE);

    // ── Zeile 1: BACK | Gerätename | HOME ─────────────────
    lv_obj_t * back_btn = lv_btn_create(control_scr);
    lv_obj_set_size(back_btn, 50, 36);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 8, 8);
    lv_obj_set_user_data(back_btn, (void*)(uintptr_t)999);
    lv_obj_add_event_cb(back_btn, control_btn_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_bg_color(back_btn, lv_color_hex(0xFF3B30), 0);
    lv_obj_set_style_radius(back_btn, 8, 0);
    lv_obj_set_style_border_width(back_btn, 0, 0);
    lv_obj_t * back_lbl = lv_label_create(back_btn);
    lv_label_set_text(back_lbl, LV_SYMBOL_LEFT);
    lv_obj_center(back_lbl);

    lv_obj_t * title_lbl = lv_label_create(control_scr);
    lv_label_set_text(title_lbl, current_device_name);
    lv_obj_set_style_text_color(title_lbl, lv_color_hex(0xAAAAAA), 0);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(title_lbl, LV_ALIGN_TOP_MID, 0, 16);

    make_btn(control_scr, LV_SYMBOL_HOME " HOME", 26,
             LV_ALIGN_TOP_RIGHT, -8, 8, 90, 36, 0x1A73E8);

    // ── Zeile 2: App-Kacheln 2x2 ──────────────────────────
    make_btn(control_scr, "PRIME",   101, LV_ALIGN_TOP_LEFT,   8,  56, 108, 52, 0x00A8E0);
    make_btn(control_scr, "NETFLIX", 102, LV_ALIGN_TOP_RIGHT, -8,  56, 108, 52, 0xE50914);
    make_btn(control_scr, "WAIPU",   103, LV_ALIGN_TOP_LEFT,   8, 116, 108, 52, 0x6A0DAD);
    make_btn(control_scr, "APPS",     27, LV_ALIGN_TOP_RIGHT, -8, 116, 108, 52, 0x444444);

    // ── Zeile 3: VOL- | MUTE | VOL+ ───────────────────────
    make_btn(control_scr, "VOL-",          17, LV_ALIGN_TOP_LEFT,   8, 180,  68, 44, 0x333333);
    make_btn(control_scr, LV_SYMBOL_MUTE, 100, LV_ALIGN_TOP_MID,    0, 180,  68, 44, 0xFF9500);
    make_btn(control_scr, "VOL+",          16, LV_ALIGN_TOP_RIGHT, -8, 180,  68, 44, 0x333333);
}


// =========================================================
// ABSCHNITT 4: ALLGEMEINE UI-EVENTS
// =========================================================
static void close_settings_cb(lv_event_t * e) {
    (void)e;
    if (settings_panel != NULL) {
        lv_obj_del(settings_panel);
        settings_panel = NULL;
    }
}

static void home_btn_event_cb(lv_event_t * e) {
    (void)e;
    ui_reset_backlight_timer();
    close_settings_cb(NULL);
    if (scan_popup != NULL) { lv_obj_del(scan_popup); scan_popup = NULL; }
    if (device_list) lv_obj_scroll_to_y(device_list, 0, LV_ANIM_ON);
}

// Navigiert direkt zum Control-Screen (Footer-Mitte-Button)
static void source_btn_event_cb(lv_event_t * e) {
    (void)e;
    ui_reset_backlight_timer();
    lv_scr_load_anim(control_scr, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
}

static void games_btn_event_cb(lv_event_t * e) {
    (void)e;
    ui_reset_backlight_timer();
    lv_obj_t * mbox = lv_msgbox_create(NULL, "Retro Games",
        "NES Emulator-Modus ist in\nder Entwicklung!", NULL, true);
    lv_obj_center(mbox);
}


// =========================================================
// ABSCHNITT 5: FARB-HELFER
// =========================================================
static lv_color_t dim_color(uint32_t color_val) {
    uint8_t r = (uint8_t)(((color_val >> 16) & 0xFF) * 0.28f + 20);
    uint8_t g = (uint8_t)(((color_val >>  8) & 0xFF) * 0.28f + 20);
    uint8_t b = (uint8_t)(((color_val >>  0) & 0xFF) * 0.28f + 20);
    return lv_color_make(r, g, b);
}

// =========================================================
// ABSCHNITT 6: GERÄTE-LISTE ITEM EVENT + EINSCHALTLOGIK
// =========================================================
static void device_list_btn_cb(lv_event_t * e) {
    ui_reset_backlight_timer();
    lv_obj_t *    btn   = lv_event_get_target(e);
    tile_data_t * tdata = (tile_data_t *)lv_obj_get_user_data(btn);
    if (!tdata) return;

    // Aktiven Button hervorheben
    if (active_list_btn && active_list_btn != btn) {
        tile_data_t * old = (tile_data_t *)lv_obj_get_user_data(active_list_btn);
        if (old) lv_obj_set_style_bg_color(active_list_btn, dim_color(old->color_val), 0);
    }
    lv_obj_set_style_bg_color(btn, lv_color_hex(tdata->color_val), 0);
    active_list_btn = btn;

    current_device_id       = (uint8_t)tdata->id;
    current_device_protocol = (uint8_t)tdata->protocol;
    strncpy(current_device_name, tdata->name, sizeof(current_device_name) - 1);
    current_device_name[sizeof(current_device_name) - 1] = '\0';

    Serial.printf("[UI] Geraet: %s Dev=%d Proto=%d\n",
                  current_device_name, current_device_id, current_device_protocol);

    if (!hubFound || isScanningHub) {
        startAutoDiscovery();
        ui_update_hub_status(false);
        return;
    }

    if (tdata->protocol == 0) {
        // ── IR (z.B. Samsung TV, Vulkkano) ───────────────
        // Einschalten, KEIN Control-Screen
        send_command_explicit(tdata->id, 20, 0);
        Serial.println("[IR] Power cmd=20 gesendet.");

    } else if (tdata->protocol == 1) {
        // ── BLE (z.B. eigene BLE-Geräte) ─────────────────
        // Einschalten, KEIN Control-Screen
        send_command_explicit(tdata->id, 26, 1);
        Serial.println("[BLE] HOME gesendet.");

    } else if (tdata->protocol == 2) {
        // ── HYBRID (FireTV) → Control-Screen öffnen ──────
        send_command_explicit(tdata->id, 20, 0);
        Serial.println("[HYBRID] IR cmd=20 -> FireTV wecken -> Control-Screen");
        lv_timer_t * t = lv_timer_create([](lv_timer_t * tmr) {
            lv_scr_load_anim(control_scr, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
            lv_timer_del(tmr);
        }, 4000, NULL);
        lv_timer_set_repeat_count(t, 1);
    }
}
// =========================================================
// ABSCHNITT 7: SYNC & EINSTELLUNGEN
// =========================================================
static void sync_hub_event_cb(lv_event_t * e) {
    (void)e;
    if (!hubFound || isScanningHub) {
        lv_obj_t * err = lv_msgbox_create(NULL, "Fehler",
            "Kein Hub verbunden!\nBitte zuerst suchen.", NULL, true);
        lv_obj_center(err);
        return;
    }
    if (sync_mbox != NULL) { lv_msgbox_close(sync_mbox); sync_mbox = NULL; }
    sync_mbox = lv_msgbox_create(NULL, "Synchronisiere",
        "Fordere Kacheln an...\nBitte warten.", NULL, false);
    lv_obj_center(sync_mbox);
    request_tile_sync();
}

void ui_sync_completed_action(void) {
    if (sync_mbox != NULL) { lv_msgbox_close(sync_mbox); sync_mbox = NULL; }
    lv_obj_t * ok = lv_msgbox_create(NULL, "Erfolg",
        "Kacheln erfolgreich\nsynchronisiert!", NULL, true);
    lv_obj_center(ok);
    load_devices_from_fs(NULL);
}

static void rediscover_hub_event_cb(lv_event_t * e) {
    (void)e;
    close_settings_cb(NULL);
    lv_obj_t * mbox = lv_msgbox_create(NULL, "Hub-Suche",
        "UDP-Hub-Pruefung startet...", NULL, false);
    lv_obj_center(mbox);
    lv_timer_handler();
    startAutoDiscovery();
    lv_msgbox_close(mbox);
    lv_obj_t * result = lv_msgbox_create(NULL,
        hubFound ? "Erfolg" : "Fehler",
        hubFound ? "Hub gefunden und gespeichert." : "Kein Hub gefunden.",
        NULL, true);
    lv_obj_center(result);
}

static void settings_btn_event_cb(lv_event_t * e) {
    (void)e;
    if (settings_panel != NULL) return; // bereits offen
    settings_panel = lv_obj_create(lv_scr_act());
    lv_obj_set_size(settings_panel, 220, 260);
    lv_obj_align(settings_panel, LV_ALIGN_TOP_MID, 0, 35);
    lv_obj_set_style_bg_color(settings_panel, lv_color_hex(0x1C1C1E), 0);
    lv_obj_set_style_border_color(settings_panel, lv_color_hex(0x333333), 0);
    lv_obj_clear_flag(settings_panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t * close_btn = lv_btn_create(settings_panel);
    lv_obj_set_size(close_btn, 30, 30);
    lv_obj_align(close_btn, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(close_btn, lv_color_hex(0xFF3B30), 0);
    lv_obj_add_event_cb(close_btn, close_settings_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t * close_lbl = lv_label_create(close_btn);
    lv_label_set_text(close_lbl, LV_SYMBOL_CLOSE);
    lv_obj_center(close_lbl);

    lv_obj_t * title = lv_label_create(settings_panel);
    lv_label_set_text(title, "Einstellungen");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 5);

    lv_obj_t * list = lv_list_create(settings_panel);
    lv_obj_set_size(list, 190, 180);
    lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x2C2C2E), 0);

    lv_obj_t * b_sync = lv_list_add_btn(list, LV_SYMBOL_DOWNLOAD, " Hub Sync");
    lv_obj_add_event_cb(b_sync, sync_hub_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t * b_find = lv_list_add_btn(list, LV_SYMBOL_REFRESH, " Hub neu suchen");
    lv_obj_add_event_cb(b_find, rediscover_hub_event_cb, LV_EVENT_CLICKED, NULL);
}


// =========================================================
// ABSCHNITT 8: STATUSLEISTE
// =========================================================
void ui_create_statusbar(lv_obj_t * parent) {
    lv_obj_t * bar = lv_obj_create(parent);
    lv_obj_set_size(bar, 240, 30);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(bar, 0, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    ui_StatusDot = lv_obj_create(bar);
    lv_obj_set_size(ui_StatusDot, 12, 12);
    lv_obj_align(ui_StatusDot, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_radius(ui_StatusDot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui_StatusDot, lv_color_hex(0xFF0000), 0);
    lv_obj_set_style_border_width(ui_StatusDot, 0, 0);

    ui_TimeLabel = lv_label_create(bar);
    lv_label_set_text(ui_TimeLabel, "--:--");
    lv_obj_set_style_text_color(ui_TimeLabel, lv_color_white(), 0);
    lv_obj_align(ui_TimeLabel, LV_ALIGN_CENTER, 0, 0);

    ui_BatteryLabel = lv_label_create(bar);
    lv_label_set_text(ui_BatteryLabel, LV_SYMBOL_BATTERY_FULL " 100%");
    lv_obj_set_style_text_color(ui_BatteryLabel, lv_color_white(), 0);
    lv_obj_align(ui_BatteryLabel, LV_ALIGN_RIGHT_MID, -5, 0);
}

void ui_update_hub_status(bool success) {
    if (!ui_StatusDot) return;
    lv_obj_set_style_bg_color(ui_StatusDot,
        success ? lv_color_hex(0x00FF00) : lv_color_hex(0xFF0000), 0);
}

void ui_update_time(const char * time_str) {
    if (ui_TimeLabel) lv_label_set_text(ui_TimeLabel, time_str);
}

void ui_update_battery(int percent) {
    if (ui_BatteryLabel) {
        char s[20];
        sprintf(s, LV_SYMBOL_BATTERY_FULL " %d%%", percent);
        lv_label_set_text(ui_BatteryLabel, s);
    }
}


// =========================================================
// ABSCHNITT 9: GERÄTE-JSON LADEN
// =========================================================
void load_devices_from_fs(lv_obj_t * dummy) {
    (void)dummy;
    if (device_list) lv_obj_clean(device_list);
    active_list_btn = NULL;

    if (!LittleFS.exists("/devices.json")) {
        if (device_list) {
            lv_obj_t * lbl = lv_label_create(device_list);
            lv_label_set_text(lbl,
                "FreeMote Setup\n\nKlicke unten rechts\nauf das Zahnrad.");
            lv_obj_set_style_text_color(lbl, lv_color_hex(0x888888), 0);
            lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_center(lbl);
        }
        return;
    }

    File file = LittleFS.open("/devices.json", "r");
    String jsonStr = file.readString();
    file.close();

    JsonDocument doc;
    if (deserializeJson(doc, jsonStr)) return;

    for (JsonObject obj : doc.as<JsonArray>()) {
        const char* color_str = obj["color"] | "0066cc";
        const char* name      = obj["name"]  | "Geraet";
        int         dev_id    = obj["id"]    | 0;

        String cs = String(color_str);
        cs.replace("#", ""); cs.replace("0x", "");
        uint32_t color_val = (uint32_t)strtoul(cs.c_str(), NULL, 16);
        if (color_val == 0 && cs != "000000") color_val = 0x0066cc;

        int protocol = 0;
        if (obj["type"].is<const char*>()) {
            const char* t = obj["type"];
            if      (strcmp(t, "BLE")    == 0) protocol = 1;
            else if (strcmp(t, "HYBRID") == 0) protocol = 2;
        }

        Serial.printf("[FS] %s ID=%d Proto=%d\n", name, dev_id, protocol);

        lv_obj_t * item = lv_obj_create(device_list);
        lv_obj_set_size(item, 220, 48);
        lv_obj_set_style_bg_color(item, dim_color(color_val), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(item, 0, 0);
        lv_obj_set_style_radius(item, 10, 0);
        lv_obj_set_style_pad_all(item, 0, 0);
        lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t * bar2 = lv_obj_create(item);
        lv_obj_set_size(bar2, 8, 48);
        lv_obj_align(bar2, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_bg_color(bar2, lv_color_hex(color_val), 0);
        lv_obj_set_style_bg_opa(bar2, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bar2, 0, 0);
        lv_obj_set_style_radius(bar2, 0, 0);

        const char* proto_icon =
            (protocol == 1) ? LV_SYMBOL_BLUETOOTH :
            (protocol == 2) ? LV_SYMBOL_WIFI :
                              LV_SYMBOL_IMAGE;

        lv_obj_t * ico = lv_label_create(item);
        lv_label_set_text(ico, proto_icon);
        lv_obj_set_style_text_color(ico, lv_color_hex(0xAAAAAA), 0);
        lv_obj_align(ico, LV_ALIGN_LEFT_MID, 16, 0);

        lv_obj_t * name_lbl = lv_label_create(item);
        lv_label_set_text(name_lbl, name);
        lv_obj_set_style_text_color(name_lbl, lv_color_white(), 0);
        lv_label_set_long_mode(name_lbl, LV_LABEL_LONG_CLIP);
        lv_obj_set_width(name_lbl, 140);
        lv_obj_align(name_lbl, LV_ALIGN_LEFT_MID, 38, 0);

        lv_obj_t * arrow = lv_label_create(item);
        lv_label_set_text(arrow, LV_SYMBOL_RIGHT);
        lv_obj_set_style_text_color(arrow, lv_color_hex(0x555555), 0);
        lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -8, 0);

        tile_data_t * tdata = (tile_data_t *)malloc(sizeof(tile_data_t));
        tdata->id        = dev_id;
        tdata->protocol  = protocol;
        tdata->color_val = color_val;
        strncpy(tdata->name, name, sizeof(tdata->name) - 1);
        tdata->name[sizeof(tdata->name) - 1] = '\0';
        lv_obj_set_user_data(item, tdata);

        lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(item, device_list_btn_cb, LV_EVENT_CLICKED, NULL);
    }
}


// =========================================================
// ABSCHNITT 10: HAUPT-INITIALISIERUNG
// =========================================================
void ui_init(void) {
    main_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(main_scr, lv_color_hex(0x0A0A0A), 0);
    lv_scr_load(main_scr);

    ui_create_statusbar(main_scr);

    device_list = lv_obj_create(main_scr);
    lv_obj_set_size(device_list, 240, 235);
    lv_obj_align(device_list, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_set_style_bg_opa(device_list, 0, 0);
    lv_obj_set_style_border_width(device_list, 0, 0);
    lv_obj_set_style_pad_row(device_list, 6, 0);
    lv_obj_set_style_pad_top(device_list, 4, 0);
    lv_obj_set_style_pad_left(device_list, 10, 0);
    lv_obj_set_style_pad_right(device_list, 10, 0);
    lv_obj_set_flex_flow(device_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(device_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(device_list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(device_list, lv_color_hex(0x333333), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(device_list, LV_OPA_50, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(device_list, 3, LV_PART_SCROLLBAR);

    load_devices_from_fs(NULL);

    // ── Footer ────────────────────────────────────────────
    lv_obj_t * footer = lv_obj_create(main_scr);
    lv_obj_set_size(footer, 240, 45);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(footer, lv_color_hex(0x111111), 0);
    lv_obj_set_style_bg_opa(footer, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(footer, 0, 0);
    lv_obj_clear_flag(footer, LV_OBJ_FLAG_SCROLLABLE);

    auto make_footer_btn = [&](const char* lbl, lv_event_cb_t cb,
                               lv_align_t align, int ox) {
        lv_obj_t * b = lv_btn_create(footer);
        lv_obj_set_size(b, 50, 40);
        lv_obj_align(b, align, ox, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x333333), 0);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t * l = lv_label_create(b);
        lv_label_set_text(l, lbl);
        lv_obj_center(l);
    };

    make_footer_btn(LV_SYMBOL_HOME,     home_btn_event_cb,     LV_ALIGN_LEFT_MID,   5);
    make_footer_btn(LV_SYMBOL_VIDEO,    source_btn_event_cb,   LV_ALIGN_CENTER,    -28);
    make_footer_btn(LV_SYMBOL_PLAY,     games_btn_event_cb,    LV_ALIGN_CENTER,     28);
    make_footer_btn(LV_SYMBOL_SETTINGS, settings_btn_event_cb, LV_ALIGN_RIGHT_MID,  -5);

    build_control_screen();
}