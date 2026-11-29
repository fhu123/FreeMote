# FreeMote 3.5" (client35)

Die zweite FreeMote-Fernbedienung für das Board **Guition JC3248W535C**: ESP32-S3 mit 16 MB Flash, 8 MB PSRAM und einem 3,5"-Touchdisplay (320×480). Sie spricht mit demselben Hub wie die 2,8"-Fernbedienung (`../client`). Am Hub musst du nichts ändern.

## Stand: Meilenstein 1

- Das Display läuft (AXS15231B über QSPI, mit LVGL 8.4 im Full-Refresh-Modus).
- Der Touch läuft (der Touch-Controller sitzt im selben AXS15231B-Chip und hängt per I2C an `0x3B`).
- Das WLAN richtest du direkt am Bildschirm ein (siehe unten). Danach findet die Fernbedienung den Hub selbst per Discovery-Broadcast auf UDP-Port 4210.
- Jede Taste auf dem Bildschirm schickt ein `remote_cmd_t` (Gerät + Befehlscode) an den Hub.
- Die Statuszeile zeigt die Uhrzeit vom Hub, das WLAN-Symbol und „Hub ✓“.

Bildschirm (Hochformat):

```
 12:34                    WLAN  Hub ✓
 [ Power ]  [ Gerät 1 ]  [ Mute ]
 [VOL +]       [ ▲ ]        [CH +]
           [◀] [OK] [▶]
 [VOL −]       [ ▼ ]        [CH −]
 [ ◀ Zurück ]        [ ⌂ Home ]
 [ Apps ]  [ Netflix ]  [ Prime ]
 [           ▶ Spiele            ]
     Gesendet: Gerät 1, Code 20
```

- Tippe auf **Gerät n**, um zwischen Gerät 1 und 8 umzuschalten. Die Nummer muss zur Geräte-ID im Web-Interface des Hubs passen.
- Vol±, CH± und die Pfeile wiederholen sich, solange du sie gedrückt hältst.
- CH+ und CH− benutzen vorerst die Codes 18 und 19 (nächster/vorheriger Titel), weil der Hub keine eigenen Kanal-Codes kennt. Lerne im IR-Scanner des Hubs auf diese Tasten einfach die Kanal-Tasten deiner alten Fernbedienung an.

## Spiele

**Spiele** öffnet einen eigenen Bildschirm mit Kacheln:

- **NES:** Startet den NES-Emulator von der SD-Karte (`/games/nes.bin`, siehe [`../nes35`](../nes35/README.md)). Beim ersten Mal wird er in den zweiten App-Bereich im Flash kopiert (ca. 10 Sekunden), danach startet er sofort. Im Emulator geht es über **=** → **Fernbedienung** zurück.
- **Snake, Pong:** Platzhalter, die Spiele kommen später.
- **Von SD-Karte neu einlesen:** Listet Dateien im Ordner `/games` auf. Eine `.bin`-Datei startest du durch Antippen (Launcher).

So funktioniert der Launcher: Der ESP32 kann Programme nicht direkt von der SD-Karte ausführen. Deshalb kopiert die Fernbedienung die `.bin` in den zweiten App-Bereich (`app1` in `default_16MB.csv`) und startet neu. Es läuft immer nur ein Programm, keins nimmt dem anderen RAM weg. Notausgang im Emulator: Beim Einschalten die BOOT-Taste halten.

Hinweis zu den Spieldateien: Für Doom gibt es mit **Freedoom** eine freie WAD-Datei. ROMs von kommerziellen Spielen wie Donkey Kong darfst du nur von Modulen nutzen, die du selbst besitzt.

## Flashen

1. Öffne den Ordner `client35` in VS Code mit PlatformIO.
2. Verbinde das Board per USB-C und klicke **Upload**, oder im Terminal:

```
pio run -e JC3248W535 -t upload
pio device monitor
```

Klappt der Upload nicht: Halte **BOOT** gedrückt, drück kurz **RESET** und lass BOOT dann los.

Beim ersten Build lädt PlatformIO die Plattform *pioarduino* (Arduino-Core 3.x) herunter. Die braucht die Display-Library für den QSPI-Bus.

## WLAN einrichten

1. Beim ersten Start erscheint **WLAN einrichten** mit einer Liste der gefundenen Netze. Das stärkste steht oben.
2. Tippe dein WLAN an, gib das Passwort über die Bildschirmtastatur ein und drück den Haken ✓. Mit **Passwort anzeigen** siehst du, was du getippt hast.
3. Die Fernbedienung testet die Verbindung. Erst wenn sie klappt, speichert sie die Daten im Flash. Bei einem Fehler kannst du das Passwort korrigieren und es nochmal versuchen.
4. Später änderst du das WLAN, indem du oben auf das **WLAN-Symbol** tippst.

Optional: Wenn du `include/secrets.example.h` nach `include/secrets.h` kopierst und dort dein WLAN einträgst, ist es schon vorbelegt. Dann erscheint die Einrichtung beim ersten Start nicht. Die Datei steht in `.gitignore`.

## Wenn der Touch verdreht ist

Im seriellen Monitor erscheint bei jeder Berührung `[Touch] x=.. y=..`. Tippe oben links: Dort sollten beide Werte klein sein. Stimmt das nicht, stell in `include/pins.h` die Werte `TOUCH_SWAP_XY`, `TOUCH_INVERT_X` und `TOUCH_INVERT_Y` um.

## Pinbelegung

| Funktion | GPIO |
|---|---|
| Display QSPI: CS, SCK, D0–D3 | 45, 47, 21, 48, 40, 39 |
| Hintergrundlicht (HIGH = an) | 1 |
| Touch I2C: SDA, SCL (INT) | 4, 8 (3) |
| SD-Karte: CS, MOSI, SCK, MISO | 10, 11, 12, 13 |
| Lautsprecher I2S: DIN, BCLK, LRCLK | 41, 42, 2 |
| Akkuspannung (Teiler ×1,33) | 5 |
| **Frei auf Stecker P2** | 6, 7, 15, 16, 9, 14 (46 nur mit Vorsicht, ist ein Strapping-Pin) |
| **Frei auf P3/P4 (QWIIC)** | 17, 18 |

Diese Pins sind für die nächsten Schritte vorgesehen (siehe `include/pins.h`):

- **Touch-Pads seitlich:** GPIO 6 und 7. Das sind ESP32-Touch-Kanäle, dafür brauchst du nur eine Kupferfläche.
- **IR-LEDs:** GPIO 9 und 14, jeweils über einen Transistor (z. B. BC337 oder 2N2222), nicht direkt am Pin.
- **Echte Tasten:** ein PCF8575 an P3/P4 (SDA 17, SCL 18), wie bei der 2,8"-Fernbedienung.

## Nächste Schritte

1. Echte Tasten über den PCF8575, damit man blind bedienen kann
2. Seitliche Touch-Pads, z. B. für Lautstärke
3. Geräteliste vom Hub laden (Hub-Sync wie in `../client`)
4. Hintergrundlicht dimmen und Akkuanzeige über GPIO 5
5. Eigene kleine Spiele (Snake, Pong) und Spielstände für NES

## Quellen

- [done.land: Guition JC3248W535](https://done.land/components/microcontroller/families/esp/esp32/developmentboards/esp32-s3/guitionjc3248w535/)
- [atomic14: Guition JC3248W535](https://www.atomic14.com/esp32/boards/guition-jc3248w535/)
- [Spotpear-Forum: Pins JC3248W535](https://spotpear.com/index/forum/detail/id/487.html)
- [LVGL-Forum: AXS15231B-Treiber](https://forum.lvgl.io/t/jc3248w535-axs15231b-driver/18707)
