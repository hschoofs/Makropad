"""Macht aus einem Foto einen animierten Pixel-Art-Hintergrund fuer Finn (80x80, Lichterkette funkelt).

Aufruf (Windows; das Foto wird mit dem in Windows eingebauten .NET-Bildmodul gelesen):
  python tools/make_background.py FOTO NAME X Y GROESSE [--finn-x N] [--finn-y N] [--shadow P] [--tint RRGGBB,P]

  FOTO     Originalbild (liegt in assets/backgrounds/source/, nicht im Repository)
  NAME     Name des Hintergrunds, z. B. christmas
  X Y      linke obere Ecke des quadratischen Ausschnitts im Foto (Pixel)
  GROESSE  Kantenlaenge des Ausschnitts im Foto (Pixel)
  --finn-x, --finn-y  Finns linke obere Ecke (logische Pixel 0..16, Standard 8 = Mitte)
  --shadow  Schatten unter Finn in Prozent (Standard 40, 0 = keiner)
  --tint    Finn im Licht der Szene einfaerben, z. B. 6080C0,15 (Farbe, Prozent)
  Diese Werte stehen als Kommentar im GIF ("makropad finn_x=12 finn_y=8 shadow=40 tint=..."), die Firmware
  liest sie beim Laden. Die Vorschau zeigt Finn genauso.

Ausgabe in assets/backgrounds/:
  NAME_80.png             Standbild
  NAME/frame_NN.png       alle Bilder der Animation
  NAME.gif                Geraetefassung (80x80, Endlosschleife) -> auf dem Laufwerk in den Ordner backgrounds/
  NAME_preview.gif        Vorschau 240x240 mit Finn, runde Maske

Ablauf: Ausschnitt -> 80x80 (Mittelwert je Block) -> Palette per k-means -> Einzelpixel-Rauschen entfernen.
Helle Lichterketten-Punkte vor dunklem Grund werden zu einzelnen Laempchen mit Abstand; jedes glimmt mit
eigenem Takt langsam auf und ab, helle Laempchen werfen einen leichten Schein auf die Nachbarpixel.
"""

import argparse
import collections
import math
import os
import random
import struct
import subprocess
import tempfile
import zlib

from make_finn_sprites import read_png

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT_DIR = os.path.join(ROOT, "assets", "backgrounds")
N = 80                 # Kantenlaenge des Hintergrunds
COLORS = 32            # Palette (ohne Laempchen-Farben)
FRAMES = 24            # Bilder pro Schleife
FRAME_CS = 15          # 150 ms pro Bild -> 3,6 s pro Schleife
LAMP = (255, 228, 150)  # warmweisses Laempchen, volle Helligkeit
LAMP_LEVELS = 8        # Helligkeitsstufen (begrenzt die Farbanzahl)
LAMP_MIN = 0.08        # gedimmtes Laempchen: kaum heller als der Zweig
GLOW_LEVELS = 3        # Stufen des Scheins
GLOW_SIDE = 0.45       # Schein auf die 4 direkten Nachbarn bei voller Helligkeit
GLOW_DIAG = 0.20       # Schein auf die 4 schraegen Nachbarn


def lum(c):
    return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]


def d2(a, b):
    return sum((p - q) ** 2 for p, q in zip(a, b))


def mix(a, b, t):
    return tuple(round(p + (q - p) * t) for p, q in zip(a, b))


def load_photo(path):
    """Foto -> (Breite, Hoehe, Funktion rgb(x, y)) ueber System.Drawing"""
    raw = tempfile.mktemp(suffix=".bgr")
    script = (
        "Add-Type -AssemblyName System.Drawing;"
        f"$b=[System.Drawing.Bitmap]::FromFile('{os.path.abspath(path)}');"
        "$r=New-Object System.Drawing.Rectangle 0,0,$b.Width,$b.Height;"
        "$d=$b.LockBits($r,[System.Drawing.Imaging.ImageLockMode]::ReadOnly,"
        "[System.Drawing.Imaging.PixelFormat]::Format24bppRgb);"
        "$a=New-Object byte[] ($d.Stride*$b.Height);"
        "[System.Runtime.InteropServices.Marshal]::Copy($d.Scan0,$a,0,$a.Length);"
        "$b.UnlockBits($d);"
        f"[System.IO.File]::WriteAllBytes('{raw}',$a);"
        "Write-Output \"$($b.Width) $($b.Height) $($d.Stride)\";$b.Dispose()"
    )
    out = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True, check=True)
    w, h, stride = (int(v) for v in out.stdout.split())
    data = open(raw, "rb").read()
    os.remove(raw)

    def rgb(x, y):
        i = y * stride + x * 3
        return (data[i + 2], data[i + 1], data[i])
    return w, h, rgb


def pixelate(rgb, x0, y0, size):
    """Ausschnitt -> 80x80 Palettenbild + Laempchen-Positionen"""
    block = size / N
    is_bright = lambda p: lum(p) > 200 and p[0] >= p[2]
    cells = [[None] * N for _ in range(N)]
    score = {}
    for ty in range(N):
        for tx in range(N):
            px = [rgb(x, y) for y in range(y0 + int(ty * block), y0 + int((ty + 1) * block))
                  for x in range(x0 + int(tx * block), x0 + int((tx + 1) * block))]
            bright = [p for p in px if is_bright(p)]
            rest = [p for p in px if lum(p) < 140] or px  # ohne Licht und Lichtschimmer
            cells[ty][tx] = tuple(sum(p[i] for p in px) // len(px) for i in range(3))
            darkbg = tuple(sum(p[i] for p in rest) // len(rest) for i in range(3))
            # helle Punkte vor dunklem Grund (Zweige) werden Laempchen oder verschwinden ganz,
            # damit kein starrer Lichtfleck neben den funkelnden Laempchen bleibt
            if len(bright) > 0.04 * len(px) and lum(darkbg) < 110:
                score[(tx, ty)] = len(bright)
                cells[ty][tx] = darkbg
    lamps = set()
    for (tx, ty), _ in sorted(score.items(), key=lambda kv: -kv[1]):
        if not any((tx + dx, ty + dy) in lamps for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
            lamps.add((tx, ty))

    pts = [c for row in cells for c in row]
    random.seed(2)
    cent = random.sample(pts, COLORS)
    for _ in range(25):
        groups = [[] for _ in cent]
        for p in pts:
            groups[min(range(len(cent)), key=lambda k: d2(p, cent[k]))].append(p)
        cent = [tuple(sum(c[i] for c in g) // len(g) for i in range(3)) if g else cent[k]
                for k, g in enumerate(groups)]
    img = [[cent[min(range(len(cent)), key=lambda k: d2(cells[y][x], cent[k]))] for x in range(N)] for y in range(N)]

    # Einzelpixel ohne gleichfarbigen Nachbarn, die nur leicht abweichen -> Mehrheitsfarbe
    for _ in range(2):
        new = [row[:] for row in img]
        for y in range(N):
            for x in range(N):
                nb = [img[y + dy][x + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1)
                      if (dx or dy) and 0 <= x + dx < N and 0 <= y + dy < N]
                if img[y][x] in nb:
                    continue
                major = collections.Counter(nb).most_common(1)[0][0]
                if d2(img[y][x], major) < 45 * 45:
                    new[y][x] = major
        img = new

    # uebrig gebliebene Lichtschimmer zwischen dunklen Zweigen: Laempchen daraus machen oder entfernen
    for y in range(N):
        for x in range(N):
            if (x, y) in lamps or lum(img[y][x]) < 140:
                continue
            dark = [img[y + dy][x + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1)
                    if (dx or dy) and 0 <= x + dx < N and 0 <= y + dy < N and lum(img[y + dy][x + dx]) < 100
                    and img[y + dy][x + dx][1] >= img[y + dy][x + dx][0]]  # Zweige, kein brauner Boden
            if len(dark) < 4:
                continue
            if not any((x + dx, y + dy) in lamps for dx in (-1, 0, 1) for dy in (-1, 0, 1)):
                lamps.add((x, y))
            img[y][x] = collections.Counter(dark).most_common(1)[0][0]
    return img, lamps


def animate(img, lamps):
    """Bilder der Schleife: jedes Laempchen glimmt mit eigener Phase langsam auf und ab"""
    random.seed(7)
    phase = {p: random.random() for p in lamps}
    speed = {p: random.choice((1, 1, 2)) for p in lamps}  # die meisten 3,6 s, einige doppelt so schnell
    frames = []
    for f in range(FRAMES):
        frame = [row[:] for row in img]
        for (x, y) in lamps:
            t = (f / FRAMES * speed[(x, y)] + phase[(x, y)]) % 1.0
            level = (1 - math.cos(2 * math.pi * t)) / 2           # 0..1, weich
            step = round(level * (LAMP_LEVELS - 1)) / (LAMP_LEVELS - 1)
            base = img[y][x]
            frame[y][x] = mix(base, LAMP, LAMP_MIN + (1 - LAMP_MIN) * step)
            # Schein auf die Zweige daneben (in wenigen Stufen, damit die Farbanzahl klein bleibt)
            glow = round(step * GLOW_LEVELS) / GLOW_LEVELS
            if glow <= 0:
                continue
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nx, ny = x + dx, y + dy
                    if (dx or dy) and 0 <= nx < N and 0 <= ny < N and (nx, ny) not in lamps:
                        strength = GLOW_SIDE if dx == 0 or dy == 0 else GLOW_DIAG
                        frame[ny][nx] = mix(img[ny][nx], LAMP, strength * glow)
        frames.append(frame)
    return frames


def write_png(path, rows):
    h, w = len(rows), len(rows[0])
    raw = b"".join(b"\x00" + bytes(v for p in row for v in (*p, 255)) for row in rows)
    chunk = lambda k, d: struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def lzw(indices, min_size):
    clear, eoi = 1 << min_size, (1 << min_size) + 1
    out = bytearray()
    buf = nbits = 0

    def emit(code, size):
        nonlocal buf, nbits
        buf |= code << nbits
        nbits += size
        while nbits >= 8:
            out.append(buf & 255)
            buf >>= 8
            nbits -= 8

    size = min_size + 1
    table = {(i,): i for i in range(clear)}
    nxt = eoi + 1
    emit(clear, size)
    w = ()
    for k in indices:
        wk = w + (k,)
        if wk in table:
            w = wk
            continue
        emit(table[w], size)
        if nxt < 4096:
            table[wk] = nxt
            nxt += 1
            if nxt > (1 << size) and size < 12:
                size += 1
        else:
            emit(clear, size)
            table = {(i,): i for i in range(clear)}
            nxt, size = eoi + 1, min_size + 1
        w = (k,)
    if w:
        emit(table[w], size)
    emit(eoi, size)
    if nbits:
        out.append(buf & 255)
    return bytes(out)


def write_gif(path, frames, delay_cs, comment=None):
    """frames: Bilder als Zeilen von (r, g, b); hoechstens 256 Farben insgesamt"""
    h, w = len(frames[0]), len(frames[0][0])
    palette = sorted({p for f in frames for row in f for p in row})
    assert len(palette) <= 256, f"{len(palette)} Farben"
    index = {c: i for i, c in enumerate(palette)}
    bits = max(1, (len(palette) - 1).bit_length())
    palette += [(0, 0, 0)] * ((1 << bits) - len(palette))
    data = bytearray(b"GIF89a" + struct.pack("<HHBBB", w, h, 0x80 | (bits - 1), 0, 0))
    for c in palette:
        data += bytes(c)
    data += b"\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00"
    if comment:
        text = comment.encode("ascii")
        assert len(text) < 256
        data += b"\x21\xfe" + bytes([len(text)]) + text + b"\x00"
    min_size = max(2, bits)
    for f in frames:
        data += b"\x21\xf9\x04\x00" + struct.pack("<H", delay_cs) + b"\x00\x00"
        data += b"\x2c" + struct.pack("<HHHHB", 0, 0, w, h, 0)
        packed = lzw([index[p] for row in f for p in row], min_size)
        data.append(min_size)
        for i in range(0, len(packed), 255):
            data.append(len(packed[i:i + 255]))
            data += packed[i:i + 255]
        data.append(0)
    data += b"\x3b"
    with open(path, "wb") as fh:
        fh.write(data)


def limit_colors(frames, limit=256):
    """Hoechstens `limit` Farben in allen Bildern: die haeufigsten bleiben, seltene werden auf die naechste gelegt"""
    count = collections.Counter(p for f in frames for row in f for p in row)
    if len(count) <= limit:
        return frames
    kept = [c for c, _ in count.most_common(limit)]
    keep = set(kept)

    def dist(a, b):
        return 2 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 3 * (a[2] - b[2]) ** 2

    mapping = {c: c if c in keep else min(kept, key=lambda k: dist(c, k)) for c in count}
    print(f"Palette: {len(count)} Farben auf {limit} reduziert")
    return [[[mapping[p] for p in row] for row in f] for f in frames]


def save_background(name, img, frames, frame_cs, comment, look):
    """Schreibt NAME_80.png, NAME/frame_NN.png, NAME.gif und NAME_preview.gif; -> (Farben, Bytes)"""
    frames = limit_colors(frames)
    folder = os.path.join(OUT_DIR, name)
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old.startswith("frame_"):
            os.remove(os.path.join(folder, old))
    for i, f in enumerate(frames):
        write_png(os.path.join(folder, f"frame_{i:02d}.png"), f)
    write_png(os.path.join(OUT_DIR, f"{name}_80.png"), img)
    write_gif(os.path.join(OUT_DIR, f"{name}.gif"), frames, frame_cs, comment=comment)
    write_gif(os.path.join(OUT_DIR, f"{name}_preview.gif"), limit_colors(preview(frames, **look)), frame_cs)
    colors = len({p for f in frames for row in f for p in row})
    return colors, os.path.getsize(os.path.join(OUT_DIR, f"{name}.gif"))


# Schatten unter Finn wie in der Firmware (src/pet.cpp): Ellipse relativ zu Finns Ecke
SHADOW_CX, SHADOW_CY, SHADOW_RX, SHADOW_RY = 28, 62, 24, 4  # in Finns Bild (schaut nach rechts)
FACE_LEFT = True  # wie config::PET_FACE_LEFT: auf dem Display schaut Finn nach links (Bild gespiegelt)


def add_look_args(ap):
    ap.add_argument("--finn-x", type=int, default=8)
    ap.add_argument("--finn-y", type=int, default=8)
    ap.add_argument("--shadow", type=int, default=40)
    ap.add_argument("--tint", default=None, help="RRGGBB,Prozent")


def look_from_args(args):
    """-> (Kommentar fuer das GIF, Parameter fuer preview)"""
    assert 0 <= args.finn_x <= 16 and 0 <= args.finn_y <= 16, "Finn muss ganz im Bild liegen (0..16)"
    assert 0 <= args.shadow <= 100
    comment = f"makropad finn_x={args.finn_x} finn_y={args.finn_y} shadow={args.shadow}"
    tint = None
    if args.tint:
        color, pct = args.tint.split(",")
        rgb = int(color, 16)
        tint = ((rgb >> 16, (rgb >> 8) & 255, rgb & 255), int(pct))
        comment += f" tint={color.upper()},{int(pct)}"
    return comment, dict(finn_x=args.finn_x, finn_y=args.finn_y, shadow=args.shadow, tint=tint)


def with_shadow(f, finn_x, finn_y, shadow):
    if not shadow:
        return f
    f = [row[:] for row in f]
    cx, cy = finn_x + (63 - SHADOW_CX if FACE_LEFT else SHADOW_CX), finn_y + SHADOW_CY
    for y in range(cy - SHADOW_RY, cy + SHADOW_RY + 1):
        for x in range(cx - SHADOW_RX, cx + SHADOW_RX + 1):
            if not (0 <= x < N and 0 <= y < N):
                continue
            d = ((x - cx) / SHADOW_RX) ** 2 + ((y - cy) / SHADOW_RY) ** 2
            if d > 1:
                continue
            s = shadow if d < 0.45 else (shadow * 2 // 3 if d < 0.75 else shadow // 3)
            f[y][x] = mix(f[y][x], (0, 0, 0), s / 100)
    return f


def preview(frames, finn_x, finn_y, shadow=40, tint=None):
    """240x240 mit Finn (3-fach) wie auf dem Display: Schatten, Einfaerbung, runde Maske"""
    finn = read_png(os.path.join(ROOT, "assets", "pet", "finn_64.png"))
    if FACE_LEFT:
        finn = [row[::-1] for row in finn]
    if tint:
        finn = [[(*mix(p[:3], tint[0], tint[1] / 100), p[3]) for p in row] for row in finn]
    out = []
    for f in frames:
        f = with_shadow(f, finn_x, finn_y, shadow)
        rows = []
        for y in range(240):
            row = []
            for x in range(240):
                if (x - 119.5) ** 2 + (y - 119.5) ** 2 > 120 ** 2:
                    row.append((20, 20, 20))
                    continue
                lx, ly = x // 3, y // 3
                c = f[ly][lx]
                fx, fy = lx - finn_x, ly - finn_y
                if 0 <= fx < 64 and 0 <= fy < 64 and finn[fy][fx][3] >= 128:
                    c = finn[fy][fx][:3]
                row.append(c)
            rows.append(row)
        out.append(rows)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("photo")
    ap.add_argument("name")
    ap.add_argument("x", type=int)
    ap.add_argument("y", type=int)
    ap.add_argument("size", type=int)
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)

    w, h, rgb = load_photo(args.photo)
    assert args.x + args.size <= w and args.y + args.size <= h, "Ausschnitt liegt nicht ganz im Foto"
    img, lamps = pixelate(rgb, args.x, args.y, args.size)
    frames = animate(img, lamps)

    folder = os.path.join(OUT_DIR, args.name)
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old.startswith("frame_"):
            os.remove(os.path.join(folder, old))
    for i, f in enumerate(frames):
        write_png(os.path.join(folder, f"frame_{i:02d}.png"), f)
    write_png(os.path.join(OUT_DIR, f"{args.name}_80.png"), frames[0])
    write_gif(os.path.join(OUT_DIR, f"{args.name}.gif"), frames, FRAME_CS, comment=comment)
    write_gif(os.path.join(OUT_DIR, f"{args.name}_preview.gif"), preview(frames, **look), FRAME_CS)
    colors = len({p for f in frames for row in f for p in row})
    print(f"{args.name}: {len(lamps)} Laempchen, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS * 10 / 1000:.1f} s Schleife)")


if __name__ == "__main__":
    main()
