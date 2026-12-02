# Erzeugt vorlagen/tcl_google_tv.json: Geraete-Vorlage fuer TCL-Fernseher
# mit Google TV (getestete Quelle: Flipper-IRDB, TCL_43S446.ir).
#
# TCL nutzt das RCA-Protokoll (38 kHz), das IRremoteESP8266 nicht senden kann.
# Deshalb stehen die Codes hier als Roh-Signal (RAW) drin.
#
# RCA-Rahmen: Kopf 8T an / 8T aus, dann 24 Bit (MSB zuerst):
#   4 Bit Adresse, 8 Bit Befehl, 4 Bit ~Adresse, 8 Bit ~Befehl
#   Bit: 1T an, 0 = 2T aus, 1 = 4T aus. Ende: 1T an.  T = 460 us
# Flipper speichert den Befehl bitweise umgedreht (LSB zuerst).
import json, os

T = 460
ADDR = 0xF

# FreeMote-Befehl : Flipper-Befehl (Adresse 0F)
CODES = {
    20: 0x54,   # Power
    16: 0xF4,   # Vol+
    17: 0x74,   # Vol-
    100: 0xFC,  # Mute
    18: 0xB4,   # CH+
    19: 0x34,   # CH-
    22: 0x9A,   # Hoch
    23: 0x1A,   # Runter
    24: 0x6A,   # Links
    25: 0xEA,   # Rechts
    21: 0x2F,   # OK
    28: 0xE4,   # Zurueck
    26: 0x10,   # Home
    27: 0x37,   # Menue/Apps
    102: 0xF7,  # Netflix
    101: 0x83,  # Prime Video
    105: 0xC5,  # Quelle/Input (aus TCL_40S615.ir, gleiche Adresse)
}

def rev8(b):
    return int(f"{b:08b}"[::-1], 2)

def frame(cmd_flipper):
    cmd = rev8(cmd_flipper)
    bits = (ADDR << 20) | (cmd << 12) | ((~ADDR & 0xF) << 8) | (~cmd & 0xFF)
    raw = [8 * T, 8 * T]
    for i in range(23, -1, -1):
        raw += [T, 4 * T if (bits >> i) & 1 else 2 * T]
    raw.append(T)
    return raw

tpl = {
    "name": "TCL TV",
    "color": "#2E86DE",
    "type": "IR",
    "codes": {str(k): {"proto": "RAW", "khz": 38, "raw": frame(v)} for k, v in CODES.items()},
}
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "vorlagen", "tcl_google_tv.json")
with open(out, "w") as f:
    json.dump(tpl, f, separators=(",", ":"))
print("geschrieben:", os.path.normpath(out), len(CODES), "Codes")
