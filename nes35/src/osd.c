/* OSD-Schicht fuer nofrendo auf dem JC3248W535C.
 * Aufbauend auf dem Beispiel aus arduino-nofrendo (moononournation),
 * das wiederum auf espressif/esp32-nesemu basiert. LGPL.
 */
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <esp_heap_caps.h>

#include <noftypes.h>
#include <event.h>
#include <gui.h>
#include <log.h>
#include <nes/nes.h>
#include <nes/nes_pal.h>
#include <nes/nesinput.h>
#include <nofconfig.h>
#include <osd.h>

#include "nes35.h"

static TimerHandle_t timer;

/* Speicher: grosse Bloecke ins PSRAM */
void* mem_alloc(int size, bool prefer_fast_memory) {
  if (prefer_fast_memory) return heap_caps_malloc(size, MALLOC_CAP_8BIT);
  return heap_caps_malloc_prefer(size, 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT);
}

/* ---------------- Ton ---------------- */
void osd_setsound(void (*playfunc)(void* buffer, int length)) { sound_set_callback(playfunc); }

void osd_getsoundinfo(sndinfo_t* info) {
  info->sample_rate = sound_rate();
  info->bps = 16;
}

/* ---------------- Bild ---------------- */
/* Eigener Task auf Kern 0: rechnet das Bild um und schickt es ans Display,
 * waehrend Kern 1 schon das naechste Bild emuliert. */
static QueueHandle_t vidQueue;

static void displayTask(void* arg) {
  bitmap_t* bmp = NULL;
  for (;;) {
    xQueueReceive(vidQueue, &bmp, portMAX_DELAY);
    screen_nes_frame((const uint8_t**)bmp->line);
    vTaskDelay(1);   /* kurz Luft lassen, sonst schlaegt der Watchdog zu */
  }
}

static char fb[1]; /* Dummy */
static bitmap_t* myBitmap;

static int  init(int width, int height) { return 0; }
static void shutdown(void) {}
static int  set_mode(int width, int height) { return 0; }

uint16_t myPalette[256];
static void set_palette(rgb_t* pal) {
  for (int i = 0; i < 256; i++) {
    myPalette[i] = ((pal[i].r >> 3) << 11) | ((pal[i].g >> 2) << 5) | (pal[i].b >> 3);
  }
}

static void clear(uint8 color) {}

static bitmap_t* lock_write(void) {
  myBitmap = bmp_createhw((uint8*)fb, NES_SCREEN_WIDTH, NES_SCREEN_HEIGHT, NES_SCREEN_WIDTH * 2);
  return myBitmap;
}

static void free_write(int num_dirties, rect_t* dirty_rects) { bmp_destroy(&myBitmap); }

static void custom_blit(bitmap_t* bmp, int num_dirties, rect_t* dirty_rects) {
  xQueueSend(vidQueue, &bmp, 0);   /* ist das Display noch beschaeftigt, Bild auslassen */
  sound_frame();                   /* Ton fuer dieses Bild (gibt auch das Tempo vor) */
}

static viddriver_t lcdDriver = {
    "JC3248W535", init, shutdown, set_mode, set_palette, clear,
    lock_write, free_write, custom_blit, false};

void osd_getvideoinfo(vidinfo_t* info) {
  info->default_width  = NES_SCREEN_WIDTH;
  info->default_height = NES_SCREEN_HEIGHT;
  info->driver = &lcdDriver;
}

/* ---------------- Eingabe ---------------- */
void osd_getinput(void) {
  static const int ev[8] = {
      event_joypad1_up, event_joypad1_down, event_joypad1_left, event_joypad1_right,
      event_joypad1_select, event_joypad1_start, event_joypad1_a, event_joypad1_b};
  static uint32_t old = 0;

  uint32_t now = pad_read();
  if (now & PAD_MENU) {
    pad_menu();          /* pausiert, bis "Weiter" gewaehlt wird */
    now = 0;
  }

  uint32_t chg = now ^ old;
  old = now;
  for (int i = 0; i < 8; i++) {
    if (chg & (1u << i)) {
      event_t h = event_get(ev[i]);
      if (h) h((now & (1u << i)) ? INP_STATE_MAKE : INP_STATE_BREAK);
    }
  }
}

void osd_getmouse(int* x, int* y, int* button) {}

/* ---------------- Start / Ende ---------------- */
static int logprint(const char* s) { return printf("%s", s); }

int osd_init(void) {
  nofrendo_log_chain_logfunc(logprint);
  sound_begin();
  vidQueue = xQueueCreate(1, sizeof(bitmap_t*));
  xTaskCreatePinnedToCore(&displayTask, "nesDisplay", 4096, NULL, 1, NULL, 0);
  return 0;
}

void osd_shutdown(void) { sound_set_callback(NULL); }

static char configfilename[] = "na";
int osd_main(int argc, char* argv[]) {
  config.filename = configfilename;
  return main_loop(argv[0], system_autodetect);
}

int osd_installtimer(int frequency, void* func, int funcsize, void* counter, int countersize) {
  timer = xTimerCreate("nes", configTICK_RATE_HZ / frequency, pdTRUE, NULL, func);
  xTimerStart(timer, 0);
  return 0;
}

void osd_fullname(char* fullname, const char* shortname) { strncpy(fullname, shortname, PATH_MAX); }

char* osd_newextension(char* string, char* ext) {
  size_t l = strlen(string);
  string[l - 3] = ext[1];
  string[l - 2] = ext[2];
  string[l - 1] = ext[3];
  return string;
}

int osd_makesnapname(char* filename, int len) { return -1; }
