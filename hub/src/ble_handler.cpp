#include "config.h"
#include <BLEDevice.h>
#include <BLESecurity.h>

static bool          lastBleConnected     = false;
static unsigned long bleConnectedSinceMs  = 0;
static unsigned long lastBleWarnMs        = 0;

// BLE HID Consumer Control Keycodes (MediaKeyReport)
// Quelle: USB HID Usage Tables, Consumer Page 0x0C
#define MEDIA_CONSUMER_HOME     0x0223  // AC Home
#define MEDIA_NETFLIX           0x0008 // 0x0097  // AL Netflix (FireTV)
#define MEDIA_PRIME_VIDEO       0x003E //0x0096  // AL Prime Video (FireTV)
#define MEDIA_APPS              0x009A  // AL Apps/AppGrid (FireTV)
#define MEDIA_AMAZON_MUSIC      0x00B7  // Stop (Amazon Music)
#define MEDIA_MUTE              0x00E2  // Mute
#define MEDIA_VOL_UP            0x00E9  // Volume Up
#define MEDIA_VOL_DOWN          0x00EA  // Volume Down

static void updateBleState() {
    bool connected = bleKeyboard.isConnected();
    if (connected != lastBleConnected) {
        lastBleConnected = connected;
        if (connected) {
            bleConnectedSinceMs = millis();
            Serial.println("[BLE] Verbunden.");
        } else {
            bleConnectedSinceMs = 0;
            Serial.println("[BLE] Getrennt.");
        }
    }
}

static bool bleReadyToSend() {
    updateBleState();
    if (!lastBleConnected) {
        unsigned long now = millis();
        if (now - lastBleWarnMs > 2000) {
            Serial.println("[BLE] Nicht verbunden - Eingabe verworfen.");
            lastBleWarnMs = now;
        }
        return false;
    }
    if (millis() - bleConnectedSinceMs < 800) return false;
    return true;
}

// Normaler Keyboard-Key (Pfeiltasten, Return, Home)
static void sendBleKey(uint8_t keycode, const char* label) {
    if (!bleReadyToSend()) return;
    Serial.printf("[BLE] Key: %s\n", label);
    bleKeyboard.press(keycode);
    delay(30);
    bleKeyboard.release(keycode);
    delay(20);
}

// Consumer Control Key (Media/App-Tasten)
static void sendMediaKey(uint16_t usage_id, const char* label) {
    if (!bleReadyToSend()) return;
    Serial.printf("[BLE] Media: %s (0x%04X)\n", label, usage_id);
    MediaKeyReport report = {0, 0};
    report[0] = (uint8_t)(usage_id & 0xFF);
    report[1] = (uint8_t)((usage_id >> 8) & 0xFF);
    bleKeyboard.write(report);
    delay(30);
    // Key-Release
    MediaKeyReport release = {0, 0};
    bleKeyboard.write(release);
    delay(20);
}

void applyBleDisconnectFix() {
    BLESecurity* pSecurity = new BLESecurity();
    pSecurity->setAuthenticationMode(ESP_LE_AUTH_BOND);
    pSecurity->setCapability(ESP_IO_CAP_NONE);
    bleKeyboard.setBatteryLevel(100);
    bleKeyboard.setDelay(12);
    lastBleConnected = bleKeyboard.isConnected();
    bleConnectedSinceMs = lastBleConnected ? millis() : 0;
    Serial.println("[BLE] Security/Bonding aktiv.");
}

void sendBleCommand(uint16_t command) {
    updateBleState();
    switch (command) {
        // ── Navigation (Keyboard HID) ──────────────────────
        case 22: sendBleKey(KEY_UP_ARROW,    "UP");    break;
        case 23: sendBleKey(KEY_DOWN_ARROW,  "DOWN");  break;
        case 24: sendBleKey(KEY_LEFT_ARROW,  "LEFT");  break;
        case 25: sendBleKey(KEY_RIGHT_ARROW, "RIGHT"); break;
        case 21: sendBleKey(KEY_RETURN,      "OK");    break;
        case 26:
#ifdef KEY_HOME
            sendBleKey(KEY_HOME, "HOME");
#else
            Serial.println("[BLE] KEY_HOME nicht verfuegbar.");
#endif
            break;

        // ── Volume/Mute (Consumer HID) ─────────────────────
        case 16: sendMediaKey(MEDIA_VOL_UP,   "VOL+"); break;
        case 17: sendMediaKey(MEDIA_VOL_DOWN, "VOL-"); break;
        case 100: sendMediaKey(MEDIA_MUTE,    "MUTE"); break;

        // ── App-Launcher (Consumer HID) ────────────────────
        case 101: sendMediaKey(MEDIA_PRIME_VIDEO,   "PRIME");        break;
        case 102: sendMediaKey(MEDIA_NETFLIX,        "NETFLIX");      break;
        case 103: sendMediaKey(MEDIA_APPS,           "APPS");         break;
        case 104: sendMediaKey(MEDIA_AMAZON_MUSIC,   "AMAZON MUSIC"); break;

        default:
            Serial.printf("[BLE] Unbekannter cmd: %d\n", command);
            break;
    }
}