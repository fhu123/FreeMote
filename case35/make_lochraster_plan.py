"""1:1-Bestueckungsplan fuer die Tasten-Lochrasterplatine (A4, SVG).

Liest Raster, Tasten und Stuetzen aus oberschale.py, damit Plan und
Gehaeuse immer zusammenpassen. Ausdrucken mit 100 % (nicht "an Seite
anpassen"), dann mit dem 50-mm-Balken nachmessen.

    python make_lochraster_plan.py   ->  lochraster_plan.svg
"""
import os

from oberschale import (PITCH, KEY_GRID, PILLARS, BOARD_COLS, BOARD_ROWS,
                        BOARD_W, BOARD_H, BOARD_LEFT, BOARD_TOP,
                        NOTCH_COLS, NOTCH_ROWS)

# Pfeil-Taster des Steuerkreuzes: 5 Loecher (12,7 mm) um die OK-Mitte
DPAD_SWITCHES = [
    ("dpad_ok", 0, 0), ("dpad_up", 0, -5), ("dpad_dn", 0, 5),
    ("dpad_l", -5, 0), ("dpad_r", 5, 0),
]
LABEL = {
    "power":   "Power | Spiel: Springen",
    "home":    "Home | Spiel: Start",
    "menu":    "Menue | Spiel: Pause",
    "vol_up":  "Lauter",
    "vol_dn":  "Leiser",
    "mute":    "Mute | Spiel: Select",
    "back":    "Zurueck | Spiel: B",
    "input":   "Quelle (TCL) | Spiel: Springen",
    "dpad_ok": "OK | A",
    "dpad_up": "Hoch (lang: CH+)",
    "dpad_dn": "Runter (lang: CH-)",
    "dpad_l":  "Links",
    "dpad_r":  "Rechts",
}
SHORT = {"power": "PWR", "home": "HOME", "menu": "MENUE", "vol_up": "VOL+",
         "vol_dn": "VOL-", "mute": "MUTE", "back": "ZURUECK", "input": "QUELLE",
         "dpad_ok": "OK", "dpad_up": "HOCH", "dpad_dn": "RUNTER",
         "dpad_l": "LINKS", "dpad_r": "RECHTS"}

FONT = 'font-family="Arial, sans-serif"'
STYLE = {
    "h":    f'{FONT} font-size="4.2" font-weight="bold" text-anchor="middle"',
    "hs":   f'{FONT} font-size="4.2" font-weight="bold"',
    "big":  f'{FONT} font-size="6" font-weight="bold"',
    "p":    f'{FONT} font-size="3.3"',
    "n":    f'{FONT} font-size="2.2" text-anchor="middle" fill="#555"',
    "t":    f'{FONT} font-size="1.9" font-weight="bold" text-anchor="middle" fill="#a33"',
    "cut":  'fill="#fbf6e9" stroke="#d00" stroke-width="0.35" stroke-dasharray="2 1"',
    "hole": 'fill="#bbb"',
    "sw":   'fill="none" stroke="#222" stroke-width="0.3"',
    "act":  'fill="none" stroke="#222" stroke-width="0.2"',
    "leg":  'fill="#222"',
    "notch": 'fill="white" stroke="#d00" stroke-width="0.35" stroke-dasharray="2 1"',
    "pil":  'fill="#cde" fill-opacity="0.8" stroke="#36a" stroke-width="0.25"',
}

SW = 6.0          # Taster 6x6
C0 = round(-BOARD_LEFT / PITCH - 0.5)   # Spalte der OK-Mitte (0-basiert)
R0 = -BOARD_TOP / PITCH - 0.5          # Reihe der OK-Mitte (liegt zwischen 2 Reihen)


def switches():
    out = []
    for n, f, gx, gy in KEY_GRID:
        if n == "dpad":
            out += DPAD_SWITCHES
        else:
            out.append((n, gx, gy))
    return out


def legs(gx, gy):
    """Loecher (Spalte, Reihe), 1-basiert, Blick auf die Tasterseite."""
    c, r = C0 + gx, R0 + gy
    return [(int(c + dc) + 1, int(r + dr) + 1) for dc in (-1, 1) for dr in (-1.5, 1.5)]


def board_svg(ox, oy, mirror, title):
    """Platine mit Ursprung (linke obere Kante) bei ox, oy in mm."""
    s = []
    def X(col_f):           # col_f: 0-basierte Spalte (auch Bruch)
        x = (col_f + 0.5) * PITCH
        return ox + (BOARD_W - x if mirror else x)
    def Y(row_f):
        return oy + (row_f + 0.5) * PITCH

    s.append(f'<text x="{ox + BOARD_W / 2:.2f}" y="{oy - 9:.2f}" class="h">{title}</text>')
    # Schnittkante
    s.append(f'<rect x="{ox}" y="{oy}" width="{BOARD_W:.2f}" height="{BOARD_H:.2f}" '
             f'class="cut"/>')
    # Loecher
    for c in range(BOARD_COLS):
        for r in range(BOARD_ROWS):
            s.append(f'<circle cx="{X(c):.2f}" cy="{Y(r):.2f}" r="0.45" class="hole"/>')
    # Nummern (jede 5. und die Mitte)
    for c in range(BOARD_COLS):
        n = c + 1
        if n in (1, 5, 10, C0 + 1, 15, 20, BOARD_COLS):
            s.append(f'<text x="{X(c):.2f}" y="{oy - 1.6:.2f}" class="n">{n}</text>')
    for r in range(BOARD_ROWS):
        n = r + 1
        if n in (1, 5, 10, 15, 20, BOARD_ROWS):
            xx = ox - 2.2 if not mirror else ox + BOARD_W + 2.2
            s.append(f'<text x="{xx:.2f}" y="{Y(r) + 0.9:.2f}" class="n">{n}</text>')
    # Aussparung fuer den Piezo (unten mittig)
    xa, xb = sorted((X(C0 - NOTCH_COLS / 2), X(C0 + NOTCH_COLS / 2)))
    ya = Y(BOARD_ROWS - NOTCH_ROWS - 0.5)
    s.append(f'<rect x="{xa:.2f}" y="{ya:.2f}" width="{xb - xa:.2f}" '
             f'height="{oy + BOARD_H - ya + 0.2:.2f}" class="notch"/>')
    s.append(f'<text x="{(xa + xb) / 2:.2f}" y="{ya + 3.2:.2f}" class="t">Piezo</text>')
    # Stuetzen (liegen auf der Tasterseite an)
    for gx, gy in PILLARS:
        cx, cy = X(C0 + gx), Y(R0 + gy)
        s.append(f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="2.5" class="pil"/>')
        s.append(f'<text x="{cx:.2f}" y="{cy + 0.8:.2f}" class="t">Stuetze</text>')
    # Taster
    for name, gx, gy in switches():
        cx, cy = X(C0 + gx), Y(R0 + gy)
        s.append(f'<rect x="{cx - SW / 2:.2f}" y="{cy - SW / 2:.2f}" width="{SW}" '
                 f'height="{SW}" rx="0.6" class="sw"/>')
        if not mirror:
            s.append(f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="1.75" class="act"/>')
        for col, row in legs(gx, gy):
            s.append(f'<circle cx="{X(col - 1):.2f}" cy="{Y(row - 1):.2f}" r="0.8" '
                     f'class="leg"/>')
        s.append(f'<text x="{cx:.2f}" y="{cy + SW / 2 + 1.9:.2f}" class="t">'
                 f'{SHORT[name]}</text>')
    return "\n".join(s)


def svg():
    W, H = 210, 297
    gap = 18
    ox1 = (W - 2 * BOARD_W - gap) / 2
    ox2 = ox1 + BOARD_W + gap
    oy = 50
    s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" '
         f'viewBox="0 0 {W} {H}">',          f'<rect width="{W}" height="{H}" fill="white"/>',
         '<text x="15" y="17" class="big">FreeMote 3,5" - Tasten-Lochraster 1:1</text>',
         f'<text x="15" y="24" class="p">Zuschnitt: {BOARD_COLS} x {BOARD_ROWS} Loecher '
         f'= {BOARD_W:.1f} x {BOARD_H:.1f} mm. Rot gestrichelt = Schnittkante '
         f'(mitten zwischen den Loechern).</text>',
         '<text x="15" y="29" class="p">Mit 100 % drucken, dann den 50-mm-Balken unten '
         f'nachmessen. Spalte {C0 + 1} = Mitte (OK).</text>',
         board_svg(ox1, oy, False, "Tasterseite (zeigt zur Front)"),
         board_svg(ox2, oy, True, "Loetseite (gespiegelt)")]

    # Massstab
    y = oy + BOARD_H + 12
    s.append(f'<line x1="15" y1="{y}" x2="65" y2="{y}" stroke="black" stroke-width="0.5"/>')
    for x in (15, 65):
        s.append(f'<line x1="{x}" y1="{y - 2}" x2="{x}" y2="{y + 2}" stroke="black" '
                 f'stroke-width="0.4"/>')
    s.append(f'<text x="70" y="{y + 1.2}" class="p">50 mm</text>')

    # Tabelle
    y += 12
    s.append(f'<text x="15" y="{y}" class="hs">'
             'Taster-Beinchen (Spalte/Reihe, Blick auf die Tasterseite, '
             'oben links = 1/1)</text>')
    y += 6
    for name, gx, gy in switches():
        l = legs(gx, gy)
        cols = sorted({c for c, _ in l})
        rows = sorted({r for _, r in l})
        s.append(f'<text x="15" y="{y}" class="p">{LABEL[name]}</text>')
        s.append(f'<text x="100" y="{y}" class="p">Spalten {cols[0]} + {cols[1]}, '
                 f'Reihen {rows[0]} + {rows[1]}</text>')
        y += 5
    y += 3
    for line in [
        "Beinchen mit 3 Loechern Abstand zeigen nach oben/unten, mit 2 Loechern "
        "nach links/rechts.",
        "Blaue Kreise: hier liegt die Platine auf den Stuetzen der Oberschale - "
        "dort nichts aufloeten.",
        "Oben stoesst die Platine ans Display-Modul. Links und rechts klickt sie hinter "
        "4 Rastnasen ein.",
        "Kein Kleber noetig. Zum Herausnehmen die Stege leicht nach aussen druecken.",
        f"Unten mittig die Aussparung fuer den Piezo aussaegen ({NOTCH_COLS} Spalten x "
        f"{NOTCH_ROWS} Reihen).",
    ]:
        s.append(f'<text x="15" y="{y}" class="p">{line}</text>')
        y += 5
    s.append("</svg>")
    out = "\n".join(s)
    # Stile direkt als Attribute (manche Programme ignorieren <style>)
    for k, v in STYLE.items():
        out = out.replace(f'class="{k}"', v)
    return out


if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lochraster_plan.svg")
    with open(out, "w", encoding="utf-8") as f:
        f.write(svg())
    for name, gx, gy in switches():
        print(f"{name:8s}", legs(gx, gy))
    print("->", out)
