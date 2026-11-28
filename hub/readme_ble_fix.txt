BLE-Patch Backup (ewig gültig)
Problem: ESP32 Arduino Core 3.x → BLEDevice::init(String) statt std::string → Build-Fehler in BleKeyboard.cpp.

Patch (2 Zeilen)
1. Datei finden:

text
.pio\libdeps\[BOARD]\ESP32 BLE Keyboard\B\BleKeyboard.cpp
# oder:
.pio\libdeps\[BOARD]\ESP32 BLE Combo Keyboard Mouse\BleComboKeyboard.cpp
2. Patch:

text
Zeile 106:  BLEDevice::init(deviceName);
          ↓
          BLEDevice::init(String(deviceName.c_str()));

Zeile 117:  hid->manufacturer()->setValue(deviceManufacturer);
          ↓  
          hid->manufacturer()->setValue(String(deviceManufacturer.c_str()));
3. Speichern → pio run

Vollständiger Emergency-Fix
powershell
# Build stoppen (Ctrl+C)
# Datei öffnen:
notepad .pio\libdeps\esp32-s3-devkitc-1\ESP32\ BLE*\BleKeyboard*.cpp

# Zeile 106 → String(deviceName.c_str())
# Zeile 117 → String(deviceManufacturer.c_str())
# Ctrl+S
pio run -e s3-main
Warum passiert das?
Arduino-ESP32 3.x → String API

ESP32-BLE-Keyboard → noch std::string

Patch: .c_str() konvertiert zu char* → String() Wrapper

Sichere den Screenshot oder diese Steps als Notfall-Notiz → funktioniert immer!

FreeMote-hub
AP Key: 12345678