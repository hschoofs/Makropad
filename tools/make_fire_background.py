"""Belebt einen fertigen Kamin-Hintergrund (80x80 PNG, z. B. von PixelLab): flackerndes Feuer, Funken, Kerzen, Schein.

Aufruf:
  python tools/make_fire_background.py BILD NAME [--fire X0,Y0,X1,Y1] [--candles X0,Y0,X1,Y1]
                                        [--finn-x N] [--finn-y N] [--shadow P] [--tint RRGGBB,P]

  BILD       80x80 PNG (Standbild mit Kaminfeuer)
  NAME       Name des Hintergrunds, z. B. fireplace
  --fire     Rechteck um die Feueroeffnung (Standard 10,30,34,56)
  --candles  Rechteck um die Kerzenflammen (Standard keins)
  --finn-x, --finn-y, --shadow, --tint  Finns Position und Aussehen, wie bei make_background.py

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Feuer: helle, warme Pixel im Rechteck sind Flammen. Ihre Farben bilden eine Leiter von dunkelrot bis gelbweiss;
jede Flamme springt um bis zu zwei Stufen, gesteuert von einer Welle, die nach oben laeuft (die Hitze steigt).
Ueber den Flammen zuengeln einzelne Spitzen. Funken steigen aus der Glut und verloeschen. Kerzenflammen flackern
leicht. Der Raum wird im Takt des Feuers etwas heller und dunkler (nahe am Kamin staerker).
Alles geht in der Schleife genau auf.
"""

import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_background import N, add_look_args, look_from_args, lum, save_background  # noqa: E402
from make_snow_background import mix, read_bg  # noqa: E402

FRAMES = 60          # Bilder pro Schleife
FRAME_CS = 9         # 90 ms pro Bild -> 5,4 s Schleife
FLICKER = 2          # Stufen auf der Farbleiter nach oben/unten
SPARKS = 5
SPARK_LIFE = 12
SPARK = (255, 236, 150)
SPARK_DIM = (230, 130, 60)
GLOW = (255, 170, 90)
GLOW_LEVELS = (-0.06, -0.03, 0.0, 0.03, 0.06)  # Helligkeit des Raums (begrenzt die Farbanzahl)
GLOW_REACH = 70      # so weit (Pixel) reicht der Schein


def is_flame(c):
    r, g, b = c
    return r > 170 and r > b + 70 and lum(c) > 105


def wave(f, *terms):
    """Summe von Sinuswellen, jede mit ganzer Zahl Schwingungen pro Schleife"""
    return sum(a * math.sin(2 * math.pi * (k * f / FRAMES) + p) for a, k, p in terms)


def animate(img, fire_box, candle_box):
    random.seed(3)
    x0, y0, x1, y1 = fire_box
    flames = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1) if is_flame(img[y][x])]
    flame_set = set(flames)
    ramp = sorted({img[y][x] for x, y in flames}, key=lum)
    rank = {c: i for i, c in enumerate(ramp)}
    cx = sum(x for x, _ in flames) / len(flames)
    cy = sum(y for _, y in flames) / len(flames)
    top = min(y for _, y in flames)
    # Zuengeln: dunkle Pixel direkt ueber einer Flamme
    tips = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)
            if (x, y) not in flame_set and (x, y + 1) in flame_set and lum(img[y][x]) < 90]
    candles = []
    if candle_box:
        a, b, c, d = candle_box
        candles = [(x, y) for y in range(b, d + 1) for x in range(a, c + 1) if is_flame(img[y][x])]
    phase = {p: random.uniform(0, 2 * math.pi) for p in flames + tips + candles}
    glow_weight = [[max(0.0, 1 - math.hypot(x - cx, y - cy) / GLOW_REACH) for x in range(N)] for y in range(N)]
    sparks = [{"offset": i * FRAMES // SPARKS + random.randrange(4), "x": random.uniform(cx - 6, cx + 6),
               "drift": random.choice((-0.25, -0.1, 0.1, 0.25))} for i in range(SPARKS)]

    frames = []
    for f in range(FRAMES):
        # Raum: gemeinsamer Takt des Feuers
        g = wave(f, (0.6, 3, 0.0), (0.4, 7, 1.3))
        frame = [row[:] for row in img]
        for y in range(N):
            for x in range(N):
                if (x, y) in flame_set:
                    continue
                level = GLOW_LEVELS[max(0, min(4, 2 + round(2 * g * glow_weight[y][x] * 1.6)))]
                if level > 0:
                    frame[y][x] = mix(img[y][x], GLOW, level)
                elif level < 0:
                    frame[y][x] = mix(img[y][x], (0, 0, 0), -level)
        # Flammen: Welle laeuft nach oben
        for x, y in flames:
            w = wave(f, (0.55, 4, y * 0.7 + phase[(x, y)] * 0.3), (0.45, 9, x * 1.1 + y * 0.5))
            k = max(0, min(len(ramp) - 1, rank[img[y][x]] + round(w * FLICKER + 0.4 * g)))
            frame[y][x] = ramp[k]
        # Zuengeln
        for x, y in tips:
            w = wave(f, (1.0, 5, phase[(x, y)] + y * 0.8))
            if w > 0.55:
                frame[y][x] = ramp[len(ramp) // 3]
        # Kerzen
        for x, y in candles:
            w = wave(f, (1.0, 6, phase[(x, y)]))
            if w < -0.5:
                frame[y][x] = mix(img[y][x], (0, 0, 0), 0.25)
            elif w > 0.6:
                frame[y][x] = mix(img[y][x], (255, 250, 220), 0.35)
        # Funken
        for s in sparks:
            age = (f + s["offset"]) % FRAMES
            if age >= SPARK_LIFE:
                continue
            x = round(s["x"] + s["drift"] * age + 0.6 * math.sin(age * 1.3))
            y = round(top + 2 - age * 1.2)
            if 0 <= x < N and 0 <= y < N and y >= y0 - 4:
                frame[y][x] = SPARK if age < SPARK_LIFE // 2 else SPARK_DIM
        frames.append(frame)
    return frames, len(flames), len(candles)


def box(text):
    return tuple(int(v) for v in text.split(",")) if text else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    ap.add_argument("--fire", default="10,30,34,56")
    ap.add_argument("--candles", default=None)
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)
    img = read_bg(args.image)
    frames, flames, candles = animate(img, box(args.fire), box(args.candles))
    colors, size = save_background(args.name, img, frames, FRAME_CS, comment, look)
    print(f"{args.name}: {flames} Flammen-Pixel, {candles} Kerzen-Pixel, {SPARKS} Funken, {colors} Farben, "
          f"{len(frames)} Bilder ({FRAMES * FRAME_CS / 100:.1f} s Schleife), {size // 1024} KB")


if __name__ == "__main__":
    main()
