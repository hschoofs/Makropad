"""Belebt einen fertigen Wiesen-Hintergrund (80x80 PNG, z. B. von PixelLab): Wind im Gras, Schmetterlinge.

Aufruf:
  python tools/make_meadow_background.py BILD NAME [--grass-from Y] [--finn-x N] [--finn-y N] [--shadow P]
                                          [--tint RRGGBB,P]

  BILD          80x80 PNG (Standbild mit Wiese)
  NAME          Name des Hintergrunds, z. B. meadow
  --grass-from  Wind nur unterhalb dieser Zeile (Standard 44, darueber Himmel und Huegel)
  --finn-x, --finn-y, --shadow, --tint  Finns Position und Aussehen, wie bei make_background.py

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Wind: eine Welle laeuft schraeg durch alle gruenen Pixel der Wiese, sie werden in drei Stufen etwas heller bzw.
dunkler (wie beim Garten). Schmetterlinge: 5 Pixel breit, Fluegel schlagen auf und zu (4 Bilder), jeder fliegt
eine eigene geschlossene Bahn (ganze Zahl Schwingungen pro Schleife) vor einem Grund, von dem er sich abhebt
(der weisse vor den Huegeln, der gelbe vor dem Himmel). Alles geht in der Schleife genau auf.
"""

import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_background import N, add_look_args, look_from_args, save_background  # noqa: E402
from make_garden_background import is_leaf, scale  # noqa: E402
from make_snow_background import mix, read_bg  # noqa: E402

FRAMES = 96          # Bilder pro Schleife
FRAME_CS = 10        # 100 ms pro Bild -> 9,6 s Schleife
WIND_CYCLES = 3
WIND_LEN = 30
WIND_STRENGTH = 0.09
BODY = (52, 36, 30)
# Schmetterlinge: Fluegelfarbe hell/dunkel, Mittelpunkt der Bahn, Ausschlag x/y, Schwingungen x/y pro Schleife,
# Phase. Die Bahnen liegen links, rechts und ueber dem Kopf; hinter dem Tier verschwinden sie kurz.
BUTTERFLIES = [
    ((255, 255, 246), (196, 204, 190), (11, 42), (7, 5), (2, 3), 0.0),    # Kohlweissling vor den Huegeln
    ((255, 214, 64), (214, 150, 30), (64, 20), (10, 6), (2, 3), 1.7),     # Zitronenfalter am Himmel
    ((96, 150, 255), (50, 92, 210), (68, 52), (7, 5), (1, 2), 3.1),       # Blaeuling ueber dem Gras
    ((246, 124, 40), (176, 70, 26), (50, 8), (13, 3), (1, 2), 4.4),       # Kleiner Fuchs ueber dem Kopf
]
FLAP = 4             # Bilder pro Fluegelschlag (FRAMES ist ein Vielfaches)


def draw_butterfly(frame, x, y, wing, wing_dark, step):
    def put(px, py, c):
        if 0 <= px < N and 0 <= py < N:
            frame[py][px] = c

    if step == 0:         # Fluegel offen: 5 Pixel breit
        for dx in (-2, -1, 1, 2):
            put(x + dx, y - 1, wing)
            put(x + dx, y, wing if abs(dx) == 1 else wing_dark)
        put(x - 1, y + 1, wing_dark)
        put(x + 1, y + 1, wing_dark)
    elif step in (1, 3):  # halb hochgeklappt
        put(x - 1, y - 2, wing)
        put(x + 1, y - 2, wing)
        put(x - 1, y - 1, wing)
        put(x + 1, y - 1, wing)
        put(x - 1, y, wing_dark)
        put(x + 1, y, wing_dark)
    else:                 # zusammengeklappt: Fluegel stehen nach oben
        put(x, y - 3, wing)
        put(x, y - 2, wing)
        put(x + 1, y - 2, wing_dark)
    put(x, y - 1, BODY)
    put(x, y, BODY)
    put(x, y + 1, BODY)


def animate(img, grass_from):
    frames = []
    for f in range(FRAMES):
        frame = [row[:] for row in img]
        # Wind im Gras
        for y in range(grass_from, N):
            for x in range(N):
                c = img[y][x]
                if not is_leaf(c):
                    continue
                w = math.sin(2 * math.pi * (WIND_CYCLES * f / FRAMES - (x + 0.4 * y) / WIND_LEN))
                level = max(-1, min(1, round(w * 1.4)))
                if level:
                    frame[y][x] = scale(c, 1 + level * WIND_STRENGTH)
        # Schmetterlinge
        for i, (wing, dark, (cx, cy), (ax, ay), (kx, ky), p) in enumerate(BUTTERFLIES):
            t = 2 * math.pi * f / FRAMES
            x = round(cx + ax * math.sin(kx * t + p))
            y = round(cy + ay * math.sin(ky * t + p * 0.7) + 0.8 * math.sin(8 * t + i))
            draw_butterfly(frame, x, y, wing, dark, (f + i) % FLAP)
        frames.append(frame)
    return frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    ap.add_argument("--grass-from", type=int, default=44)
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)
    img = read_bg(args.image)
    frames = animate(img, args.grass_from)
    colors, size = save_background(args.name, img, frames, FRAME_CS, comment, look)
    print(f"{args.name}: {len(BUTTERFLIES)} Schmetterlinge, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS / 100:.1f} s Schleife), {size // 1024} KB")


if __name__ == "__main__":
    main()
