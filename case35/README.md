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

Gehäuse 72 × 180 mm, alle Ecken und Kanten rund. Dicke 18 mm am Display, 21,5 mm bei den Tasten (die Rückwand ist ein flacher Keil). Zwei Hälften:

### Oberschale (`stl/oberschale.stl`, aus `oberschale.py`)

- **Drucken mit der Front nach unten**, ohne Stützen. Tiefe 13,5 mm, dazu 1,5 mm Steg an der Fuge.
- **Display eingelassen:** Tasche 62,6 × 95,1 mm für das Modul (12 mm dick). Vorn greift ein 1,5 mm breiter Rand über das Modul, das Fenster hat außen eine Fase.
- **Tasten:** Home, Menü, Power, Vol+, Vol−, Mute, Steuerkreuz, Zurück (B), Quelle (TCL) / Springen im Spiel. Alle Löcher liegen genau im 2,54-mm-Raster der Tasten-Platine (Bezug: Mitte OK-Taster).
- **Tasten-Platine:** Lochraster 25 × 23 Löcher (63,5 × 58,4 mm), einfach rechteckig zugeschnitten, mit 13 Tastern 6 × 6. Sie liegt auf 4 Bolzen (5 mm hoch), oben stößt sie ans Display-Modul. Links und rechts klickt sie hinter 4 Rastnasen an federnden Stegen ein, Kleber ist nicht nötig. Dazu stützen Stege in Bolzenhöhe die Platine, damit sie plan aufliegt: von jedem Bolzen zur Ecke (mit Quersteg), oben mittig und links/rechts neben dem Steuerkreuz. Alle halten mindestens 2 mm Abstand zu den Tastenlöchern (Gummirand) und berühren keinen Taster. Vorschau: `stl/eckstege_vorschau.png`.
- **Piezo:** Ø 12 × 9 mm unten mittig zwischen den Schraubdomen in einem Ring auf der Front, Membran nach vorn. 3 Schallschlitze in der Front. Dafür bekommt die Platine unten mittig eine Aussparung von 5 Spalten × 2 Reihen.
- **IR an der Oberkante:** Die 2 TSAL6200 liegen mit ihrer Mitte genau auf der Fuge. Die Oberschale hat die untere Hälfte von Loch und Führung, die Unterschale bekommt die obere. Der Kragen (Ø 5,8) liegt an einem Absatz an, so schaut jede LED 2,5 mm heraus. Der Empfänger (7 × 8,5 × 5,5 mm) steht in einer U-Tasche: 2 Backen mit 7,0 mm Abstand und ein Anschlag hinten. Das Fenster ist 6,2 mm breit und reicht von 2,5 bis 10 mm über der Front. Vorschau: `stl/ir_kante_vorschau.png`.
- **USB-C:** sitzt jetzt mittig unten in der Rückwand (Einbau-Verlängerung, später Ladestation).
- **Verschraubung:** 4 Dome mit Sechskant-Tasche für M3-Muttern (oben 2 neben dem IR-Streifen, unten 2 ganz am Rand unter der Tasten-Platine). Mutter eindrücken, mit einem Tropfen Sekundenkleber sichern. Schrauben: M3-Senkkopf von hinten, Länge folgt mit der Rückwand.

### Bestückungsplan Tasten-Platine (`lochraster_plan.svg`, aus `make_lochraster_plan.py`)

A4-Blatt 1:1 mit Taster- und Lötseite, Schnittkante und einer Tabelle, in welche Löcher (Spalte/Reihe) die Beinchen jedes Tasters kommen. **Mit 100 % drucken** und den 50-mm-Balken nachmessen. Die Taster-Beinchen mit 3 Löchern Abstand zeigen nach oben/unten.

### Rückwand

Folgt: Keil (unten dicker), Senkungen für die M3-Schrauben, 4 Säulen mit Senkbohrung für die originalen M2 × 5 in die Messinghülsen des Moduls, Platz für einen flachen LiPo hinter den Tasten (bis 5 × 50 × 50 mm, z. B. 505050), USB-C mittig unten, Ein/Aus-Schalter links oben.

Vorschaubild neu erzeugen: `python render_preview.py stl/oberschale.stl stl/oberschale_vorschau.png` (braucht matplotlib).
