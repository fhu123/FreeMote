#include "device_ui.h"

#include <lvgl.h>

#include "ir.h"
#include "keys.h"
#include "store.h"
#include "ui.h"

#define COL_BG   lv_color_hex(0x101418)
#define COL_BTN  lv_color_hex(0x2A3038)

static const char* COLORS[] = {"#2E86DE", "#7F8C8D", "#E67E22", "#16A085",
                               "#C0392B", "#8E44AD", "#F1C40F", "#19C854"};
static constexpr int COLOR_COUNT = 8;

// Gemeinsame Helfer ------------------------------------------------
static lv_obj_t* new_screen() {
  lv_obj_t* s = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(s, COL_BG, 0);
  lv_obj_set_style_text_color(s, lv_color_white(), 0);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  return s;
}

static lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text,
                        lv_color_t color, lv_event_cb_t cb, void* user = nullptr) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_bg_color(b, color, 0);
  lv_obj_set_style_radius(b, 10, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
  lv_obj_t* l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

static void delete_later(lv_obj_t* scr) {
  // Bildschirm erst loeschen, nachdem der neue geladen ist
  lv_obj_del_async(scr);
}

// ==================================================================
// Geraet bearbeiten
// ==================================================================
static lv_obj_t* scrSet = nullptr;
static lv_obj_t* taName;
static lv_obj_t* kb;
static lv_obj_t* ddType;
static lv_obj_t* lblInfo;
static lv_obj_t* btnDelete;
static lv_obj_t* swatches[COLOR_COUNT];
static Device    editDev;
static bool      deleteArmed = false;

static void close_settings(bool save) {
  if (save) {
    String name = lv_textarea_get_text(taName);
    name.trim();
    if (name.length() == 0) name = "Geraet";
    editDev.name = name;
    static const char* types[] = {"IR", "HYBRID", "BLE"};
    editDev.type = types[lv_dropdown_get_selected(ddType)];
    store_device_update(editDev);
  }
  lv_obj_t* old = scrSet;
  scrSet = nullptr;
  ui_show_main();
  delete_later(old);
}

static void mark_color() {
  for (int i = 0; i < COLOR_COUNT; i++) {
    bool sel = editDev.color.equalsIgnoreCase(COLORS[i]);
    lv_obj_set_style_border_width(swatches[i], sel ? 3 : 0, 0);
  }
}

static void color_event(lv_event_t* e) {
  editDev.color = COLORS[(int)(intptr_t)lv_event_get_user_data(e)];
  mark_color();
}

static void name_focus_event(lv_event_t* e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_FOCUSED || c == LV_EVENT_CLICKED) lv_obj_clear_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

static void kb_event(lv_event_t* e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_READY || c == LV_EVENT_CANCEL) lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

static void done_event(lv_event_t*) { close_settings(true); }

static void learn_btn_event(lv_event_t*) {
  uint8_t id = editDev.id;
  close_settings(true);
  devui_open_learn(id);
}

static void generate_event(lv_event_t*) {
  store_generate_codes(editDev.id);
  lv_label_set_text_fmt(lblInfo,
      "Codes erzeugt (%d Tasten).\nJetzt am Geraet \"Fernbedienung lernen\"\nstarten und die Tasten druecken.",
      store_code_count(editDev.id));
}

static void delete_event(lv_event_t*) {
  if (!deleteArmed) {
    deleteArmed = true;
    lv_label_set_text(lv_obj_get_child(btnDelete, 0), "Wirklich loeschen?");
    return;
  }
  store_device_remove(editDev.id);
  lv_obj_t* old = scrSet;
  scrSet = nullptr;
  ui_show_main();
  delete_later(old);
}

void devui_open_settings(uint8_t deviceId) {
  int idx = store_device_index(deviceId);
  if (idx < 0) return;
  editDev = store_device(idx);
  deleteArmed = false;

  scrSet = new_screen();

  button(scrSet, 8, 6, 100, 36, LV_SYMBOL_OK " Fertig", lv_color_hex(0x1E8449), done_event);
  lv_obj_t* t = lv_label_create(scrSet);
  lv_obj_set_style_text_font(t, &lv_font_montserrat_20, 0);
  lv_label_set_text(t, "Geraet");
  lv_obj_align(t, LV_ALIGN_TOP_RIGHT, -12, 13);

  // Name
  taName = lv_textarea_create(scrSet);
  lv_textarea_set_one_line(taName, true);
  lv_textarea_set_max_length(taName, 20);
  lv_textarea_set_text(taName, editDev.name.c_str());
  lv_obj_set_pos(taName, 8, 50);
  lv_obj_set_width(taName, 304);
  lv_obj_add_event_cb(taName, name_focus_event, LV_EVENT_ALL, nullptr);

  // Farbe
  for (int i = 0; i < COLOR_COUNT; i++) {
    lv_obj_t* s = lv_btn_create(scrSet);
    lv_obj_set_pos(s, 8 + i * 38, 102);
    lv_obj_set_size(s, 32, 32);
    lv_obj_set_style_radius(s, 16, 0);
    lv_obj_set_style_bg_color(s, lv_color_hex(store_color(COLORS[i])), 0);
    lv_obj_set_style_border_color(s, lv_color_white(), 0);
    lv_obj_add_event_cb(s, color_event, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    swatches[i] = s;
  }
  mark_color();

  // Typ
  lv_obj_t* lt = lv_label_create(scrSet);
  lv_label_set_text(lt, "Typ:");
  lv_obj_set_pos(lt, 10, 158);
  ddType = lv_dropdown_create(scrSet);
  lv_dropdown_set_options(ddType, "IR (direkt)\nHYBRID (IR, sonst Hub)\nBLE (ueber Hub)");
  lv_obj_set_pos(ddType, 60, 146);
  lv_obj_set_width(ddType, 252);
  lv_dropdown_set_selected(ddType, editDev.type == "HYBRID" ? 1 : editDev.type == "BLE" ? 2 : 0);

  // Aktionen
  button(scrSet, 8, 200, 304, 46, LV_SYMBOL_EDIT " Tasten anlernen", lv_color_hex(0x16A085), learn_btn_event);
  button(scrSet, 8, 254, 304, 46, LV_SYMBOL_SHUFFLE " Codes erzeugen (Apple TV)", COL_BTN, generate_event);
  btnDelete = button(scrSet, 8, 308, 304, 46, LV_SYMBOL_TRASH " Geraet loeschen", lv_color_hex(0x922B21), delete_event);

  lblInfo = lv_label_create(scrSet);
  lv_obj_set_width(lblInfo, 300);
  lv_obj_set_style_text_font(lblInfo, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblInfo, lv_color_hex(0x9AA5B1), 0);
  lv_obj_set_pos(lblInfo, 10, 366);
  lv_label_set_text_fmt(lblInfo, "ID %u, %d Tasten angelernt.\n\"Codes erzeugen\" nur fuer Geraete, die selbst\nlernen koennen (Apple TV).",
                        editDev.id, store_code_count(editDev.id));

  // Tastatur fuer den Namen (erscheint beim Antippen des Namens)
  kb = lv_keyboard_create(scrSet);
  lv_obj_set_size(kb, 320, 220);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_keyboard_set_textarea(kb, taName);
  lv_obj_add_event_cb(kb, kb_event, LV_EVENT_ALL, nullptr);
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);

  lv_scr_load(scrSet);
}

// ==================================================================
// Tasten anlernen
// ==================================================================
static lv_obj_t* scrLearn = nullptr;
static lv_obj_t* lblPrompt;
static lv_obj_t* lblCode;
static lv_obj_t* listKeys;
static lv_obj_t* btnSave;
static lv_obj_t* btnTest;
static lv_obj_t* btnDel;
static lv_timer_t* pollTimer = nullptr;
static uint8_t   learnDev = 0;
static int       learnKey = -1;          // Index in KEYS
static JsonDocument learned;             // zuletzt empfangener Code
static bool      haveLearned = false;

static void set_enabled(lv_obj_t* b, bool on) {
  if (on) lv_obj_clear_state(b, LV_STATE_DISABLED);
  else    lv_obj_add_state(b, LV_STATE_DISABLED);
}

static void fill_list();

static void select_key(int k) {
  learnKey = k;
  haveLearned = false;
  learned.clear();
  if (k < 0) {
    lv_label_set_text(lblPrompt, "Taste unten waehlen.");
    lv_label_set_text(lblCode, "");
  } else {
    lv_label_set_text_fmt(lblPrompt, "Alte Fernbedienung auf die FreeMote\nrichten und \"%s\" druecken ...",
                          KEYS[k].name);
    JsonObject cur = store_code(learnDev, KEYS[k].cmd);
    if (cur.isNull()) lv_label_set_text(lblCode, "Noch kein Code gespeichert.");
    else {
      String p = cur["proto"] | "?";
      String c = cur["code"] | "";
      lv_label_set_text_fmt(lblCode, "Gespeichert: %s %s", p.c_str(), c.c_str());
    }
  }
  set_enabled(btnSave, false);
  set_enabled(btnTest, k >= 0 && store_has_code(learnDev, k >= 0 ? KEYS[k].cmd : 0));
  set_enabled(btnDel,  k >= 0 && store_has_code(learnDev, k >= 0 ? KEYS[k].cmd : 0));
}

static void poll(lv_timer_t*) {
  String text;
  if (learnKey >= 0 && ir_learn_poll(learned, text)) {
    haveLearned = true;
    lv_label_set_text_fmt(lblCode, "Empfangen: %s", text.c_str());
    lv_label_set_text(lblPrompt, "Signal empfangen! " LV_SYMBOL_OK "\nSpeichern oder nochmal druecken.");
    set_enabled(btnSave, true);
    set_enabled(btnTest, true);
  }
}

static void key_event(lv_event_t* e) { select_key((int)(intptr_t)lv_event_get_user_data(e)); }

static void save_event(lv_event_t*) {
  if (learnKey < 0 || !haveLearned) return;
  store_set_code(learnDev, KEYS[learnKey].cmd, learned);
  int next = learnKey + 1;
  fill_list();
  // gleich zur naechsten Taste ohne Code springen
  while (next < KEY_COUNT && store_has_code(learnDev, KEYS[next].cmd)) next++;
  select_key(next < KEY_COUNT ? next : -1);
  if (next >= KEY_COUNT) lv_label_set_text(lblPrompt, "Fertig! Alle Tasten sind angelernt. " LV_SYMBOL_OK);
}

static void test_event(lv_event_t*) {
  if (learnKey < 0) return;
  bool ok = haveLearned ? ir_send_code(learned.as<JsonObjectConst>())
                        : ir_send(learnDev, KEYS[learnKey].cmd);
  lv_label_set_text(lblPrompt, ok ? "Test gesendet. Hat das Geraet reagiert?"
                                  : "Senden fehlgeschlagen.");
}

static void del_event(lv_event_t*) {
  if (learnKey < 0) return;
  store_delete_code(learnDev, KEYS[learnKey].cmd);
  int k = learnKey;
  fill_list();
  select_key(k);
}

static void learn_done_event(lv_event_t*) {
  ir_learn_stop();
  if (pollTimer) { lv_timer_del(pollTimer); pollTimer = nullptr; }
  lv_obj_t* old = scrLearn;
  scrLearn = nullptr;
  ui_show_main();
  delete_later(old);
}

static void fill_list() {
  lv_obj_clean(listKeys);
  for (int i = 0; i < KEY_COUNT; i++) {
    bool has = store_has_code(learnDev, KEYS[i].cmd);
    lv_obj_t* b = lv_list_add_btn(listKeys, has ? LV_SYMBOL_OK : LV_SYMBOL_MINUS, KEYS[i].name);
    if (has) lv_obj_set_style_text_color(b, lv_color_hex(0x2ECC71), 0);
    lv_obj_add_event_cb(b, key_event, LV_EVENT_CLICKED, (void*)(intptr_t)i);
  }
}

void devui_open_learn(uint8_t deviceId) {
  int idx = store_device_index(deviceId);
  if (idx < 0) return;
  Device d = store_device(idx);
  learnDev = deviceId;

  scrLearn = new_screen();
  button(scrLearn, 8, 6, 100, 36, LV_SYMBOL_OK " Fertig", lv_color_hex(0x1E8449), learn_done_event);
  lv_obj_t* t = lv_label_create(scrLearn);
  lv_obj_set_style_text_font(t, &lv_font_montserrat_20, 0);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t, 196);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_RIGHT, 0);
  lv_label_set_text(t, d.name.c_str());
  lv_obj_align(t, LV_ALIGN_TOP_RIGHT, -12, 13);

  // Anzeige-Bereich
  lv_obj_t* panel = lv_obj_create(scrLearn);
  lv_obj_set_pos(panel, 8, 48);
  lv_obj_set_size(panel, 304, 108);
  lv_obj_set_style_bg_color(panel, lv_color_hex(0x1B2128), 0);
  lv_obj_set_style_border_width(panel, 0, 0);
  lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

  lblPrompt = lv_label_create(panel);
  lv_obj_set_width(lblPrompt, 280);
  lv_obj_set_pos(lblPrompt, 0, 0);

  lblCode = lv_label_create(panel);
  lv_obj_set_width(lblCode, 280);
  lv_label_set_long_mode(lblCode, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_font(lblCode, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(lblCode, lv_color_hex(0x9AA5B1), 0);
  lv_obj_set_pos(lblCode, 0, 60);

  btnSave = button(scrLearn, 8,   162, 100, 40, LV_SYMBOL_SAVE " Speichern", lv_color_hex(0x1E8449), save_event);
  btnTest = button(scrLearn, 112, 162, 96, 40, LV_SYMBOL_PLAY " Testen", COL_BTN, test_event);
  btnDel  = button(scrLearn, 212, 162, 100, 40, LV_SYMBOL_TRASH " Loeschen", lv_color_hex(0x922B21), del_event);

  listKeys = lv_list_create(scrLearn);
  lv_obj_set_pos(listKeys, 8, 210);
  lv_obj_set_size(listKeys, 304, 264);

  fill_list();

  // erste Taste ohne Code vorwaehlen
  int first = 0;
  while (first < KEY_COUNT && store_has_code(learnDev, KEYS[first].cmd)) first++;
  select_key(first < KEY_COUNT ? first : 0);

  ir_learn_start();
  pollTimer = lv_timer_create(poll, 50, nullptr);

  lv_scr_load(scrLearn);
}
