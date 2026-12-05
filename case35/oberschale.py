# ============================================================
# FreeMote 3.5" - Oberschale (vordere Gehaeusehaelfte)
#
# Erzeugt stl/oberschale.stl
# Druck: Front liegt auf dem Druckbett (z = 0), Waende wachsen nach oben.
# Alle Masse in mm. Koordinaten in der Planung: x = quer (0 = Mitte),
# y = von der Oberkante (IR-Seite) nach unten.
#
# Aufruf: python oberschale.py   (braucht manifold3d, numpy)
# ============================================================
import math
import os

from manifold3d import CrossSection, Manifold, JoinType

from make_parts import TOL, RELIEF_D, RELIEF_H, ROUND_D, OBLONG_W, OBLONG_H, DPAD_D, save_stl

SEG = 96

# --- Gehaeuse ------------------------------------------------
CASE_W   = 72.0     # Breite
CASE_L   = 180.0    # Laenge (v3: +5 mm, damit unten die Schraubdome frei liegen)
CASE_R   = 10.0     # Eckradius (Draufsicht)
TOP_H    = 13.5     # Tiefe der Oberschale (bis zur Trennfuge)
EDGE_R   = 3.0      # Rundung der Vorderkante
WALL     = 2.0      # Seitenwand
FRONT_T  = 2.0      # Frontplatte
LIP_H    = 1.5      # Steg an der Fuge (greift in die Rueckwand)
LIP_W    = 1.0

# --- Display-Modul JC3248W535 -------------------------------
MOD_W, MOD_L = 62.0, 94.5
MOD_CLR  = 0.3      # Spiel rundum
MOD_R    = 3.0
MOD_Y    = 17.0     # Oberkante Modul-Tasche (von der Gehaeuse-Oberkante)
LIP      = 1.5      # Rand, der vorne ueber das Modul greift
WIN_CHAMFER = 1.0   # Fase am Fenster (aussen)
FRAME_T  = 1.2      # Fuehrungsrahmen um das Modul
FRAME_H  = 6.0

# --- Tasten: alle im 2,54-mm-Raster der Lochraster-Platine --
# Bezugspunkt ist die Mitte des OK-Tasters (Mitte Steuerkreuz).
PITCH  = 2.54
DPAD_Y = 146.0 - PITCH + 2.0    # Mitte Steuerkreuz (v3: 2 mm tiefer)
# name, form, Loecher nach rechts, Loecher nach unten
KEY_GRID = [
    ("home",   "round",   -3, -10),
    ("menu",   "round",    3, -10),
    ("power",  "round",  -10,  -8),
    ("vol_up", "oblong", -10,  -3),
    ("vol_dn", "oblong", -10,   2),
    ("mute",   "round",  -10,   7),
    ("dpad",   "dpad",     0,   0),
    ("back",   "round",   10,  -4),
    ("input",  "round",   10,   3),   # Quelle (TCL) / Springen im Spiel
]
KEYS = [(n, f, gx * PITCH, DPAD_Y + gy * PITCH) for n, f, gx, gy in KEY_GRID]

# --- Lochraster-Platine mit den Tastern ---------------------
# Taster 6x6: Beinchen mit 3 Loechern Abstand zeigen nach oben/unten,
# mit 2 Loechern Abstand nach links/rechts. Dann liegt die Taster-Mitte
# waagerecht auf einer Lochspalte und senkrecht zwischen zwei Lochreihen.
BOARD_COLS  = 25                # Loecher quer (Spalte 13 = Mitte)
BOARD_ROWS  = 23                # Loecher hoch
BOARD_LEFT  = -(12 * PITCH + PITCH / 2)        # Kante links (rel. Mitte)
BOARD_TOP   = -(12.5 * PITCH + PITCH / 2)      # Kante oben
BOARD_W     = BOARD_COLS * PITCH
BOARD_H     = BOARD_ROWS * PITCH
PILLAR_H    = 5.0               # Bolzenhoehe ueber der Front-Innenseite
BOARD_Z     = 2.0 + PILLAR_H    # Bauteilseite der Platine (FRONT_T + Bolzen)
BOARD_CLR   = 0.3               # Spiel an den Fuehrungen
PILLARS     = [(-6, -6), (6, -6), (-6, 7), (6, 7)]   # 4 Bolzen (Loecher, Loecher)
PILLAR_D    = 5.0
PILLAR_HOLE = 1.7               # optional M2 selbstschneidend
GUIDE_T     = 1.2               # federnde Stege links/rechts (frei vor der Wand)
GUIDE_LEN   = 7.0
GUIDE_Y     = [117.5, 160.0]    # Mitte der Stege (oben, unten)
SNAP        = 0.4               # Rastnase ueber der Platine
BOARD_T     = 1.0               # Dicke Lochraster
# Eck-Stege: gerade Stege quer ueber jede Platinen-Ecke (45 Grad), so hoch
# wie die Bolzen. Die Platine liegt dann auch an den Ecken auf und kippt nicht.
# Zahl = Schenkel-Laenge ab der Ecke. Die Gummitasten brauchen rundum
# 2 mm Rand auf der Front, deshalb halten die Stege >= 2 mm Abstand zu
# den Loechern. Unten links (Plan, Blick von vorn) sitzt Mute zu nah an der
# Ecke: dort ein gerader Steg an der Unterkante zwischen Mute und Piezo.
RIB_W       = 1.6
CORNER_RIBS = {(-1, -1): 8.0, (1, -1): 8.0, (1, 1): 9.0}
EDGE_RIBS   = [(-22.0, -13.0)]   # x von..bis an der Platinen-Unterkante
# Verbindungs-Stege (Idee des Nutzers): von jedem Bolzen zur Ecke, dazu
# einer oben mittig zwischen Home/Menue und je einer links/rechts zwischen
# Steuerkreuz und Seitentasten. Mittellinien (Plan x, y), Breite RIB_W.
# Um Power und Mute herum laufen sie steiler zur Kante (2 mm Gummirand frei).
_BY = 146.0 - 2.54 + 2.0 + (-12.5 * 2.54 - 1.27)   # Platinen-Oberkante
_BB = _BY + 23 * 2.54                               # Platinen-Unterkante
SUPPORT_RIBS = [
    ((15.24, 130.22), (30.95, _BY + 0.8)),          # Bolzen -> Ecke (Back-Seite oben)
    ((15.24, 163.24), (30.95, _BB - 0.8)),          # Bolzen -> Ecke (Quelle-Seite unten)
    ((-15.24, 130.22), (-19.0, _BY + 0.8)),         # Bolzen -> Oberkante (neben Power)
    ((-19.0, _BY + 0.8), (-30.95, _BY + 0.8)),      # Oberkante bis Ecke
    ((-15.24, 163.24), (-19.5, _BB - 0.8)),         # Bolzen -> Unterkante (neben Mute)
    ((0.0, _BY + 0.8), (0.0, 121.0)),               # oben mittig
    ((18.9, 141.5), (18.9, 149.5)),                 # Steuerkreuz <-> Back/Quelle
    ((-18.9, 138.0), (-18.9, 150.0)),               # Steuerkreuz <-> Vol
]

# --- Verschraubung (M3 + Sechskantmutter) -------------------
POSTS    = [(-28.5, 8.0, 8.6), (28.5, 8.0, 8.6), (-14.0, 175.5, 8.0), (14.0, 175.5, 8.0)]
POST_D   = 8.6
SCREW_D  = 3.2
SCREW_Z  = 4.0      # Bohrung endet hier (nicht durch die Front)
NUT_AF   = 5.8      # Schluesselweite Tasche (Mutter 5,5)
NUT_H    = 2.6

# --- IR-Streifen an der Oberkante ---------------------------
# --- Piezo unten mittig (Membran nach vorn, Schlitze in der Front) ---
PZ_D      = 12.0    # Piezo 12 x 9 mm
PZ_Y      = 172.0   # Mitte (zwischen den unteren Schraubdomen)
PZ_RING_T = 1.2     # Ringwand
PZ_RING_H = 4.0
PZ_SLOTS  = [(-2.6, 6.0), (0.0, 8.0), (2.6, 6.0)]   # (y-Versatz, Laenge)
PZ_SLOT_W = 1.2
NOTCH_COLS, NOTCH_ROWS = 5, 2   # Aussparung in der Platine (Loecher)

IR_LED_X  = [-14.0, 14.0]
IR_LED_D  = 5.3     # Bohrung fuer TSAL6200 (Koerper 5,0)
LED_LEN   = 8.7     # TSAL6200 mit Kragen (Datenblatt 8,7 +-0,3)
LED_FL_D, LED_FL_T = 5.8, 1.0   # Kragen
LED_OUT   = 2.5     # so weit schaut die LED aus dem Gehaeuse
LED_Z     = 13.5    # = TOP_H: LED-Mitte liegt genau auf der Fuge
GUIDE_W   = 8.6     # Halbschalen-Fuehrung (Breite)
# Empfaenger (L 7 x H 8,5 x B 5,5): steht auf der Front, X zeigt nach aussen
RX_W, RX_D, RX_H = 7.0, 5.5, 8.5
RX_WIN_W  = 6.2     # Fenster etwas schmaler als die Diode (sie rutscht nicht durch)
RX_WIN_Z  = (2.5, 10.0)
RX_JAW_T  = 1.2

# USB-C sitzt jetzt in der Rueckwand (dort ist hinter der Platine Platz).

# ------------------------------------------------------------
def P(x, y):
    """Planungs-Koordinaten (Blick von vorn) -> Modell.
    Die Front liegt beim Druck unten, deshalb ist x gespiegelt."""
    return [-x, -y]

def rrect(w, h, r, cx=0.0, cy=0.0):
    r = min(r, w / 2 - 0.01, h / 2 - 0.01)
    core = CrossSection.square([w - 2 * r, h - 2 * r], center=True)
    return core.offset(r, JoinType.Round, 2.0, SEG).translate(P(cx, cy))

def outline(inset=0.0):
    return rrect(CASE_W - 2 * inset, CASE_L - 2 * inset, CASE_R - inset, 0, CASE_L / 2)

def slab(cs, z0, z1):
    return cs.extrude(z1 - z0).translate([0, 0, z0])

def hull_slices(slices):
    """slices: Liste (CrossSection, z). Konvexe Huelle aller Scheiben."""
    parts = [cs.extrude(0.001).translate([0, 0, z]) for cs, z in slices]
    return Manifold.batch_hull(parts)

def circle(d, x=0.0, y=0.0):
    return CrossSection.circle(d / 2, SEG).translate(P(x, y))

def key_shape(form, extra=0.0):
    if form == "round":
        return CrossSection.circle((ROUND_D + TOL["round"] + extra) / 2, SEG)
    if form == "dpad":
        return CrossSection.circle((DPAD_D + TOL["dpad"] + extra) / 2, SEG)
    w = OBLONG_W + TOL["oblong"] + extra
    h = OBLONG_H + TOL["oblong"] + extra
    c = CrossSection.circle(w / 2, SEG)
    off = h / 2 - w / 2
    return (c.translate([0, off]) + c.translate([0, -off])).hull()

# ------------------------------------------------------------
def oberschale():
    # Aussenkoerper mit gerundeter Vorderkante (Draufsicht ist konvex -> Huelle)
    sl = []
    n = 10
    for i in range(n + 1):
        t = math.pi / 2 * i / n
        inset = EDGE_R - EDGE_R * math.sin(t)
        z = EDGE_R - EDGE_R * math.cos(t)
        sl.append((outline(inset), z))
    sl.append((outline(0), TOP_H))
    body = hull_slices(sl)

    # Innenraum
    body -= slab(outline(WALL), FRONT_T, TOP_H + 1)

    # Steg an der Fuge (innen umlaufend)
    lip = outline(WALL - LIP_W) - outline(WALL)
    body += slab(lip, TOP_H, TOP_H + LIP_H)

    # --- Display ---
    mcy = MOD_Y + (MOD_L + 2 * MOD_CLR) / 2
    pocket = rrect(MOD_W + 2 * MOD_CLR, MOD_L + 2 * MOD_CLR, MOD_R, 0, mcy)
    frame = rrect(MOD_W + 2 * MOD_CLR + 2 * FRAME_T, MOD_L + 2 * MOD_CLR + 2 * FRAME_T,
                  MOD_R + FRAME_T, 0, mcy) - pocket
    body += slab(frame, FRONT_T, FRONT_T + FRAME_H) ^ slab(outline(WALL - 0.01), 0, TOP_H)
    # Rahmen unten auf Platinenhoehe kuerzen, damit die Platine bis ans Modul reicht
    btop = DPAD_Y + BOARD_TOP - BOARD_CLR
    body -= slab(rrect(BOARD_W + 2 * BOARD_CLR, 4.0, 0.01, 0, btop + 2.0), BOARD_Z - 0.3, TOP_H + 1)
    body -= slab(pocket, FRONT_T, TOP_H + 1)
    win_w, win_l = MOD_W - 2 * LIP, MOD_L - 2 * LIP
    win = Manifold.batch_hull([
        slab(rrect(win_w + 2 * WIN_CHAMFER, win_l + 2 * WIN_CHAMFER, MOD_R + WIN_CHAMFER, 0, mcy), -1, 0),
        slab(rrect(win_w, win_l, MOD_R, 0, mcy), WIN_CHAMFER, FRONT_T + 1),
    ])
    body -= win

    # --- Schraubdome mit Muttertasche ---
    hexr = NUT_AF / 2 / math.cos(math.pi / 6)
    for x, y, d in POSTS:
        post = slab(circle(d, x, y), FRONT_T - 0.01, TOP_H)
        body += post ^ slab(outline(0.5), 0, TOP_H)
        body -= slab(circle(SCREW_D, x, y), SCREW_Z, TOP_H + 1)
        nut = CrossSection.circle(hexr, 6).translate(P(x, y))   # Flanken zur Wand
        body -= slab(nut, TOP_H - NUT_H, TOP_H + LIP_H + 1)   # Steg dort ausgespart

    # --- Piezo: Ring auf der Front, Schallschlitze ---
    ring = circle(PZ_D + 0.3 + 2 * PZ_RING_T, 0, PZ_Y) - circle(PZ_D + 0.3, 0, PZ_Y)
    body += slab(ring, FRONT_T - 0.01, FRONT_T + PZ_RING_H) ^ slab(outline(WALL - 0.01), 0, TOP_H)
    body -= slab(circle(PZ_D + 0.3, 0, PZ_Y), FRONT_T, FRONT_T + PZ_RING_H + 1)
    for dy, ln in PZ_SLOTS:
        body -= slab(rrect(ln, PZ_SLOT_W, PZ_SLOT_W / 2 - 0.01, 0, PZ_Y + dy), -1, FRONT_T + 1)

    # --- Tasten ---
    for name, form, x, y in KEYS:
        body -= slab(key_shape(form).translate(P(x, y)), -1, FRONT_T + 1)
        body -= slab(key_shape(form, RELIEF_D).translate(P(x, y)), FRONT_T - RELIEF_H, FRONT_T + 1)

    # --- IR-Kante: 2 LEDs geteilt an der Fuge, Empfaenger in einer U-Tasche ---
    def ycyl(d, x, y0, y1, z):
        c = Manifold.cylinder(y1 - y0, d / 2, d / 2, SEG).rotate([90, 0, 0])
        return c.translate([-x, -y0, z])
    fl0 = LED_LEN - LED_OUT - LED_FL_T          # Kragen beginnt (ab Aussenkante)
    fl1 = fl0 + LED_FL_T + 0.2
    back = fl1 + 1.2
    for x in IR_LED_X:
        # untere Halbschale (die obere kommt in die Unterschale)
        g = slab(rrect(GUIDE_W, back - WALL + 0.01, 0.5, x, (WALL + back) / 2), LED_Z - GUIDE_W / 2, LED_Z)
        body += g
        body -= ycyl(IR_LED_D, x, -1, fl0 + 0.1, LED_Z)              # Bohrung, auch durch Wand + Steg
        body -= ycyl(LED_FL_D + 0.4, x, fl0, fl1, LED_Z)             # Sitz fuer den Kragen
        body -= slab(rrect(5.0, back - fl1 + 2, 0.01, x, (fl1 + back) / 2 + 1), LED_Z - 1.2, LED_Z + 5)  # Beinchen
    # Empfaenger: Fenster + Backen + Anschlag hinten
    wz0, wz1 = RX_WIN_Z
    body -= slab(rrect(RX_WIN_W, WALL * 2 + 0.02, 0.5, 0, 0), wz0, wz1)
    jl = RX_D + 0.2
    for s_ in (-1, 1):
        cx = s_ * (RX_W / 2 + RX_JAW_T / 2)
        body += slab(rrect(RX_JAW_T, jl + RX_JAW_T, 0.3, cx, WALL + (jl + RX_JAW_T) / 2 - 0.01),
                     FRONT_T - 0.01, FRONT_T + 7.0)
    body += slab(rrect(RX_W + 2 * RX_JAW_T, RX_JAW_T, 0.3, 0, WALL + jl + RX_JAW_T / 2),
                 FRONT_T - 0.01, FRONT_T + 4.0)

    # --- Lochraster-Platine: 3 Stuetzen + seitliche Fuehrungen oben ---
    # Unten stoppen die M3-Dome die Platine, oben das Display-Modul.
    for gx, gy in PILLARS:
        x, y = gx * PITCH, DPAD_Y + gy * PITCH
        body += slab(circle(PILLAR_D, x, y), FRONT_T - 0.01, BOARD_Z)
        body -= slab(circle(PILLAR_HOLE, x, y), FRONT_T + 1.0, BOARD_Z + 1)
    # Eck-Stege (eckig, ohne Rundung), 0,15 mm innerhalb der Platinen-Kante
    ex = BOARD_W / 2 - 0.15
    ey0 = DPAD_Y + BOARD_TOP + 0.15
    ey1 = DPAD_Y + BOARD_TOP + BOARD_H - 0.15
    for (sx, sy), a in CORNER_RIBS.items():
        cx, cy = sx * ex, (ey0 if sy < 0 else ey1)
        b = a - RIB_W * math.sqrt(2)
        pts = [(cx, cy - sy * b), (cx, cy - sy * a), (cx - sx * a, cy), (cx - sx * b, cy)]
        rib = CrossSection([[P(*p) for p in pts]])
        if rib.area() < 0.1:
            rib = CrossSection([[P(*p) for p in reversed(pts)]])
        body += slab(rib, FRONT_T - 0.01, BOARD_Z)
    for (ax_, ay_), (bx_, by_) in SUPPORT_RIBS:
        ln = math.hypot(bx_ - ax_, by_ - ay_)
        ang = math.degrees(math.atan2(-(by_ - ay_), -(bx_ - ax_)))   # Modell-Richtung
        r = CrossSection.square([ln + RIB_W, RIB_W], center=True).rotate(ang)
        r = r.translate(P((ax_ + bx_) / 2, (ay_ + by_) / 2))
        body += slab(r, FRONT_T - 0.01, BOARD_Z)
    for x0, x1 in EDGE_RIBS:
        r = rrect(x1 - x0, RIB_W, 0.01, (x0 + x1) / 2, ey1 - RIB_W / 2)
        body += slab(r, FRONT_T - 0.01, BOARD_Z)
    for gx, gy in PILLARS:                         # Bolzen-Loecher wieder frei
        body -= slab(circle(PILLAR_HOLE, gx * PITCH, DPAD_Y + gy * PITCH), FRONT_T + 1.0, BOARD_Z + 1)
    # Federnde Stege links/rechts mit Rastnase: Platine von hinten
    # eindruecken, sie klickt hinter der Nase ein.
    xe = BOARD_W / 2 + BOARD_CLR                       # Platinen-Kante
    zb = BOARD_Z + BOARD_T                             # Rueckseite Platine
    for s_ in (-1, 1):
        for gy in GUIDE_Y:
            g = slab(rrect(GUIDE_T, GUIDE_LEN, 0.3, s_ * (xe + GUIDE_T / 2), gy),
                     FRONT_T - 0.01, TOP_H)
            # Nase: Dreieck-Profil, unten waagerecht (haelt), oben schraeg
            prof = CrossSection([[(0, zb + 0.1), (SNAP, zb + 0.1), (0, TOP_H)]])
            nose = prof.extrude(GUIDE_LEN - 1).rotate([90, 0, 0])
            nose = nose.translate([0, (GUIDE_LEN - 1) / 2, 0])
            if s_ < 0:
                nose = nose.mirror([1, 0, 0])
            # Modell-x ist gespiegelt: Steg bei Plan-x = s_*xe liegt bei -s_*xe
            nose = nose.translate([-s_ * xe + (0.01 if s_ < 0 else -0.01), -gy, 0])
            body += g + nose

    return body

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "stl")
    os.makedirs(out, exist_ok=True)
    m = oberschale()
    print("Volumen %.1f cm3, Gattung %d" % (m.volume() / 1000, m.genus()))
    save_stl(m, os.path.join(out, "oberschale.stl"))
