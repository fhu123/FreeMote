# Gehäuse FreeMote 3.5" (case35)

Druckteile für die Fernbedienung mit dem Guition JC3248W535C und der Gummimatte einer alten TV-Box-Fernbedienung (STL-19). Alle Teile entstehen aus `make_parts.py`. Ändere oben im Skript die Maße und führe es neu aus:

```
pip install manifold3d numpy
python make_parts.py
```

Die STL-Dateien landen in `stl/`.

## Schritt 1: Toleranz-Streifen (`stl/toleranz_test.stl`)

Jede Lochform gibt es in drei Größen. Die kleinen Punkte unter jedem Loch zeigen das Spiel an:

| Punkte | Spiel |
|---|---|
| • | +0,2 mm |
| •• | +0,4 mm |
| ••• | +0,6 mm |

Drück die Gummimatte von unten durch die Löcher. Das richtige Loch ist das kleinste, in dem die Taste **sauber gleitet und nicht klemmt**, ohne zu wackeln. Diesen Wert trägst du im Skript bei `TOLERANCE` ein.

Prüfe dabei auch die Höhe: Die Tasten sollen bei 2 mm Plattendicke etwa 1–1,5 mm herausschauen. Ist das nicht so, passt du `PLATE_T` an.

## Schritt 2: Tastenplatte (`stl/tastenplatte.stl`)

Die Positionen in `KEYS` sind **aus einem Foto geschätzt**. Miss mit dem Messschieber an der Matte nach (jeweils von Tastenmitte zu Tastenmitte):

1. Power ↔ Mute (geschätzt 22 mm)
2. Mitte Steuerkreuz ↔ Mitte zwischen Power/Mute (geschätzt 30 mm)
3. Mitte Steuerkreuz ↔ Reihe Home/Menü/Zurück (geschätzt 29,3 mm)
4. Home ↔ Zurück (geschätzt 22 mm)
5. Mitte Steuerkreuz ↔ Vol+ / Vol− / Maus (geschätzt 44,5 / 58,8 / 73,2 mm)

## Schritt 3: Gehäuse

Ergebnis Toleranztest (steht in `make_parts.py` bei `TOL`): rund +0,4 mm, länglich +0,6 mm, Steuerkreuz +0,4 mm. An der Innenseite (letzte Druckschicht) ist jedes Loch auf 0,3 mm Tiefe 0,3 mm größer.

Gehäuse 72 × 175 × 18 mm, alle Ecken und Kanten rund. Zwei Hälften:

### Oberschale (`stl/oberschale.stl`, aus `oberschale.py`)

- **Drucken mit der Front nach unten**, ohne Stützen. Tiefe 13,5 mm, dazu 1,5 mm Steg an der Fuge.
- **Display eingelassen:** Tasche 62,6 × 95,1 mm für das Modul (12 mm dick). Vorn greift ein 1,5 mm breiter Rand über das Modul, das Fenster hat außen eine Fase.
- **Tasten:** Home, Menü, Power, Vol+, Vol−, Mute, Steuerkreuz, Zurück (B), Springen (A).
- **IR an der Oberkante:** 2 Löcher Ø 5,3 für die TSAL6200 und in der Mitte ein Fenster 7 × 5,5 mm für den Empfänger. Alle liegen flach auf einem Lochraster-Streifen 40 × 10 mm. Der Streifen liegt auf 2 Haltern auf (9,5 mm über der Front), die Rückwand drückt ihn fest.
- **USB-C:** Ausschnitt 9,4 × 3,6 mm mittig unten für eine Einbau-Verlängerung.
- **Verschraubung:** 4 Dome mit Sechskant-Tasche für M3-Muttern (oben 2 neben dem IR-Streifen, unten 2 neben USB). Mutter eindrücken, mit einem Tropfen Sekundenkleber sichern. Schrauben: M3-Senkkopf 10–12 mm von hinten.

### Rückwand

Folgt: flach, 4,5 mm, Senkungen für die M3-Schrauben, 4 Säulen mit Senkbohrung für die originalen M2 × 5 in die Messinghülsen des Moduls, Platz für LiPo 503450 hinter den Tasten, Ein/Aus-Schalter links oben, Lautsprecher Ø 12.

Vorschaubild neu erzeugen: `python render_preview.py stl/oberschale.stl stl/oberschale_vorschau.png` (braucht matplotlib).
