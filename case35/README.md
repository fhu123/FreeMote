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

Folgt, wenn die Tastenplatte passt.
