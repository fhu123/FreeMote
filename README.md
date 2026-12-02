# FreeMote

A DIY universal remote control built on ESP32. You get a handheld touchscreen remote (the **client**) and a small base station (the **hub**). The hub turns button presses into infrared signals for TVs and soundbars, and into Bluetooth keyboard and media keys for devices like a Fire TV.

```
┌──────────────────────┐     Wi-Fi / UDP      ┌──────────────────────┐     IR      ┌──────────────┐
│  FreeMote client     │ ───────────────────▶ │  FreeMote hub        │ ──────────▶ │ TV, soundbar │
│  touchscreen + keys  │ ◀─────────────────── │  ESP32-S3 / ESP32-C6 │             └──────────────┘
│  ESP32-S3            │   time, device sync  │  web UI on :8888     │     BLE     ┌──────────────┐
└──────────────────────┘                      └──────────────────────┘ ──────────▶ │ Fire TV etc. │
                                                                                   └──────────────┘
```

## Features

### Hub (`hub/`)

- **IR sender and learner.** Learns codes from your existing remotes and sends them again. Supports NEC, Samsung, Sony, LG, JVC, Panasonic, RC5, and RC6 (more protocols can be decoded).
- **Bluetooth keyboard (BLE HID).** Shows up as `FreeMote-Hub` and sends arrow keys, OK, Home, volume, mute, and app shortcuts (Prime Video, Netflix, Apps).
- **Per-device routing.** Each device is marked `IR`, `BLE`, or `HYBRID`. Hybrid devices use a learned IR code when one exists and fall back to BLE for navigation keys.
- **Web interface** at `http://freemote-hub.local:8888`:
  - hub status (Wi-Fi, IP, signal, BLE connection, last client seen)
  - IR scanner: learn, test, and clear a code
  - device editor: ID, name, color, and type
  - your own custom buttons on top of the standard ones
  - BLE pairing window (30 seconds)
  - status LED on/off and pulse mode
  - backup download (`backup.json`, `codes.json`)
  - delete all devices, reset Wi-Fi
- **Easy Wi-Fi setup.** On first boot it opens the hotspot `FreeMote-HUB-Setup` (WiFiManager) so you can pick your network.
- **Signal LED.** The RGB LED shows the link to the remote: green is good, yellow is medium, red is weak, and off means no client for 3 seconds.
- **Time server.** Gets the time over NTP and sends it to the remote's status bar.
- **Storage.** Everything is saved as JSON on the internal flash (LittleFS), with an automatic backup after every change.

### Client (`client/`)

- **2.4" touchscreen UI** (240×320, LVGL 8) with a color-coded device list, a status bar (time, hub connection, battery), and a settings panel.
- **14 hardware buttons** through a PCF8575 I/O expander. Arrows, volume, and track buttons repeat while you hold them.
- **Finds the hub automatically** via mDNS (`freemote-hub.local`) and a UDP handshake, and remembers its address.
- **Hub sync.** Downloads the device list from the hub, so you only set devices up once, in the web interface.
- **Smart device tap:**
  - IR device: sends Power
  - BLE device: sends Home
  - Hybrid device (such as Fire TV): sends Power, then opens the control screen after 4 seconds
- **Control screen** with Home, Prime, Netflix, Waipu, Apps, volume, and mute.
- **Backlight dimming.** Fades out after 2 minutes. The first touch only wakes the screen and doesn't trigger a button.

## Hardware

| Part | Hub | Client |
|---|---|---|
| Board | ESP32-S3-DevKitC-1 or ESP32-C6-DevKitC-1 | Freenove ESP32-S3 (16 MB flash, PSRAM) |
| IR LED (sender) | GPIO 4 | — |
| IR receiver | GPIO 15 | — |
| RGB LED (WS2812) | GPIO 48 | — |
| Display | — | ILI9341 240×320, SPI (MOSI 11, SCLK 12, CS 10, DC 46, BL 45) |
| Touch | — | FT6336U, I2C (SDA 16, SCL 15) |
| Buttons | — | PCF8575 at I2C address `0x20` |

## Getting started

You need [VS Code](https://code.visualstudio.com/) with the [PlatformIO](https://platformio.org/) extension.

### 1. Flash the hub

```bash
cd hub
pio run -e esp32-s3-devkitc-1 -t upload     # or -e esp32-c6-devkitc-1
```

On first boot, connect your phone to the `FreeMote-HUB-Setup` Wi-Fi and pick your home network. Then open `http://freemote-hub.local:8888`.

> **BLE build error?** Newer ESP32 Arduino cores break the BLE keyboard library. See [`hub/readme_ble_fix.txt`](hub/readme_ble_fix.txt) for the two-line patch.

### 2. Set up devices in the web interface

1. Add a device: give it an ID, name, color, and type (IR, Hybrid, or BLE).
2. In the IR scanner, press **Lernen** (learn), point your old remote at the hub, and press a button.
3. Press **Testen** (test) to check it, then save it to a button with ✔️.
4. For BLE devices, press **BLE Pairing** and pair `FreeMote-Hub` on the TV or Fire TV.

### 3. Flash the client

Copy `client/include/secrets.example.h` to `client/include/secrets.h` and put your Wi-Fi name and password in it. `secrets.h` is in `.gitignore`, so your password never gets uploaded. Then:

```bash
cd client
pio run -e Freenove_S3 -t upload
```

On the remote, open **Settings → Hub Sync** to load your devices.

## Command codes

The client sends `deviceId + command` to the hub over UDP port `4210`. The hub looks up the device and sends IR, BLE, or both.

| Code | Button | Client key | BLE action |
|---:|---|---|---|
| 16 | Vol + | P10 | Volume up |
| 17 | Vol − | P11 | Volume down |
| 18 | Next track | P13 | — |
| 19 | Previous track | P14 | — |
| 20 | Power | P00 | — |
| 21 | OK | P05 | Enter |
| 22 | Up | P01 | Arrow up |
| 23 | Down | P02 | Arrow down |
| 24 | Left | P03 | Arrow left |
| 25 | Right | P04 | Arrow right |
| 26 | Home | P06 | Home |
| 27 | Apps | P12 | — |
| 28 | Back | P07 | — |
| 100 | Mute | P15 | Mute |
| 101 | Prime Video | screen | Prime Video |
| 102 | Netflix | screen | Netflix |
| 103 | Waipu (screen) | screen | Apps |
| 104 | Amazon Music | — | Amazon Music |
| 105 | Input / source (client35) | key | — (IR only) |
| 100+ | Custom buttons | — | — (IR only) |

IR codes are stored as `"<deviceId>_<command>"`, for example `"1_20"` is Power for device 1.

## Project layout

```
FreeMote/
├── hub/
│   ├── include/       config, UDP protocol, web page (web_ui.h)
│   ├── src/           main, IR, BLE, UDP, LED, file storage, web routes
│   ├── huge_app.csv   flash partition table
│   └── platformio.ini
├── client/
│   ├── include/       secrets.example.h (Wi-Fi login template), LVGL config
│   ├── src/main.cpp   Wi-Fi, UDP, buttons, display, backlight
│   ├── src/ui/        LVGL screens
│   ├── lib/           FT6336U touch driver
│   └── platformio.ini
├── client35/          3.5" remote for the Guition JC3248W535C (see client35/README.md)
└── nes35/             NES emulator for the 3.5" remote, started from the SD card
```

## Known issues and to-do

- Battery percentage on the client is a placeholder (random 80–100%).
- The "Retro games" button only shows a "coming soon" message.
- BLE has no codes for Back, Power, Apps (27), or track skip yet.
- The client's `platformio.ini` uses `huge_app.csv`, but that file only exists in `hub/`. Copy it into `client/`.
- `hub/extra_script.py` patches a library that isn't installed, and `platformio.ini` doesn't run it.
