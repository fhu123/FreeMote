#ifndef UI_MAIN_H
#define UI_MAIN_H

#include <lvgl.h>
#include <Arduino.h>

#ifdef __cplusplus
extern "C" {
#endif

void ui_init(void);
void load_devices_from_fs(lv_obj_t * tile);
void ui_sync_completed_action(void);

#ifdef __cplusplus
}
#endif

void ui_create_statusbar(lv_obj_t * parent);
void ui_update_hub_status(bool connected);   // UDP-Hub Verbindungsstatus
void ui_update_time(const char * time_str);
void ui_update_battery(int percent);

#endif