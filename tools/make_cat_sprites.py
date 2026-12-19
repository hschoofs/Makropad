"""Erzeugt die Pixel-Art-Katze fuer das Haustier (Bildschirmschoner).

Die Katze besteht aus Einzelteilen (Koerper, Kopf, Augen, Maul, Schwanz, Pfoten, Requisiten), die das
Geraet zur Laufzeit zusammensetzt (src/pet.cpp). Positionen der Teile stehen als Konstanten im Header.

Ausgabe:
  src/cat_sprites.cpp, include/cat_sprites.h   Teile als Palettenbilder (1 Byte pro Pixel, 0 = durchsichtig)
  --preview DATEI.png                         Uebersicht aller Posen (4-fach vergroessert)

Aufruf: python tools/make_cat_sprites.py [--preview vorschau.png]
"""

import os
import struct
import sys
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

# ---------------------------------------------------------------- Farben
# Zeichen -> (Index, 0xRRGGBB). '.' = durchsichtig
PALETTE = {
    ".": (0, 0x000000),
    "o": (1, 0x6B3410),  # Umriss
    "O": (2, 0xF2922E),  # Fell
    "D": (3, 0xC8641C),  # Streifen
    "L": (4, 0xFFE0B0),  # hell (Schnauze, Brust, Pfoten)
    "P": (5, 0xFF8FA3),  # rosa (Nase, Ohren innen)
    "G": (6, 0x7ED957),  # Augen
    "E": (7, 0x141414),  # Pupille
    "W": (8, 0xFFFFFF),  # Glanzpunkt
    "R": (9, 0xFF4D6D),  # Herz
    "Y": (10, 0x5B8CFF),  # Wollknaeuel
    "y": (11, 0x3457C9),  # Wollknaeuel dunkel
    "S": (12, 0xFFD84D),  # Stern
    "Z": (13, 0xB8D4FF),  # Schlaf-Z
    "B": (14, 0xA7AEB8),  # Lupe (Rahmen)
    "C": (15, 0xD8F0FF),  # Lupe (Glas)
    "h": (16, 0xB8204A),  # Herz Rand/Schatten, Feder dunkel
    "H": (17, 0xFFB3C6),  # Herz Glanz, Feder hell
    "n": (18, 0x2B2F55),  # Schlaf-Z Schatten
    "q": (19, 0x8C8478),  # Faden, Federkiel
    "t": (20, 0x9BE7DF),  # Feder hell (Aeste)
    "T": (21, 0x3FB8AF),  # Feder
    "u": (22, 0x1F6F78),  # Feder dunkel (Rand, Spitze)
    "w": (23, 0xD8F4F0),  # Flaum am Federansatz
    "a": (24, 0xFFF4DC),  # Federschaft
}

CANVAS_W, CANVAS_H = 56, 44
SCALE = 4


def grid(rows):
    width = max(len(r) for r in rows)
    for r in rows:
        assert len(r) == width, f"Zeilen unterschiedlich lang: {rows}"
        for c in r:
            assert c in PALETTE, f"unbekanntes Zeichen {c!r}"
    return rows


def mirror(half):
    """Linke Haelfte -> symmetrisches Bild"""
    return grid([r + r[::-1] for r in half])


def mirror_odd(half):
    """Linke Haelfte inkl. Mittelspalte -> symmetrisches Bild mit ungerader Breite"""
    return grid([r + r[-2::-1] for r in half])


def flip(rows):
    return [r[::-1] for r in rows]


# ---------------------------------------------------------------- Teile
HEAD_HALF = [
    ".oo.........",
    ".oPo........",
    ".oPPo.......",
    ".oOPPo......",
    ".oOOPPoooooo",
    "oOOOOOOOODOO",
    "oOOOOOOOOODO",
    "oOOOOOOOOOOO",
    "oOOOOOOOOOOO",
    "oOOOOOOOOOOO",
    "oOOOOOOOOOOO",
    "oOOOOOOOOLLL",
    "oOOOOOOOLLLL",
    ".oOOOOOLLLLL",
    "..oOOOOOLLLL",
    "...oooOOOOOO",
    "......oooooo",
]

# Ohren angelegt (zur Seite geklappt)
HEAD_FLAT_HALF = [
    "............",
    "............",
    "............",
    "oo..........",
    "oPPooooooooo",
    "oOOOOOOOODOO",
] + HEAD_HALF[6:]

BODY_HALF = [  # letzte Spalte = Mittelspalte
    "........oOOOOO",
    ".......oOOOOLL",
    "......oOOOOLLL",
    ".....oOOOOOLLL",
    "....oOOOOOOLLL",
    "...oOOODOOOLLL",
    "...oOOODOOoLLL",
    "..oOOOOOOOoLLL",
    "..oOOODOOOoLLL",
    ".oOOOODOOOoLLo",
    ".oOOOOOOOOoOOo",
    ".oOOOOOOOOoOOo",
    "oOOOOOOOOOoLLo",
    "oOOOOOOOOOoLLo",
    ".oOOOOOOOOoooo",
    "..oooooooo....",
]

TAIL_A = [
    "........oo",
    ".......oOo",
    ".......oDo",
    ".......oOo",
    "......oOo.",
    "......oOo.",
    ".....oODo.",
    "....oOOo..",
    "..ooOOo...",
    "ooOODo....",
    "OOOoo.....",
    "ooo.......",
]
TAIL_B = [
    "......ooo.",
    ".....oOOOo",
    ".....oDo..",
    "......oOo.",
    "......oOo.",
    "......oOo.",
    ".....oODo.",
    "....oOOo..",
    "..ooOOo...",
    "ooOODo....",
    "OOOoo.....",
    "ooo.......",
]
TAIL_C = [
    "..........",
    "........oo",
    ".......oOo",
    ".......oDo",
    "......oOo.",
    "......oOo.",
    ".....oODo.",
    "....oOOo..",
    "..ooOOo...",
    "ooOODo....",
    "OOOoo.....",
    "ooo.......",
]

# Schlafen: von der Seite, eingerollt; Kopf (nach links) liegt auf der Pfote, Schwanz vorne herum.
# Aus Formen erzeugt: jede Form bekommt einen eigenen Umriss, spaetere Formen liegen vorne.
SLEEP_W, SLEEP_H = 42, 22


def _ellipse(cx, cy, rx, ry):
    return lambda x, y: ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0


def _triangle(a, b, c):
    def inside(x, y):
        def side(p, q):
            return (x - q[0]) * (p[1] - q[1]) - (p[0] - q[0]) * (y - q[1])
        d1, d2, d3 = side(a, b), side(b, c), side(c, a)
        neg = d1 < 0 or d2 < 0 or d3 < 0
        pos = d1 > 0 or d2 > 0 or d3 > 0
        return not (neg and pos)
    return inside


def _stroke(points, width):
    """Linienzug mit Dicke"""
    def inside(x, y):
        for (x1, y1), (x2, y2) in zip(points, points[1:]):
            dx, dy = x2 - x1, y2 - y1
            t = max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / float(dx * dx + dy * dy)))
            if (x - x1 - t * dx) ** 2 + (y - y1 - t * dy) ** 2 <= width * width:
                return True
        return False
    return inside


def sleep_curl(breathe):
    img = [["."] * SLEEP_W for _ in range(SLEEP_H)]

    def shape(mask, fill="O", stripes=None):
        cells = {(x, y) for y in range(SLEEP_H) for x in range(SLEEP_W) if mask(x, y)}
        for x, y in cells:
            edge = any((x + dx, y + dy) not in cells for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            img[y][x] = "o" if edge else (stripes(x, y) if stripes and stripes(x, y) else fill)
        return cells

    def inner(cells, depth):
        """Punkte, die mindestens depth Pixel vom Rand entfernt sind"""
        result = set(cells)
        for _ in range(depth):
            result = {(x, y) for x, y in result
                      if all((x + dx, y + dy) in result for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))}
        return result

    # Ruecken (hebt und senkt sich beim Atmen)
    shape(_ellipse(25, 12.5 - breathe * 0.5, 16, 9 + breathe * 0.5),
          stripes=lambda x, y: "D" if x in (21, 27, 33) and y < 9 - (abs(x - 27) // 4) else None)
    # Schwanz vorne herum, Spitze vor der Pfote
    shape(_stroke([(38, 18), (34, 20), (20, 20), (15, 19), (13, 17)], 1.7),
          stripes=lambda x, y: "D" if x % 6 == 0 and 20 <= x <= 32 else None)
    # Ohren (hinteres zuerst), dann Kopf
    for ear in (_triangle((13, 9), (17, 2), (21, 10)), _triangle((3, 10), (6, 2), (11, 8))):
        cells = shape(ear)
        for x, y in inner(cells, 1):
            img[y][x] = "P"
    head = shape(_ellipse(11, 13.5, 8, 6))
    # helle Schnauze unten vorne
    for x, y in inner(head, 1):
        if _ellipse(6, 17, 4.5, 2.6)(x, y):
            img[y][x] = "L"
    # geschlossenes Auge (Bogen nach unten), Nase
    for x, y in ((6, 13), (7, 14), (8, 14), (9, 14), (10, 13)):
        img[y][x] = "o"
    for x, y in ((11, 9), (11, 10), (14, 9), (14, 10)):  # Streifen auf der Stirn
        img[y][x] = "D"
    img[15][4] = "P"
    # Pfote unter dem Kinn
    paw = shape(_ellipse(9, 19.5, 4.5, 1.8), fill="L")
    return ["".join(r) for r in img]


def pad(rows):
    width = max(len(r) for r in rows)
    return [r.ljust(width, ".") for r in rows]


# Pfote, die ein Ohr zuhaelt (Arm von unten)
EAR_PAW = [
    ".ooo.",
    "oLLLo",
    "oLLLo",
    "oOOOo",
    "oOOOo",
    "oOOOo",
    ".oOo.",
]

MAGNIFIER = [
    "..ooooo.....",
    ".oBBBBBo....",
    "oBCCCCCBo...",
    "oBCGGGCBo...",
    "oBGGEEGBo...",
    "oBGGEEGBo...",
    "oBCGGGCBo...",
    ".oBCCCBo....",
    "..ooooBBo...",
    "......oBBo..",
    ".......oBLo.",
    "........oLLo",
    ".........oo.",
]


def eye(dx=0, dy=0):
    """Offenes Auge 4x5, Pupille um dx/dy verschoben"""
    rows = [list(".GG."), list("GGGG"), list("GGGG"), list("GGGG"), list(".GG.")]
    px, py = 1 + dx, 1 + dy
    for y in range(py, py + 3):
        for x in range(px, px + 2):
            if 0 <= y < 5 and 0 <= x < 4 and rows[y][x] != ".":
                rows[y][x] = "E"
    hx, hy = px + 1, py
    if 0 <= hx < 4 and 0 <= hy < 5 and rows[hy][hx] == "E":
        rows[hy][hx] = "W"
    return ["".join(r) for r in rows]


EYES = {
    "open": eye(),
    "left": eye(-1, 0),
    "right": eye(1, 0),
    "up": eye(0, -1),
    "down": eye(0, 1),
    "closed": ["....", "....", "....", "oooo", "...."],
    "happy": ["....", ".oo.", "o..o", "....", "...."],
    "squint": ["....", "....", "oooo", "GEEG", "...."],
    "squeeze": ["....", "oo..", "..oo", "oo..", "...."],
    "dizzy": [".EEE", "E...", "E.EE", "E..E", ".EE."],
}

MOUTHS = {
    "normal": [".o..o.", "..oo.."],
    "open": [".oooo.", ".oPPo.", "..oo.."],
    "smile": ["o....o", ".oooo."],
}
NOSE = ["PP"]

HEART = [".R.R.", "RRRRR", "RRRRR", ".RRR.", "..R.."]
STAR = ["..S..", ".SSS.", "SSSSS", ".SSS.", "..S.."]
ZZZ = ["ZZZ", "..Z", ".Z.", "ZZZ"]
ZZZ_BIG = ["ZZZZZ", "...Z.", "..Z..", ".Z...", "ZZZZZ"]
# Streicheln: Herzen mit Glanz und dunklem Rand (zwei Groessen: erst klein, dann gross = "ploppt auf")
HEART_L = [".hh.hh.", "hHRhRRh", "hRRRRRh", ".hRRRh.", "..hRh..", "...h..."]
HEART_S = [".h.h.", "hHhRh", "hRRRh", ".hRh.", "..h.."]
# Schlaf: drei Groessen, oberste Zeile hell, Schatten nach rechts unten (liest sich auf jedem Hintergrund)
Z_S = ["WWWW", "..Z.", ".Z..", "ZZZZ"]
Z_M = ["WWWWW", "...Z.", "..Z..", ".Z...", "ZZZZZ"]
Z_L = ["WWWWWW", "....Z.", "...Z..", "..Z...", ".Z....", "ZZZZZZ"]
# Spielzeug beim Scrollen: rosa Feder, haengt am Kiel; der Faden wird in der Firmware gezogen
# haengt am Kiel (oben, Spalte 2), Spitze unten; schraege Aeste, Kerbe links, Flaum am Ansatz
FEATHER = [
    "..q.....",
    "..q.....",
    ".waw....",
    "w.aTw...",
    ".taTu...",
    "tTatTu..",
    "TtaTtu..",
    "tTtaTTu.",
    ".T.atTu.",
    "tTTaTtu.",
    ".tTaTTu.",
    "..tTaTu.",
    "..TtaTu.",
    "...taTu.",
    "...Tau..",
    "....Tu..",
    "....u...",
]


def drop_shadow(rows, shade="n"):
    """Schatten 1 Pixel unter jedem Pixel (wo frei)"""
    h, w = len(rows), len(rows[0])
    out = [["."] * w for _ in range(h + 1)]
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != ".":
                out[y + 1][x] = shade
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != ".":
                out[y][x] = c
    return ["".join(r) for r in out]


YARN_A = [".yYYy.", "yYyYYy", "YyYYyY", "YYyYyY", "yYYyYy", ".yYYy."]
YARN_B = [".yYYy.", "yYYyYy", "YYyYYY", "YyYYyY", "yYyYYy", ".yYYy."]

PARTS = {
    "body": mirror_odd(BODY_HALF),
    "head": mirror(HEAD_HALF),
    "head_flat": mirror(HEAD_FLAT_HALF),
    "tail_a": grid(TAIL_A),
    "tail_b": grid(TAIL_B),
    "tail_c": grid(TAIL_C),
    "sleep_a": grid(sleep_curl(0)),
    "sleep_b": grid(sleep_curl(1)),
    "ear_paw_l": grid(EAR_PAW),
    "ear_paw_r": flip(grid(EAR_PAW)),
    "magnifier": grid(MAGNIFIER),
    "nose": grid(NOSE),
    "heart": grid(HEART),
    "star": grid(STAR),
    "zzz": grid(ZZZ),
    "zzz_big": grid(ZZZ_BIG),
    "heart_l": grid(HEART_L),
    "heart_s": grid(HEART_S),
    "z_s": grid(drop_shadow(Z_S)),
    "z_m": grid(drop_shadow(Z_M)),
    "z_l": grid(drop_shadow(Z_L)),
    "feather": grid(FEATHER),
    "thread": grid(["q"] * 4),  # Faden der Feder, wird gestapelt
    "yarn_a": grid(YARN_A),
    "yarn_b": grid(YARN_B),
}
for name, rows in EYES.items():
    PARTS[f"eye_{name}_l"] = grid(rows)
    # rechtes Auge gespiegelt; Blickrichtung links/rechts bleibt gleich
    if name == "left":
        PARTS["eye_left_r"] = grid(rows)
    elif name == "right":
        PARTS["eye_right_r"] = grid(rows)
    elif name == "squeeze":
        PARTS["eye_squeeze_r"] = flip(grid(rows))
    elif name == "dizzy":
        PARTS["eye_dizzy_r"] = flip(grid(rows))
    else:
        PARTS[f"eye_{name}_r"] = flip(grid(rows))
for name, rows in MOUTHS.items():
    PARTS[f"mouth_{name}"] = grid(rows)

# Leckerlis (Fuettern): ganz, angefressen, Kruemel; Fisch fuer Katzen, Knochen fuer Hunde (pet.json "treat")
FISH = ["..BBB..BB", ".BCCCBBB.", "BCECCCBB.", ".BCCCBBB.", "..BBB..BB"]
FISH_HALF = ["....B..BB", "....CBBB.", "....CCBB.", "....CBBB.", "....B..BB"]
FISH_CRUMBS = [".....C...", "......B.C", "....B...."]
BONE = [".oo...oo.", "oLLoooLLo", ".oLLLLLo.", "oLLoooLLo", ".oo...oo."]
BONE_HALF = ["......oo.", "....ooLLo", "....LLLo.", "....ooLLo", "......oo."]
BONE_CRUMBS = [".....L...", "......o.L", "....L...."]
# Zufaellige Ereignisse: Besucher, Fundstuecke, Niesen (Vogel schaut nach rechts, zum Tier)
BUTTERFLY_A = ["PP.PP", "PRoRP", ".PoP."]
BUTTERFLY_B = [".P.P.", ".PoP.", "..o.."]
BIRD_STAND = ["....yy.", "...yYES", "yyYYYy.", ".yYYYy.", "..o.o.."]
BIRD_PECK = [".......", "..yyy..", "yyYYYy.", ".yYYYYy", "..o.oES"]
BIRD_FLY = ["y.....y", "yy...yy", ".yYYYES", "..yYy..", "......."]
SOCK = ["WW..", "RR..", "RR..", "RR..", "RRRR", ".RRR"]
PUFF = ["W.C..", ".C.W.", "W..C."]
PARTS.update({
    "butterfly_a": grid(BUTTERFLY_A), "butterfly_b": grid(BUTTERFLY_B),
    "bird_stand": grid(BIRD_STAND), "bird_peck": grid(BIRD_PECK), "bird_fly": grid(BIRD_FLY),
    "sock": grid(SOCK), "puff": grid(PUFF),
})
PARTS.update({
    "fish": grid(FISH), "fish_half": grid(FISH_HALF), "fish_crumbs": grid(FISH_CRUMBS),
    "bone": grid(BONE), "bone_half": grid(BONE_HALF), "bone_crumbs": grid(BONE_CRUMBS),
})

# ---------------------------------------------------------------- Aufbau (gleiche Werte wie in pet.cpp)
LAYOUT = {
    "BODY_X": 14, "BODY_Y": 21,
    "HEAD_X": 16, "HEAD_Y": 6,
    "EYE_L_X": 4, "EYE_R_X": 16, "EYE_Y": 7,  # relativ zum Kopf
    "NOSE_X": 11, "NOSE_Y": 11,
    "MOUTH_X": 9, "MOUTH_Y": 12,
    "TAIL_X": 40, "TAIL_Y": 25,
    "SLEEP_X": 7, "SLEEP_Y": 18,
    "GROUND_Y": 37,
}


def compose(layers):
    """layers: Liste (teil, x, y) -> Leinwand (Liste von Zeilen mit Paletten-Indizes)"""
    canvas = [[0] * CANVAS_W for _ in range(CANVAS_H)]
    for name, x0, y0 in layers:
        for y, row in enumerate(PARTS[name]):
            for x, c in enumerate(row):
                if c == ".":
                    continue
                cx, cy = x0 + x, y0 + y
                if 0 <= cx < CANVAS_W and 0 <= cy < CANVAS_H:
                    canvas[cy][cx] = PALETTE[c][0]
    return canvas


def sitting(eyes="open", mouth="normal", head="head", tail="tail_a", dy=0, head_dy=0, extra=()):
    L = LAYOUT
    hx, hy = L["HEAD_X"], L["HEAD_Y"] + dy + head_dy
    layers = [
        (tail, L["TAIL_X"], L["TAIL_Y"] + dy),
        ("body", L["BODY_X"], L["BODY_Y"] + dy),
        (head, hx, hy),
        (f"eye_{eyes}_l", hx + L["EYE_L_X"], hy + L["EYE_Y"]),
        (f"eye_{eyes}_r", hx + L["EYE_R_X"], hy + L["EYE_Y"]),
        ("nose", hx + L["NOSE_X"], hy + L["NOSE_Y"]),
        (f"mouth_{mouth}", hx + L["MOUTH_X"], hy + L["MOUTH_Y"]),
    ]
    return layers + list(extra)


def sleeping(breathe=0, extra=()):
    L = LAYOUT
    return [("sleep_b" if breathe else "sleep_a", L["SLEEP_X"], L["SLEEP_Y"])] + list(extra)


def preview_poses():
    L = LAYOUT
    hx, hy = L["HEAD_X"], L["HEAD_Y"]
    return [
        ("Sitzen", sitting()),
        ("Atmen", sitting(head_dy=1, tail="tail_b")),
        ("Blinzeln", sitting(eyes="closed", tail="tail_c")),
        ("Blick links", sitting(eyes="left")),
        ("Blick rechts", sitting(eyes="right")),
        ("Blick hoch", sitting(eyes="up")),
        ("Blick runter", sitting(eyes="down")),
        ("Lauter", sitting(eyes="happy", mouth="smile", dy=-2)),
        ("Leiser", sitting(eyes="squint", head="head_flat")),
        ("Stumm", sitting(eyes="squeeze", head="head_flat",
                          extra=[("ear_paw_l", hx - 2, hy + 4), ("ear_paw_r", hx + 21, hy + 4)])),
        ("Zoom", sitting(eyes="open", extra=[("magnifier", hx + 13, hy + 4)])),
        ("Gähnen", sitting(eyes="closed", mouth="open", head_dy=1)),
        ("Gestreichelt", sitting(eyes="happy", mouth="smile",
                                 extra=[("heart", 10, 4), ("heart", 42, 8), ("heart", 6, 14)])),
        ("Schwindelig", sitting(eyes="dizzy", mouth="open",
                                extra=[("star", 12, 2), ("star", 40, 3), ("star", 26, 0)])),
        ("Sprung", sitting(eyes="happy", mouth="smile", dy=-5)),
        ("Schlafen", sleeping(extra=[("zzz", 14, 12), ("zzz_big", 8, 3)])),
        ("Schlafen (Atmen)", sleeping(breathe=1, extra=[("zzz", 16, 9)])),
        ("Wollknäuel", sitting(eyes="down", extra=[("yarn_a", 6, L["GROUND_Y"])])),
    ]


# ---------------------------------------------------------------- PNG (ohne Zusatzpakete)
def write_png(path, width, height, pixels):
    """pixels: Liste von Zeilen mit (r, g, b)"""
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in pixels)

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def preview(path):
    colors = {idx: rgb for idx, rgb in PALETTE.values()}
    poses = preview_poses()
    cols = 4
    gap = 6
    cell_w, cell_h = CANVAS_W * SCALE, CANVAS_H * SCALE
    rows = (len(poses) + cols - 1) // cols
    width = cols * cell_w + (cols + 1) * gap
    height = rows * cell_h + (rows + 1) * gap
    img = [[(40, 40, 40)] * width for _ in range(height)]
    for i, (_, layers) in enumerate(poses):
        canvas = compose(layers)
        ox = gap + (i % cols) * (cell_w + gap)
        oy = gap + (i // cols) * (cell_h + gap)
        for y in range(cell_h):
            for x in range(cell_w):
                idx = canvas[y // SCALE][x // SCALE]
                rgb = colors[idx] if idx else 0
                img[oy + y][ox + x] = ((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255)
    write_png(path, width, height, img)
    print(f"Vorschau: {path} ({', '.join(name for name, _ in poses)})")


# ---------------------------------------------------------------- C-Dateien
def c_name(name):
    return "CAT_" + name.upper()


def write_c():
    names = list(PARTS)
    h = [
        "#pragma once",
        "// Automatisch erzeugt von tools/make_cat_sprites.py - nicht von Hand bearbeiten.",
        "#include <stdint.h>",
        "",
        "struct CatPart {",
        "  uint8_t w, h;",
        "  const uint8_t *px;  // Paletten-Index pro Pixel, 0 = durchsichtig",
        "};",
        "",
        f"constexpr int CAT_CANVAS_W = {CANVAS_W};",
        f"constexpr int CAT_CANVAS_H = {CANVAS_H};",
        f"constexpr int CAT_SCALE = {SCALE};",
    ]
    for key, value in LAYOUT.items():
        h.append(f"constexpr int CAT_{key} = {value};")
    h += ["", f"constexpr int CAT_PALETTE_SIZE = {len(PALETTE)};",
          "extern const uint32_t CAT_PALETTE[CAT_PALETTE_SIZE];  // 0xRRGGBB", "", "enum CatPartId {"]
    h += [f"  {c_name(n)}," for n in names]
    h += ["  CAT_PART_COUNT", "};", "", "extern const CatPart CAT_PARTS[CAT_PART_COUNT];", ""]

    c = ["// Automatisch erzeugt von tools/make_cat_sprites.py - nicht von Hand bearbeiten.",
         '#include "cat_sprites.h"', ""]
    palette = sorted(PALETTE.values())
    c.append("const uint32_t CAT_PALETTE[CAT_PALETTE_SIZE] = {" + ", ".join(f"0x{rgb:06X}" for _, rgb in palette) + "};")
    c.append("")
    for n in names:
        rows = PARTS[n]
        values = [PALETTE[ch][0] for row in rows for ch in row]
        c.append(f"static const uint8_t {n}_px[] = {{")
        for i in range(0, len(values), 32):
            c.append("    " + ", ".join(str(v) for v in values[i:i + 32]) + ",")
        c.append("};")
    c += ["", "const CatPart CAT_PARTS[CAT_PART_COUNT] = {"]
    c += [f"    {{{len(PARTS[n][0])}, {len(PARTS[n])}, {n}_px}},  // {c_name(n)}" for n in names]
    c += ["};", ""]

    with open(os.path.join(ROOT, "include", "cat_sprites.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(h))
    with open(os.path.join(ROOT, "src", "cat_sprites.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(c))
    print(f"{len(names)} Teile nach include/cat_sprites.h und src/cat_sprites.cpp geschrieben")


if __name__ == "__main__":
    if "--preview" in sys.argv:
        preview(sys.argv[sys.argv.index("--preview") + 1])
    else:
        write_c()
