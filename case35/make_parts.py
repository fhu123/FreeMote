# ============================================================
# FreeMote 3.5" – Druckteile fuer die Tasten (Gummimatte STL-19)
#
# Erzeugt im Ordner stl/:
#   toleranz_test.stl     Teststreifen: jede Lochform in 3 Groessen
#   tastenplatte.stl      Abdeckplatte mit allen Tasten der Matte (alt)
#   oberschale.stl        Obere Gehaeusehaelfte (Display + Tasten)
#
# Aufruf:  python make_parts.py
# Braucht: pip install manifold3d numpy
# Alle Masse in Millimetern. Hier oben anpassen, dann neu ausfuehren.
# ============================================================
import os
import struct

import numpy as np
from manifold3d import CrossSection, JoinType

# --- Tasten der Gummimatte (gemessen) ------------------------
ROUND_D   = 8.3     # runde Tasten (Power, Mute, Home, Menue, Zurueck)
OBLONG_W  = 5.0     # laengliche Tasten (Vol+, Vol-, Maus): Breite
OBLONG_H  = 10.0    #                                       Hoehe
DPAD_D    = 31.5    # Steuerkreuz aussen

# --- Druck ---------------------------------------------------
PLATE_T   = 2.0     # Plattendicke. Tasten muessen ca. 1-1,5 mm herausschauen!
TOLERANCE = 0.4     # nur noch fuer den Teststreifen-Standard
# Ergebnis Toleranztest (Spiel je Lochform):
TOL = {"round": 0.4, "oblong": 0.6, "dpad": 0.4}
# Kleine Stufe an der Innenseite (= letzte Druckschicht, Front liegt auf dem
# Druckbett): Loch dort etwas groesser, damit nichts am Rand haengt.
RELIEF_D  = 0.3     # so viel groesser (Durchmesser)
RELIEF_H  = 0.3     # so tief (ca. 1-2 Schichten)
TEST_TOLS = [0.2, 0.4, 0.6]   # Groessen im Teststreifen (1, 2, 3 Punkte)
SEG       = 96      # Rundheit der Kreise

# --- Tastenplatte: Positionen relativ zur Mitte des Steuerkreuzes
# x nach rechts, y nach oben. GESCHAETZT aus dem Foto der Matte (Massstab
# ueber den Steuerkreuz-Durchmesser) – bitte mit dem Messschieber pruefen!
KEYS = [
    # name,      form,     x,     y
    ("power",   "round",  -11.0,  30.0),
    ("mute",    "round",   11.0,  30.0),
    ("dpad",    "dpad",     0.0,   0.0),
    ("home",    "round",  -11.0, -29.3),
    ("menu",    "round",    0.0, -29.3),
    ("back",    "round",   11.0, -29.3),
    ("vol_up",  "oblong",   0.0, -44.5),
    ("vol_dn",  "oblong",   0.0, -58.8),
    ("mouse",   "oblong",   0.0, -73.2),
]
PLATE_W      = 42.0   # Breite der Tastenplatte
PLATE_TOP    = 38.0   # Oberkante (y)
PLATE_BOTTOM = -81.0  # Unterkante (y)
CORNER_R     = 4.0

# ------------------------------------------------------------
def circle(d):
    return CrossSection.circle(d / 2, SEG)

def stadium(w, h):
    """Laengliche Taste: Rechteck mit halbrunden Enden (senkrecht)."""
    r = w / 2
    c = CrossSection.circle(r, SEG)
    off = max(h / 2 - r, 0)
    return (c.translate([0, off]) + c.translate([0, -off])).hull()

def rounded_rect(w, h, r):
    core = CrossSection.square([w - 2 * r, h - 2 * r], center=True)
    return core.offset(r, JoinType.Round, 2.0, SEG)

def key_hole(form, tol=None):
    if tol is None:
        tol = TOL[form]
    if form == "round":
        return circle(ROUND_D + tol)
    if form == "oblong":
        return stadium(OBLONG_W + tol, OBLONG_H + tol)
    if form == "dpad":
        return circle(DPAD_D + tol)
    raise ValueError(form)

def save_stl(manifold, path):
    mesh = manifold.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3].astype(np.float32)
    t = np.asarray(mesh.tri_verts)
    with open(path, "wb") as f:
        f.write(b"FreeMote 3.5 case35".ljust(80, b" "))
        f.write(struct.pack("<I", len(t)))
        for a, b, c in t:
            p0, p1, p2 = v[a], v[b], v[c]
            n = np.cross(p1 - p0, p2 - p0)
            ln = np.linalg.norm(n)
            n = n / ln if ln > 0 else n
            f.write(struct.pack("<12fH", *n, *p0, *p1, *p2, 0))
    print(f"  {os.path.basename(path)}: {len(t)} Dreiecke")

# ------------------------------------------------------------
def toleranz_test():
    """Reihe 1: rund + laenglich, Reihe 2: Steuerkreuz. Je 3 Groessen.
    Kleine Punkte unter jedem Loch: 1 Punkt = +0,2  2 = +0,4  3 = +0,6 mm."""
    base = rounded_rect(120, 80, 4).translate([0, -4])
    holes = []

    def dots(x, y, n):
        for i in range(n):
            holes.append(circle(1.4).translate([x + (i - (n - 1) / 2) * 2.4, y]))

    for i, tol in enumerate(TEST_TOLS):
        x = -50 + i * 15
        holes.append(key_hole("round", tol).translate([x, 24]))
        dots(x, 15, i + 1)
    for i, tol in enumerate(TEST_TOLS):
        x = 8 + i * 15
        holes.append(key_hole("oblong", tol).translate([x, 24]))
        dots(x, 13.5, i + 1)
    for i, tol in enumerate(TEST_TOLS):
        x = -38 + i * 38
        holes.append(key_hole("dpad", tol).translate([x, -12]))
        dots(x, -31, i + 1)

    shape = base
    for h in holes:
        shape = shape - h
    return shape.extrude(PLATE_T)

def tastenplatte():
    h = PLATE_TOP - PLATE_BOTTOM
    base = rounded_rect(PLATE_W, h, CORNER_R).translate([0, (PLATE_TOP + PLATE_BOTTOM) / 2])
    shape = base
    for name, form, x, y in KEYS:
        shape = shape - key_hole(form, TOLERANCE).translate([x, y])
    return shape.extrude(PLATE_T)

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stl")
    os.makedirs(out, exist_ok=True)
    print("Erzeuge STL-Dateien ...")
    save_stl(toleranz_test(), os.path.join(out, "toleranz_test.stl"))
    save_stl(tastenplatte(), os.path.join(out, "tastenplatte.stl"))
    print("Fertig:", out)
