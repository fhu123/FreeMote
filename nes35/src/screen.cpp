#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <freertos/semphr.h>

#include "nes35.h"
#include "pins.h"
#include "screen.h"

// ------------------------------------------------------------
// Display: AXS15231B (QSPI). Das Panel mag nur ganze Bilder,
// deshalb zeichnen wir alles in eine Leinwand (Canvas) im PSRAM
// und schicken immer das komplette Bild.
// ------------------------------------------------------------
static Arduino_DataBus* bus = new Arduino_ESP32QSPI(
    PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3);
static Arduino_GFX* lcd = new Arduino_AXS15231B(
    bus, GFX_NOT_DEFINED, 0, false, LCD_WIDTH, LCD_HEIGHT);
Arduino_Canvas* canvas = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, lcd);

static SemaphoreHandle_t flushLock;

// Aufteilung (Hochformat 320x480):
//   oben    0..299  NES-Bild (256x240 um 1,25 vergroessert)
//   unten 300..479  Touch-Gamepad
static constexpr int GAME_H = 300;

static uint16_t xmap[LCD_WIDTH];
static uint8_t  ymap[GAME_H];

void screen_flush() {
  xSemaphoreTake(flushLock, portMAX_DELAY);
  canvas->flush();
  xSemaphoreGive(flushLock);
}

extern "C" void screen_begin() {
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);
  flushLock = xSemaphoreCreateMutex();

  if (!canvas->begin(40000000)) Serial.println("[Display] Start fehlgeschlagen!");
  canvas->fillScreen(RGB565_BLACK);
  screen_flush();
  digitalWrite(PIN_LCD_BL, HIGH);

  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);

  for (int x = 0; x < LCD_WIDTH; x++) xmap[x] = x * 256 / LCD_WIDTH;
  for (int y = 0; y < GAME_H; y++)    ymap[y] = y * 240 / GAME_H;
}

// Ein NES-Bild (Palettenindizes) vergroessert in die Leinwand malen und senden
extern "C" void screen_nes_frame(const uint8_t* lines[]) {
  uint16_t* fb = canvas->getFramebuffer();
  for (int y = 0; y < GAME_H; y++) {
    const uint8_t* src = lines[ymap[y]];
    uint16_t* dst = fb + y * LCD_WIDTH;
    for (int x = 0; x < LCD_WIDTH; x++) dst[x] = myPalette[src[xmap[x]]];
  }
  screen_flush();
}

// ------------------------------------------------------------
// Touch (AXS15231B, I2C 0x3B) – bis zu 2 Finger gleichzeitig,
// damit man z. B. "rechts" halten und "A" druecken kann.
// ------------------------------------------------------------
static int touch_read(int16_t* xs, int16_t* ys, int maxPoints) {
  static const uint8_t cmd[11] = {0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00};
  uint8_t buf[14] = {0};

  Wire.beginTransmission(TOUCH_I2C_ADDR);
  Wire.write(cmd, sizeof(cmd));
  if (Wire.endTransmission() != 0) return 0;
  int got = Wire.requestFrom((uint8_t)TOUCH_I2C_ADDR, (uint8_t)sizeof(buf));
  for (int i = 0; i < got && i < (int)sizeof(buf); i++) buf[i] = Wire.read();
  if (got < 8) return 0;

  int n = buf[1];
  if (n <= 0 || n > 5) return 0;
  if (n > maxPoints) n = maxPoints;
  if (got < 2 + 6 * n) n = (got - 2) / 6;

  int count = 0;
  for (int i = 0; i < n; i++) {
    const uint8_t* p = buf + 2 + 6 * i;
    int16_t x = ((p[0] & 0x0F) << 8) | p[1];
    int16_t y = ((p[2] & 0x0F) << 8) | p[3];
#if TOUCH_SWAP_XY
    int16_t t = x; x = y; y = t;
#endif
#if TOUCH_INVERT_X
    x = (LCD_WIDTH - 1) - x;
#endif
#if TOUCH_INVERT_Y
    y = (LCD_HEIGHT - 1) - y;
#endif
    if (x < 0 || x >= LCD_WIDTH || y < 0 || y >= LCD_HEIGHT) continue;
    xs[count] = x;
    ys[count] = y;
    count++;
  }
  return count;
}

bool touch_get(int16_t& x, int16_t& y) {
  int16_t xs[1], ys[1];
  if (touch_read(xs, ys, 1) == 0) return false;
  x = xs[0];
  y = ys[0];
  return true;
}

void touch_wait_tap(int16_t& x, int16_t& y) {
  int16_t tx, ty;
  while (touch_get(tx, ty)) delay(10);          // erst loslassen
  while (!touch_get(x, y)) delay(15);           // dann antippen
  while (touch_get(tx, ty)) delay(10);          // und wieder loslassen
}

// ------------------------------------------------------------
// Gamepad-Aufteilung im unteren Bereich
// ------------------------------------------------------------
static constexpr int DPAD_CX = 78,  DPAD_CY = 405;
static constexpr int A_CX    = 282, A_CY    = 392;
static constexpr int B_CX    = 208, B_CY    = 432;
static constexpr int BTN_R   = 32;
// obere Reihe: Select, Start, Menue
static constexpr int ROW_Y = 306, ROW_H = 30;

void draw_button(int16_t x, int16_t y, int16_t w, int16_t h, const char* text, uint16_t color) {
  canvas->fillRoundRect(x, y, w, h, 8, color);
  canvas->setTextColor(RGB565_WHITE);
  canvas->setTextSize(2);
  int16_t bx, by; uint16_t bw, bh;
  canvas->getTextBounds(text, 0, 0, &bx, &by, &bw, &bh);
  canvas->setCursor(x + (w - bw) / 2, y + (h - bh) / 2);
  canvas->print(text);
}

void draw_gamepad() {
  const uint16_t grey = RGB565(60, 66, 76);
  canvas->fillRect(0, GAME_H, LCD_WIDTH, LCD_HEIGHT - GAME_H, RGB565(16, 20, 24));

  // Steuerkreuz
  canvas->fillRoundRect(DPAD_CX - 22, DPAD_CY - 66, 44, 132, 8, grey);
  canvas->fillRoundRect(DPAD_CX - 66, DPAD_CY - 22, 132, 44, 8, grey);
  canvas->fillTriangle(DPAD_CX, DPAD_CY - 58, DPAD_CX - 10, DPAD_CY - 42, DPAD_CX + 10, DPAD_CY - 42, RGB565_WHITE);
  canvas->fillTriangle(DPAD_CX, DPAD_CY + 58, DPAD_CX - 10, DPAD_CY + 42, DPAD_CX + 10, DPAD_CY + 42, RGB565_WHITE);
  canvas->fillTriangle(DPAD_CX - 58, DPAD_CY, DPAD_CX - 42, DPAD_CY - 10, DPAD_CX - 42, DPAD_CY + 10, RGB565_WHITE);
  canvas->fillTriangle(DPAD_CX + 58, DPAD_CY, DPAD_CX + 42, DPAD_CY - 10, DPAD_CX + 42, DPAD_CY + 10, RGB565_WHITE);

  // A und B
  canvas->setTextSize(3);
  canvas->setTextColor(RGB565_WHITE);
  canvas->fillCircle(A_CX, A_CY, BTN_R, RGB565(192, 40, 40));
  canvas->setCursor(A_CX - 8, A_CY - 11);
  canvas->print("A");
  canvas->fillCircle(B_CX, B_CY, BTN_R, RGB565(192, 40, 40));
  canvas->setCursor(B_CX - 8, B_CY - 11);
  canvas->print("B");

  // Select / Start / Menue
  draw_button(150, ROW_Y, 54, ROW_H, "SEL", grey);
  draw_button(208, ROW_Y, 60, ROW_H, "START", grey);
  draw_button(272, ROW_Y, 44, ROW_H, "=", RGB565(91, 44, 111));
}

static uint32_t pad_from_point(int16_t x, int16_t y) {
  if (y < GAME_H) return 0;

  if (y >= ROW_Y - 4 && y <= ROW_Y + ROW_H + 4 && x >= 146) {
    if (x < 206) return PAD_SELECT;
    if (x < 270) return PAD_START;
    return PAD_MENU;
  }

  // Steuerkreuz: Richtung aus dem Abstand zur Mitte (Diagonalen erlaubt)
  int dx = x - DPAD_CX, dy = y - DPAD_CY;
  if (x < 160) {
    uint32_t b = 0;
    const int dead = 16;
    if (dy < -dead && abs(dy) > abs(dx) / 2) b |= PAD_UP;
    if (dy >  dead && abs(dy) > abs(dx) / 2) b |= PAD_DOWN;
    if (dx < -dead && abs(dx) > abs(dy) / 2) b |= PAD_LEFT;
    if (dx >  dead && abs(dx) > abs(dy) / 2) b |= PAD_RIGHT;
    return b;
  }

  // A oder B: was naeher dran ist
  int da = (x - A_CX) * (x - A_CX) + (y - A_CY) * (y - A_CY);
  int db = (x - B_CX) * (x - B_CX) + (y - B_CY) * (y - B_CY);
  const int maxd = 55 * 55;
  if (da < db && da < maxd) return PAD_A;
  if (db <= da && db < maxd) return PAD_B;
  return 0;
}

extern "C" uint32_t pad_read() {
  int16_t xs[2], ys[2];
  int n = touch_read(xs, ys, 2);
  uint32_t b = 0;
  for (int i = 0; i < n; i++) b |= pad_from_point(xs[i], ys[i]);
  return b;
}

// Pausen-Menue im unteren Bereich
extern "C" void pad_menu() {
  int16_t x, y;
  xSemaphoreTake(flushLock, portMAX_DELAY);
  canvas->fillRect(0, GAME_H, LCD_WIDTH, LCD_HEIGHT - GAME_H, RGB565(16, 20, 24));
  draw_button(10, 320, 300, 64, "Weiterspielen", RGB565(30, 132, 73));
  draw_button(10, 398, 300, 64, "Fernbedienung", RGB565(91, 44, 111));
  canvas->flush();
  xSemaphoreGive(flushLock);

  for (;;) {
    touch_wait_tap(x, y);
    if (y >= 320 && y < 384) break;
    if (y >= 398 && y < 462) back_to_remote();
  }

  xSemaphoreTake(flushLock, portMAX_DELAY);
  draw_gamepad();
  xSemaphoreGive(flushLock);
}
