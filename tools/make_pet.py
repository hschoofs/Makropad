"""Erzeugt Haustier-Ordner fuer das Laufwerk (pets/<ordner>/, siehe include/pets.h).

  python tools/make_pet.py finn    Finn aus assets/pet als Ordner (Vorlage + Pruefung gegen den eingebauten Finn)
  python tools/make_pet.py tiger   gezeichnete Test-Katze "Tiger" (aus tools/make_cat_sprites.py)
  python tools/make_pet.py rani    Rani aus assets/pet_art/rani (PixelLab, siehe README dort)

Ausgabe: assets/pets/<ordner>/ mit pet.json und einem GIF pro Animation (64x64, durchsichtiger Hintergrund).
Den Ordner auf das Makropad-Laufwerk nach pets/ kopieren. Die ausgegebene Pruefsumme zeigt auch die Firmware
beim Laden an (Konsole): stimmt sie ueberein, sind alle Bilder pixelgenau angekommen.
"""

import colorsys
import json
import os
import struct
import sys

import make_cat_sprites as cat
import make_finn_sprites as finn
from make_background import lzw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "assets", "pets")
SIZE = 64

# Reihenfolge wie pets::Anim in include/pets.h (fuer die Pruefsumme)
ANIMS = ["idle", "happy", "annoyed", "look", "mute", "hop", "petted", "lie_down", "sleep",
         "zoom", "dizzy", "yawn",
         "eat", "groom", "stretch", "sneeze", "walk", "play", "trick", "bored", "startle", "swat"]

# Takt nur fuer die Vorschau in Bildbetrachtern (die Firmware nimmt ihren eigenen bzw. "timing" aus pet.json)
PREVIEW_MS = {"idle": 600, "sleep": 280, "lie_down": 170, "petted": 150, "yawn": 150, "look": 120}


# ---------------------------------------------------------------- GIF
def write_gif(path, frames, delay_cs):
    """frames: Listen mit SIZE*SIZE Werten 0xRRGGBB oder None (durchsichtig)"""
    colors = sorted({c for f in frames for c in f if c is not None})
    assert len(colors) <= 255, f"{path}: {len(colors)} Farben"
    index = {c: i + 1 for i, c in enumerate(colors)}  # 0 = durchsichtig
    bits = max(1, len(colors).bit_length())
    table = [(0, 0, 0)] + [((c >> 16) & 255, (c >> 8) & 255, c & 255) for c in colors]
    table += [(0, 0, 0)] * ((1 << bits) - len(table))
    data = bytearray(b"GIF89a" + struct.pack("<HHBBB", SIZE, SIZE, 0x80 | (bits - 1), 0, 0))
    for c in table:
        data += bytes(c)
    data += b"\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00"
    min_size = max(2, bits)
    for f in frames:
        # Entsorgung 2 (Hintergrund wiederherstellen) + durchsichtiger Index 0: jedes Bild steht fuer sich
        data += b"\x21\xf9\x04" + bytes([(2 << 2) | 1]) + struct.pack("<H", delay_cs) + b"\x00\x00"
        data += b"\x2c" + struct.pack("<HHHHB", 0, 0, SIZE, SIZE, 0)
        packed = lzw([0 if p is None else index[p] for p in f], min_size)
        data.append(min_size)
        for i in range(0, len(packed), 255):
            data.append(len(packed[i:i + 255]))
            data += packed[i:i + 255]
        data.append(0)
    data += b"\x3b"
    with open(path, "wb") as fh:
        fh.write(data)
    return len(data)


# ---------------------------------------------------------------- Pruefsumme (wie checksum() in src/pets.cpp)
def checksum(anims):
    h = 2166136261

    def mix(v):
        nonlocal h
        for i in range(4):
            h ^= (v >> (i * 8)) & 0xFF
            h = (h * 16777619) & 0xFFFFFFFF

    for a, name in enumerate(ANIMS):
        if name not in anims:
            continue
        mix(a)
        mix(len(anims[name]))
        for f in anims[name]:
            for p in f:
                mix(0x1000000 if p is None else p)
    return h


def write_pet(folder, anims, meta):
    out = os.path.join(OUT, folder)
    os.makedirs(out, exist_ok=True)
    for name in os.listdir(out):  # alte Animationen entfernen
        if name.endswith(".gif"):
            os.remove(os.path.join(out, name))
    # Die Firmware nimmt hoechstens 255 Farben pro Tier (alle Animationen zusammen): seltene Farben auf die
    # naechste legen, die Farben von Grundbild und Blinzeln bleiben (wie beim eingebauten Finn)
    names = list(anims)
    flat = finn.reduce_colors([tuple(f) for n in names for f in anims[n]],
                              {c for f in anims["idle"][:2] for c in f if c is not None})
    pos = 0
    for n in names:
        anims[n], pos = flat[pos:pos + len(anims[n])], pos + len(anims[n])
    total = 0
    for name, frames in anims.items():
        assert name in ANIMS, name
        assert all(len(f) == SIZE * SIZE for f in frames)
        total += write_gif(os.path.join(out, f"{name}.gif"), frames, PREVIEW_MS.get(name, 100) // 10)
    with open(os.path.join(out, "pet.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump(meta, fh, ensure_ascii=False, indent=2)
        fh.write("\n")
    missing = [a for a in ANIMS[:9] if a not in anims]
    print(f"{out}: {len(anims)} Animationen, {sum(len(f) for f in anims.values())} Bilder, "
          f"{total // 1024} KB, Pruefsumme {checksum(anims):08X}"
          + (f", es fehlen: {', '.join(missing)}" if missing else ""))


# ---------------------------------------------------------------- Finn
def make_finn():
    base = finn.to_rgb_frame(finn.read_png(os.path.join(finn.PET, "finn_64.png")))
    anims = {"idle": [base, finn.blink_frame(base)]}
    for name in finn.ANIMS:
        folder = os.path.join(finn.PET, "anim", name)
        files = sorted((f for f in os.listdir(folder) if f.startswith("frame_")), key=lambda f: int(f[6:-4]))
        anims[name] = [finn.to_rgb_frame(finn.read_png(os.path.join(folder, f))) for f in files]
    # Werte wie der eingebaute Finn (src/pets.cpp)
    meta = {"name": "Finn", "head": [46, 14], "sleep_head": [48, 32], "shadow": [28, 62, 24],
            "pet_color": "FF6FA8", "treat": "fish"}
    write_pet("finn", anims, meta)


# ---------------------------------------------------------------- Tiger (gezeichnete Test-Katze)
TIGER_X, TIGER_Y = 4, 26  # unterste Zeile der sitzenden Katze (36) auf Finns Pfotenhoehe (62)
SLEEP_DY = -3              # die eingerollte Katze reicht 3 Zeilen tiefer: auf dieselbe Hoehe heben


def tiger_frame(layers, dy=0):
    canvas = cat.compose(layers)
    colors = {idx: rgb for idx, rgb in cat.PALETTE.values()}
    out = [None] * (SIZE * SIZE)
    for y, row in enumerate(canvas):
        for x, idx in enumerate(row):
            if not idx:
                continue
            tx, ty = x + TIGER_X, y + TIGER_Y + dy
            assert 0 <= tx < SIZE and 0 <= ty < SIZE, "Test-Katze passt nicht ins Bild"
            out[ty * SIZE + tx] = colors[idx]
    return out


def make_tiger():
    L = cat.LAYOUT
    hx, hy = L["HEAD_X"], L["HEAD_Y"]
    sit = lambda **kw: tiger_frame(cat.sitting(**kw))
    happy = lambda dy=0, tail="tail_b": sit(eyes="happy", mouth="smile", dy=dy, tail=tail)
    paws = [("ear_paw_l", hx - 2, hy + 4), ("ear_paw_r", hx + 21, hy + 4)]
    base = sit()
    anims = {
        "idle": [base, sit(eyes="closed")],
        "happy": [base, happy(0), happy(-1), happy(-2, "tail_c"), happy(-2, "tail_c"), happy(-1), happy(0),
                  sit(tail="tail_b"), base],
        "annoyed": [base] + [sit(eyes="squint", head="head_flat", tail="tail_c")] * 7 + [base],
        "look": [base, sit(eyes="up"), sit(eyes="up", head_dy=-1), sit(eyes="up"), base,
                 sit(eyes="down"), sit(eyes="down", head_dy=1), sit(eyes="down"), base],
        "mute": [base, sit(eyes="squeeze", head="head_flat")]
                + [sit(eyes="squeeze", head="head_flat", extra=paws)] * 6 + [base],
        "hop": [base] + [happy(dy) for dy in (-2, -4, -5, -5, -4, -2, 0)] + [base],
        "petted": [base] + [sit(eyes="happy", mouth="smile", head_dy=k % 2, tail=("tail_b", "tail_c")[k % 2])
                            for k in range(7)] + [base],
        "lie_down": [base, sit(eyes="closed"), sit(eyes="closed", head_dy=1), sit(eyes="closed", head_dy=2),
                     sit(eyes="closed", head_dy=2, dy=1)] + [tiger_frame(cat.sleeping(0), SLEEP_DY)] * 4,
        "sleep": [tiger_frame(cat.sleeping(b), SLEEP_DY) for b in (0, 0, 1, 1, 0)],
        "zoom": [base] + [sit(extra=[("magnifier", hx + 13, hy + 4)])] * 7 + [base],
        "dizzy": [sit(eyes="dizzy", mouth="open", head_dy=k % 2, tail=("tail_a", "tail_b", "tail_c")[k % 3])
                  for k in range(9)],
        "yawn": [base, sit(eyes="closed")] + [sit(eyes="closed", mouth="open", head_dy=1)] * 5
                + [sit(eyes="closed"), base],
    }
    head_w = len(cat.PARTS["head"][0])
    body_w = len(cat.PARTS["body"][0])
    sleep_w = len(cat.PARTS["sleep_a"][0])
    meta = {
        "name": "Tiger",
        "head": [TIGER_X + hx + head_w // 2, TIGER_Y + hy + 6],
        "sleep_head": [TIGER_X + L["SLEEP_X"] + sleep_w // 3, TIGER_Y + L["SLEEP_Y"] + SLEEP_DY],
        "shadow": [TIGER_X + L["BODY_X"] + body_w // 2, 62, body_w // 2 + 2],
        "pet_color": "FFA040",
        "treat": "fish",
    }
    write_pet("tiger", anims, meta)


# ---------------------------------------------------------------- Rani (PixelLab, nach Fotos)
ART = os.path.join(ROOT, "assets", "pet_art")


def blink(base, eyes):
    """Augen zu: obere Augenzeile wie das Fell zwei Zeilen darueber, untere als dunkler Strich"""
    frame = list(base)
    darkest = min((c for c in base if c is not None),
                  key=lambda c: 0.3 * (c >> 16) + 0.59 * ((c >> 8) & 255) + 0.11 * (c & 255))
    for ex, ey, ew, eh in eyes:
        for x in range(ex, ex + ew):
            for y in range(ey, ey + eh - 1):
                frame[y * SIZE + x] = base[(ey - 2) * SIZE + x]
            frame[(ey + eh - 1) * SIZE + x] = darkest
    return tuple(frame)


def art_anims(folder, base, eyes, recolor=None):
    """idle = Grundbild + Blinzeln, dazu jede Animation aus <folder>/anim/<name>/frame_N.png.
    recolor(0xRRGGBB) -> 0xRRGGBB wird auf alle Bilder angewendet (die Vorlagen bleiben unveraendert)."""
    anims = {"idle": [base, blink(base, eyes)]}
    anim_dir = os.path.join(folder, "anim")
    for name in sorted(os.listdir(anim_dir)):
        files = sorted((f for f in os.listdir(os.path.join(anim_dir, name)) if f.startswith("frame_")),
                       key=lambda f: int(f[6:-4]))
        anims[name] = [finn.to_rgb_frame(finn.read_png(os.path.join(anim_dir, name, f))) for f in files]
    if recolor:
        cache = {}

        def map_color(c):
            if c is None:
                return None
            if c not in cache:
                cache[c] = recolor(c)
            return cache[c]
        anims = {n: [tuple(map_color(c) for c in f) for f in frames] for n, frames in anims.items()}
    return anims


def rani_color(c):
    """PixelLab hat Rani zu blass gemalt: Pfirsich-Flecken kraeftiger, Grau dunkler und weniger blau.
    Umriss und Weiss bleiben."""
    h, l, s = colorsys.rgb_to_hls(((c >> 16) & 255) / 255, ((c >> 8) & 255) / 255, (c & 255) / 255)
    hue = h * 360
    if l < 0.06 or l > 0.88:
        return c
    if 5 <= hue <= 55 and s >= 0.3:      # Pfirsich/Creme
        s, l = min(1.0, s * 1.35), l - 0.04
    elif 5 <= hue <= 55:                 # gedeckte Warmtoene
        s, l = min(1.0, s * 1.7), l * 0.92
    elif s < 0.3:                        # Grau
        s, l = s * 0.75, l * 0.8
    r, g, b = (int(round(v * 255)) for v in colorsys.hls_to_rgb(h, l, s))
    return (r << 16) | (g << 8) | b


def make_rani():
    folder = os.path.join(ART, "rani")
    base = finn.to_rgb_frame(finn.read_png(os.path.join(folder, "rani_64.png")))
    anims = art_anims(folder, base, [(40, 15, 3, 2), (48, 15, 3, 2)], rani_color)
    # Bilder schauen nach rechts wie Finn; die Firmware spiegelt sie (config::PET_FACE_LEFT)
    meta = {"name": "Rani", "facing": "right", "head": [45, 12], "sleep_head": [50, 29],
            "shadow": [31, 62, 25], "pet_color": "FF9F6A", "treat": "fish"}
    write_pet("rani", anims, meta)


def make_kim():
    """Kim: Mensch im dunklen Anzug, nach einem Bild (source/), mit denselben Animationen wie die Katzen."""
    folder = os.path.join(ART, "kim")
    base = finn.to_rgb_frame(finn.read_png(os.path.join(folder, "kim_64.png")))
    anims = art_anims(folder, base, [(32, 14, 2, 2), (39, 14, 2, 2)])
    meta = {"name": "Kim", "facing": "right", "head": [36, 13], "sleep_head": [48, 44],
            "shadow": [33, 62, 16], "pet_color": "E5484D", "treat": "fish"}
    write_pet("kim", anims, meta)


if __name__ == "__main__":
    which = sys.argv[1:] or ["finn", "tiger", "rani", "kim"]
    for w in which:
        {"finn": make_finn, "tiger": make_tiger, "rani": make_rani, "kim": make_kim}[w]()
