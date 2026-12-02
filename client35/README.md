# FreeMote 3.5" (client35)

Die zweite FreeMote-Fernbedienung für das Board **Guition JC3248W535C**: ESP32-S3 mit 16 MB Flash, 8 MB PSRAM und einem 3,5"-Touchdisplay (320×480). Sie sendet **selbst IR** und lernt Codes von alten Fernbedienungen an. Ein Hub ist nicht nötig. Den alten FreeMote-Hub kann sie optional für BLE-Geräte nutzen.

## Stand

- Display (AXS15231B über QSPI, LVGL 8.4 im Full-Refresh-Modus) und Touch (I2C `0x3B`) laufen.
- Das WLAN richtest du am Bildschirm ein. Die Uhrzeit kommt per NTP aus dem Internet.
- **Geräte-Kacheln** mit Name, Farbe und Typ (IR, HYBRID, BLE), im selben Format wie beim Hub (`devices.json`, `codes.json`).
- **IR senden** über die LED an GPIO 9 und **IR anlernen** über den Empfänger an GPIO 15 (IRremoteESP8266). Unbekannte Protokolle speichert sie als Roh-Signal.
- Spiele: NES-Emulator von der SD-Karte (siehe unten).
- **Webinterface** (Kachel WEB): Spiele hochladen, Codes sichern und importieren.

Bildschirm (Hochformat):

```
 12:34                           WLAN
 [ TV ] [ Apple TV ] [ Soundbar ] [+]    ← Geräte-Kacheln
 [ Power ]   [ ✎ Lernen ]   [ Mute ]
 [VOL +]       [ ▲ ]        [CH +]
           [◀] [OK] [▶]
 [VOL −]       [ ▼ ]        [CH −]
 [ ◀ Zurück ]        [ ⌂ Home ]
 [Menü] [Netflix] [Prime] [▶ Spiele]
       TV: Taste 20 per IR
```

- **Kachel antippen:** Gerät auswählen. Alle Tasten gehen dann an dieses Gerät.
- **Kachel lange drücken:** Name, Farbe und Typ ändern, Tasten anlernen, Codes erzeugen oder das Gerät löschen.
- **+** legt ein neues Gerät an.
- Beim ersten Start gibt es drei Beispielgeräte: TV, Apple TV und Soundbar.
- Vol±, CH± und die Pfeile wiederholen sich, solange du sie gedrückt hältst.

## IR anschließen

```
GPIO 9 ── 1 kΩ ── Basis  NPN (BC337 / 2N2222)
                  Emitter ── GND
                  Kollektor ── IR-LED 2 (K) ── IR-LED 1 ── 22 Ω ── 5 V
                               (zwei LEDs in Reihe, Anode Richtung 5 V)

IR-Empfänger TSOP38238 / VS1838B:  OUT ── GPIO 15,  VCC ── 3,3 V,  GND ── GND
```

Mit nur einer LED nimmst du 33 Ω statt 22 Ω. GPIO 9 und 15 liegen am Stecker **P2**.

## Tasten anlernen

1. Tippe auf **✎ Lernen** (oder halte die Kachel gedrückt → **Tasten anlernen**).
2. Die erste Taste ohne Code ist schon ausgewählt, z. B. „Power“. Richte die alte Fernbedienung auf den IR-Empfänger und drück die Taste.
3. Steht dort „Signal empfangen“, tippe auf **Testen**, um es auszuprobieren, und dann auf **Speichern**. Danach ist automatisch die nächste Taste dran.
4. Tasten mit ✓ haben schon einen Code. Antippen, dann kannst du ihn testen, neu anlernen oder löschen.

**Apple TV:** Die Siri Remote sendet kein IR, deshalb kannst du von ihr nichts anlernen. Halte die Apple-TV-Kachel gedrückt und tippe auf **Codes erzeugen**. Die FreeMote vergibt dann eigene Codes für alle Tasten. Starte danach am Apple TV unter *Einstellungen → Fernbedienungen und Geräte → Fernbedienung lernen* das Anlernen und drück die Tasten der FreeMote.

**Typen:**
- **IR:** Die FreeMote sendet selbst. Das ist der Standard.
- **HYBRID:** IR, wenn ein Code angelernt ist, sonst über den Hub.
- **BLE:** immer über den Hub (z. B. Fire TV). Nur in diesen beiden Fällen sucht die FreeMote überhaupt nach dem Hub.

## Spiele

**Spiele** öffnet einen eigenen Bildschirm mit Kacheln:

- **NES:** Startet den NES-Emulator von der SD-Karte (`/games/nes.bin`, siehe [`../nes35`](../nes35/README.md)). Beim ersten Mal wird er in den zweiten App-Bereich im Flash kopiert (ca. 10 Sekunden), danach startet er sofort. Im Emulator geht es über **=** → **Fernbedienung** zurück.
- **Snake, Pong:** Platzhalter, die Spiele kommen später.
- **Von SD-Karte neu einlesen:** Listet Dateien im Ordner `/games` auf. Eine `.bin`-Datei startest du durch Antippen (Launcher).

So funktioniert der Launcher: Der ESP32 kann Programme nicht direkt von der SD-Karte ausführen. Deshalb kopiert die Fernbedienung die `.bin` in den zweiten App-Bereich (`app1` in `default_16MB.csv`) und startet neu. Es läuft immer nur ein Programm, keins nimmt dem anderen RAM weg. Notausgang im Emulator: Beim Einschalten die BOOT-Taste halten.

Hinweis zu den Spieldateien: Für Doom gibt es mit **Freedoom** eine freie WAD-Datei. ROMs von kommerziellen Spielen wie Donkey Kong darfst du nur von Modulen nutzen, die du selbst besitzt.

## Webinterface

Oben in der Statuszeile tippst du auf **WEB** und schaltest den Webserver ein. Die Fernbedienung zeigt die Adresse (z. B. `http://192.168.1.50/` oder `http://freemote.local/`) und einen QR-Code, den du mit dem Handy scannst. Das funktioniert nur im selben WLAN. Danach schaltest du den Webserver wieder aus, das spart Akku und Speicher. Nach einem Neustart ist er immer aus.

Im Browser kannst du:

- **Spiele hochladen:** Ordner `/games` (Emulatoren als `.bin`) oder `/games/nes` (NES-ROMs) wählen und die Dateien hineinziehen. Löschen geht auch.
- **Geräte und Codes sichern:** `devices.json` und `codes.json` herunterladen.
- **Importieren:**
  - `devices.json` vom Hub ersetzt die Geräteliste.
  - `codes.json` vom Hub ergänzt die Codes.
  - Eine **Geräte-Vorlage** legt ein neues Gerät mit allen Codes an.
- **Geräte löschen.**

Die IR-Codes bleiben im internen Flash. Dadurch funktioniert die Fernbedienung auch ohne SD-Karte. Steckt eine Karte, legt sie nach jeder Änderung eine Kopie in `/freemote/backup/` ab.

### Geräte-Vorlagen

Im Ordner [`vorlagen`](vorlagen) liegen fertige Vorlagen zum Importieren:

- **`tcl_google_tv.json`:** TCL-Fernseher mit Google TV. TCL nutzt das RCA-Protokoll, das die IR-Bibliothek nicht kennt. Deshalb stehen die Codes als Roh-Signal drin. Sie stammen aus der Flipper-IRDB (TCL 43S446, die Taste „Quelle“ aus TCL 40S615). Klappt eine Taste nicht, lernst du sie einfach neu an. Erzeugt wird die Datei mit `python tools/make_tcl_template.py`.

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
| IR-LED (über Transistor) / IR-Empfänger | 9 / 15 (Stecker P2) |
| **Frei auf Stecker P2** | 6, 7, 16, 14 (46 nur mit Vorsicht, ist ein Strapping-Pin) |
| **Frei auf P3/P4 (QWIIC)** | 17, 18 |

Diese Pins sind für die nächsten Schritte vorgesehen (siehe `include/pins.h`):

- **Touch-Pads seitlich:** GPIO 6 und 7. Das sind ESP32-Touch-Kanäle, dafür brauchst du nur eine Kupferfläche.
- **Echte Tasten:** ein PCF8575 an P3/P4 (SDA 17, SCL 18), wie bei der 2,8"-Fernbedienung.

## Nächste Schritte

1. Echte Tasten über den PCF8575 (Platine einer alten Fernbedienung als Matrix, mit Lern-Modus)
2. Seitliche Touch-Pads, z. B. für die Lautstärke
3. Hintergrundlicht dimmen und Akkuanzeige über GPIO 5
4. Eigene kleine Spiele (Snake, Pong) und Spielstände für NES

## Quellen

- [done.land: Guition JC3248W535](https://done.land/components/microcontroller/families/esp/esp32/developmentboards/esp32-s3/guitionjc3248w535/)
- [atomic14: Guition JC3248W535](https://www.atomic14.com/esp32/boards/guition-jc3248w535/)
- [Spotpear-Forum: Pins JC3248W535](https://spotpear.com/index/forum/detail/id/487.html)
- [LVGL-Forum: AXS15231B-Treiber](https://forum.lvgl.io/t/jc3248w535-axs15231b-driver/18707)
