"""Wandelt die Haustier-Animationen (assets/pet) in Palettenbilder fuer die Firmware um.

Eingabe:
  assets/pet/finn_64.png             Grundbild (sitzend), 64x64 mit Alphakanal
  assets/pet/anim/<name>/frame_N.png  Animationen von PixelLab (frame_0 = Grundbild)

Ausgabe:
  include/finn_sprites.h, src/finn_sprites.cpp
  - eine gemeinsame Palette (Index 0 = durchsichtig)
  - jedes Bild einmal (gleiche Bilder werden zusammengelegt), 1 Byte pro Pixel
  - je Animation die Liste ihrer Bilder
  - zusaetzlich ein Blinzel-Bild (Grundbild mit geschlossenen Augen)

Aufruf: python tools/make_finn_sprites.py
"""

import os
import struct
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PET = os.path.join(ROOT, "assets", "pet")
SIZE = 64

# Reihenfolge = Enum in finn_sprites.h
ANIMS = ["happy", "annoyed", "look", "zoom", "mute", "hop", "petted", "dizzy", "yawn", "lie_down", "sleep", "swat",
         "eat", "groom", "stretch", "sneeze", "play", "trick", "bored", "startle", "walk"]

# Augen im Grundbild (x links, y oben, Breite, Hoehe) - siehe assets/pet/README.md
EYES = [(41, 12, 3, 2), (49, 12, 3, 2)]


def read_png(path):
    """Minimaler PNG-Leser (8 Bit, ohne Interlacing) -> Zeilen mit (r, g, b, a)"""
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", path
    pos, idat, plte, trns = 8, b"", None, None
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        kind, chunk = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"IDAT":
            idat += chunk
        elif kind == b"PLTE":
            plte = [tuple(chunk[i:i + 3]) for i in range(0, len(chunk), 3)]
        elif kind == b"tRNS":
            trns = chunk
    assert depth == 8 and interlace == 0, f"{path}: nicht unterstuetztes PNG"
    bpp = {6: 4, 2: 3, 3: 1, 4: 2, 0: 1}[ctype]
    raw = zlib.decompress(idat)
    stride = w * bpp
    prev = bytearray(stride)
    rows = []
    i = 0
    for _ in range(h):
        f = raw[i]
        line = bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    px = []
    for line in rows:
        row = []
        for x in range(w):
            if ctype == 6:
                row.append(tuple(line[x * 4:x * 4 + 4]))
            elif ctype == 2:
                row.append(tuple(line[x * 3:x * 3 + 3]) + (255,))
            elif ctype == 3:
                k = line[x]
                row.append(plte[k] + ((trns[k] if trns and k < len(trns) else 255),))
            elif ctype == 4:
                row.append((line[2 * x],) * 3 + (line[2 * x + 1],))
            else:
                row.append((line[x],) * 3 + (255,))
        px.append(row)
    assert w == SIZE and h == SIZE, f"{path}: {w}x{h} statt {SIZE}x{SIZE}"
    return px


def to_rgb_frame(px):
    """-> Tupel aus 0xRRGGBB bzw. None (durchsichtig)"""
    return tuple(None if a < 128 else (r << 16) | (g << 8) | b for row in px for r, g, b, a in row)


def blink_frame(base):
    """Grundbild mit geschlossenen Augen: obere Augenzeile wie das Fell darueber, untere als dunkler Strich"""
    frame = list(base)
    darkest = min((c for c in base if c is not None),
                  key=lambda c: 0.3 * (c >> 16) + 0.59 * ((c >> 8) & 255) + 0.11 * (c & 255))
    for ex, ey, ew, eh in EYES:
        for x in range(ex, ex + ew):
            frame[ey * SIZE + x] = base[(ey - 1) * SIZE + x]
            frame[(ey + eh - 1) * SIZE + x] = darkest
    return tuple(frame)


def reduce_colors(raw, keep, limit=255):
    """Hoechstens `limit` Farben: die Farben aus `keep` und die haeufigsten bleiben,
    seltene Farben (meist einzelne Kantenpixel) werden auf die naechste behaltene Farbe gelegt."""
    count = {}
    for f in raw:
        for c in f:
            if c is not None:
                count[c] = count.get(c, 0) + 1
    if len(count) <= limit:
        return raw
    kept = set(keep)
    for c in sorted(count, key=lambda c: -count[c]):
        if len(kept) >= limit:
            break
        kept.add(c)

    def dist(a, b):
        dr, dg, db = (a >> 16) - (b >> 16), ((a >> 8) & 255) - ((b >> 8) & 255), (a & 255) - (b & 255)
        return 2 * dr * dr + 4 * dg * dg + 3 * db * db

    mapping = {c: c if c in kept else min(kept, key=lambda k: dist(c, k)) for c in count}
    print(f"Palette: {len(count)} Farben auf {len(kept)} reduziert")
    return [tuple(None if c is None else mapping[c] for c in f) for f in raw]


def main():
    frames = []      # einzigartige Bilder (Tupel)
    index_of = {}

    def add(frame):
        if frame not in index_of:
            index_of[frame] = len(frames)
            frames.append(frame)
        return index_of[frame]

    base = to_rgb_frame(read_png(os.path.join(PET, "finn_64.png")))
    raw = [base, blink_frame(base)]   # Bild 0: Grundbild, Bild 1: blinzeln
    lengths = []
    for name in ANIMS:
        folder = os.path.join(PET, "anim", name)
        files = sorted((f for f in os.listdir(folder) if f.startswith("frame_")),
                       key=lambda f: int(f[6:-4]))
        raw += [to_rgb_frame(read_png(os.path.join(folder, f))) for f in files]
        lengths.append(len(files))
    raw = reduce_colors(raw, {c for c in raw[0] + raw[1] if c is not None})

    add(raw[0])
    add(raw[1])
    anims, pos = [], 2
    for name, n in zip(ANIMS, lengths):
        anims.append((name, [add(f) for f in raw[pos:pos + n]]))
        pos += n

    colors = sorted({c for f in frames for c in f if c is not None})
    assert len(colors) <= 255, f"{len(colors)} Farben - mehr als 255, Palette verkleinern"
    color_index = {c: i + 1 for i, c in enumerate(colors)}

    h = [
        "#pragma once",
        "// Automatisch erzeugt von tools/make_finn_sprites.py - nicht von Hand bearbeiten.",
        "#include <stdint.h>",
        "",
        f"constexpr int FINN_SIZE = {SIZE};",
        f"constexpr int FINN_PALETTE_SIZE = {len(colors) + 1};",
        "extern const uint32_t FINN_PALETTE[FINN_PALETTE_SIZE];  // 0xRRGGBB, Index 0 = durchsichtig",
        "",
        f"constexpr int FINN_FRAME_COUNT = {len(frames)};",
        "extern const uint8_t *const FINN_FRAMES[FINN_FRAME_COUNT];  // FINN_SIZE x FINN_SIZE Paletten-Indizes",
        "constexpr int FINN_FRAME_BASE = 0;   // sitzt, Augen offen",
        "constexpr int FINN_FRAME_BLINK = 1;  // sitzt, Augen zu",
        "",
        "enum FinnAnim {",
    ] + [f"  FINN_{name.upper()}," for name, _ in anims] + [
        "  FINN_ANIM_COUNT",
        "};",
        "",
        "struct FinnAnimDef {",
        "  uint8_t count;",
        "  const uint16_t *frames;  // Indizes in FINN_FRAMES",
        "};",
        "extern const FinnAnimDef FINN_ANIMS[FINN_ANIM_COUNT];",
        "",
    ]

    c = ["// Automatisch erzeugt von tools/make_finn_sprites.py - nicht von Hand bearbeiten.",
         '#include "finn_sprites.h"', "",
         "const uint32_t FINN_PALETTE[FINN_PALETTE_SIZE] = {",
         "    0x000000,"]
    for i in range(0, len(colors), 8):
        c.append("    " + ", ".join(f"0x{col:06X}" for col in colors[i:i + 8]) + ",")
    c += ["};", ""]
    for n, frame in enumerate(frames):
        values = [0 if p is None else color_index[p] for p in frame]
        c.append(f"static const uint8_t frame{n}[] = {{")
        for i in range(0, len(values), 32):
            c.append("    " + ",".join(str(v) for v in values[i:i + 32]) + ",")
        c.append("};")
    c += ["", "const uint8_t *const FINN_FRAMES[FINN_FRAME_COUNT] = {"]
    c += ["    " + ", ".join(f"frame{n}" for n in range(i, min(i + 10, len(frames)))) + ","
          for i in range(0, len(frames), 10)]
    c += ["};", ""]
    for name, idx in anims:
        c.append(f"static const uint16_t anim_{name}[] = {{{', '.join(map(str, idx))}}};")
    c += ["", "const FinnAnimDef FINN_ANIMS[FINN_ANIM_COUNT] = {"]
    c += [f"    {{{len(idx)}, anim_{name}}}," for name, idx in anims]
    c += ["};", ""]

    with open(os.path.join(ROOT, "include", "finn_sprites.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(h))
    with open(os.path.join(ROOT, "src", "finn_sprites.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(c))
    print(f"{len(frames)} Bilder ({len(frames) * SIZE * SIZE // 1024} KB), {len(colors)} Farben, "
          f"{len(anims)} Animationen -> include/finn_sprites.h, src/finn_sprites.cpp")


if __name__ == "__main__":
    main()
