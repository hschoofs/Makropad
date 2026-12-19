"""Erzeugt Haustier-Ordner fuer das Laufwerk (pets/<ordner>/, siehe include/pets.h).

  python tools/make_pet.py finn    Finn aus assets/pet als Ordner (Vorlage + Pruefung gegen den eingebauten Finn)
  python tools/make_pet.py tiger   gezeichnete Test-Katze "Tiger" (aus tools/make_cat_sprites.py)

Ausgabe: assets/pets/<ordner>/ mit pet.json und einem GIF pro Animation (64x64, durchsichtiger Hintergrund).
Den Ordner auf das Makropad-Laufwerk nach pets/ kopieren. Die ausgegebene Pruefsumme zeigt auch die Firmware
beim Laden an (Konsole): stimmt sie ueberein, sind alle Bilder pixelgenau angekommen.
"""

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
         "eat", "groom", "stretch", "sneeze", "walk", "play", "trick", "bored", "startle"]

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


if __name__ == "__main__":
    which = sys.argv[1:] or ["finn", "tiger"]
    for w in which:
        {"finn": make_finn, "tiger": make_tiger}[w]()
