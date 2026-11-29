#include "display.h"

#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <lvgl.h>

#include "pins.h"

// ------------------------------------------------------------
// Display: AXS15231B ueber QSPI (Arduino_GFX)
// ------------------------------------------------------------
static Arduino_DataBus* bus = new Arduino_ESP32QSPI(
    PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3);

static Arduino_GFX* gfx = new Arduino_AXS15231B(
    bus, GFX_NOT_DEFINED /* RST */, 0 /* Rotation */, false /* IPS */,
    LCD_WIDTH, LCD_HEIGHT);

// ------------------------------------------------------------
// Touch: AXS15231B-Touch ueber I2C (Adresse 0x3B)
// Man schickt einen festen 11-Byte-Befehl und liest 8 Bytes zurueck:
//   buf[1]       = Anzahl Finger
//   buf[2..3]    = X (12 Bit), buf[4..5] = Y (12 Bit)
// ------------------------------------------------------------
static const uint8_t TOUCH_READ_CMD[11] = {
    0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};

static bool touch_read(uint16_t& x, uint16_t& y) {
  uint8_t buf[8] = {0};

  Wire.beginTransmission(TOUCH_I2C_ADDR);
  Wire.write(TOUCH_READ_CMD, sizeof(TOUCH_READ_CMD));
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint8_t)TOUCH_I2C_ADDR, (uint8_t)8) != 8) return false;
  for (int i = 0; i < 8; i++) buf[i] = Wire.read();

  uint8_t points = buf[1];
  if (points == 0 || points > 5) return false;

  uint16_t rx = ((buf[2] & 0x0F) << 8) | buf[3];
  uint16_t ry = ((buf[4] & 0x0F) << 8) | buf[5];

#if TOUCH_SWAP_XY
  uint16_t t = rx; rx = ry; ry = t;
#endif
#if TOUCH_INVERT_X
  rx = (LCD_WIDTH - 1) - rx;
#endif
#if TOUCH_INVERT_Y
  ry = (LCD_HEIGHT - 1) - ry;
#endif
  if (rx >= LCD_WIDTH || ry >= LCD_HEIGHT) return false;

  x = rx;
  y = ry;
  return true;
}

// ------------------------------------------------------------
// LVGL-Anbindung
// Wichtig: Dieses Panel kann nur ganze Bilder (Full-Refresh).
// Teil-Updates klappen bei vielen Exemplaren nicht.
// ------------------------------------------------------------
static lv_disp_draw_buf_t drawBuf;
static lv_disp_drv_t      dispDrv;
static lv_indev_drv_t     indevDrv;

static void lvgl_flush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* px) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t*)px, w, h);
  lv_disp_flush_ready(drv);
}

static void lvgl_touch(lv_indev_drv_t* drv, lv_indev_data_t* data) {
  static uint16_t lastX = 0, lastY = 0;
  static bool wasPressed = false;
  uint16_t x, y;

  if (touch_read(x, y)) {
    lastX = x;
    lastY = y;
    data->state = LV_INDEV_STATE_PR;
    if (!wasPressed) Serial.printf("[Touch] x=%u y=%u\n", x, y);
    wasPressed = true;
  } else {
    data->state = LV_INDEV_STATE_REL;
    wasPressed = false;
  }
  data->point.x = lastX;
  data->point.y = lastY;
}

// ------------------------------------------------------------
void display_set_brightness(uint8_t level) {
  analogWrite(PIN_LCD_BL, level);
}

bool display_begin() {
  // Hintergrundlicht erst aus, bis das erste Bild steht
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);

  if (!gfx->begin(40000000)) {
    Serial.println("[Display] gfx->begin() fehlgeschlagen!");
    return false;
  }
  gfx->fillScreen(RGB565_BLACK);

  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);

  lv_init();

  // Ein ganzes Bild (320 x 480 x 2 Byte = 300 KB) im PSRAM
  size_t pixels = LCD_WIDTH * LCD_HEIGHT;
  lv_color_t* buf = (lv_color_t*)heap_caps_malloc(
      pixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) {
    Serial.println("[Display] Kein PSRAM fuer den Bildpuffer!");
    return false;
  }
  lv_disp_draw_buf_init(&drawBuf, buf, nullptr, pixels);

  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res      = LCD_WIDTH;
  dispDrv.ver_res      = LCD_HEIGHT;
  dispDrv.flush_cb     = lvgl_flush;
  dispDrv.draw_buf     = &drawBuf;
  dispDrv.full_refresh = 1;
  lv_disp_drv_register(&dispDrv);

  lv_indev_drv_init(&indevDrv);
  indevDrv.type    = LV_INDEV_TYPE_POINTER;
  indevDrv.read_cb = lvgl_touch;
  lv_indev_drv_register(&indevDrv);

  return true;
}

void display_loop() {
  lv_timer_handler();
}
