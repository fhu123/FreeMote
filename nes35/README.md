# FreeMote NES (nes35)

Ein NES-Emulator für das Guition JC3248W535C. Er läuft als eigene Firmware und wird von der Fernbedienung (`../client35`) aus gestartet. Die Spiele liest er von der SD-Karte.

Der NES-Kern ist [nofrendo](https://github.com/moononournation/arduino-nofrendo) (LGPL). Bild, Touch-Gamepad, Ton und Spieleauswahl sind hier für das Board neu geschrieben.

## So funktioniert's

```
Fernbedienung ──"NES" antippen──▶ kopiert /games/nes.bin in den 2. App-Bereich ──▶ Neustart
NES-Emulator  ──Spieleliste──▶ Spiel läuft ──"=" → Fernbedienung──▶ Neustart in die Fernbedienung
```

Beim ersten Start dauert das Kopieren etwa 10 Sekunden. Danach erkennt die Fernbedienung, dass dieselbe `nes.bin` schon im Flash liegt, und startet sofort um.

## SD-Karte vorbereiten (FAT32)

```
SD-Karte
└── games
    ├── nes.bin          ← diese Firmware (siehe unten)
    └── nes
        ├── spiel1.nes
        └── spiel2.nes
```

Lege nur ROMs von Spielen auf die Karte, die du selbst besitzt, oder freie Homebrew-Spiele.

## nes.bin bauen

Klicke in VS Code im Ordner `nes35` auf **Build** (nicht Upload), oder im Terminal:

```
cd "D:\GitHub\FreeMote 3.5 inch\nes35"
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run
```

Kopiere danach `nes35\.pio\build\nes35\firmware.bin` als **`nes.bin`** in den Ordner `games` auf der SD-Karte.

## Steuerung

```
┌──────────────────────────────┐
│                              │
│         NES-Bild             │  320×300 (1,25-fach)
│                              │
├──────────────────────────────┤
│              [SEL][START][=] │
│    ▲                    (A)  │
│  ◀   ▶             (B)       │
│    ▼                         │
└──────────────────────────────┘
```

- Zwei Finger gleichzeitig gehen, z. B. „rechts“ halten und A drücken.
- **=** öffnet das Pausenmenü: **Weiterspielen** oder **Fernbedienung**.
- **Notausgang:** Halte beim Einschalten bzw. Reset die **BOOT**-Taste gedrückt, dann geht es direkt zurück zur Fernbedienung.
- Die Lautstärke steht in `src/sound.cpp` (`volume`, 0 bis 8).

## Bekannte Grenzen

- Spielstände werden noch nicht gespeichert.
- Mapper, die nofrendo nicht kennt, laufen nicht. Die meisten bekannten Spiele gehen.
- Das Bild wird nur geschickt, wenn das Display fertig ist. Bei Bedarf werden Bilder ausgelassen, das Spiel läuft aber immer in Originalgeschwindigkeit.
