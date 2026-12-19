"""Belebt einen fertigen Garten-Hintergrund (80x80 PNG, z. B. von PixelLab): Wind in den Blaettern, Pusteblumen-Samen.

Aufruf:
  python tools/make_garden_background.py BILD NAME [--leaves-below Y] [--finn-x N] [--finn-y N] [--shadow P] [--tint RRGGBB,P]

  BILD     80x80 PNG (Standbild)
  NAME     Name des Hintergrunds, z. B. garden
  --leaves-below Y  Blaetter nur oberhalb dieser Zeile bewegen (Standard 46, darunter liegt der Rasen)
  --finn-x, --finn-y, --shadow, --tint  Finns Position und Aussehen, wie bei make_background.py

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Wind: eine Welle laeuft schraeg durch alle gruenen Pixel oberhalb des Rasens, sie werden in drei Stufen etwas heller
bzw. dunkler (wenige zusaetzliche Farben). Samen: einzelne helle Punkte schweben langsam nach rechts, pendeln leicht
und blenden ein und aus; jeder lebt eine halbe Schleife und taucht danach woanders auf. Alles geht in der Schleife
genau auf, darum gibt es keinen Sprung.
"""

import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_background import N, OUT_DIR, add_look_args, look_from_args, preview, write_gif, write_png  # noqa: E402
from make_snow_background import read_bg  # noqa: E402

FRAMES = 96          # Bilder pro Schleife
FRAME_CS = 10        # 100 ms pro Bild -> 9,6 s Schleife
WIND_CYCLES = 2      # Windwellen pro Schleife
WIND_LEN = 34        # Wellenlaenge in Pixeln
WIND_STRENGTH = 0.10 # heller/dunkler um so viel
SEEDS = 9
SEED_LIFE = FRAMES // 2
SEED_FADE = 8        # Bilder zum Ein- und Ausblenden
SEED_CORE = (255, 252, 238)
SEED_DIM = (214, 222, 200)    # beim Ein- und Ausblenden
SEED_FLUFF = (236, 240, 222)  # Flaum um grosse Samen


def scale(c, f):
    return tuple(max(0, min(255, round(v * f))) for v in c)


def is_leaf(c):
    r, g, b = c
    return g > r + 8 and g > b + 8


def animate(img, leaves_below):
    random.seed(7)
    frames = []
    seeds = [{"offset": random.randrange(SEED_LIFE), "big": i < 3} for i in range(SEEDS)]
    for f in range(FRAMES):
        frame = [row[:] for row in img]
        # Wind in den Blaettern
        for y in range(leaves_below):
            for x in range(N):
                c = img[y][x]
                if not is_leaf(c):
                    continue
                w = math.sin(2 * math.pi * (WIND_CYCLES * f / FRAMES - (x + 0.5 * y) / WIND_LEN))
                level = max(-1, min(1, round(w * 1.4)))
                if level:
                    frame[y][x] = scale(c, 1 + level * WIND_STRENGTH)
        # Pusteblumen-Samen
        for i, s in enumerate(seeds):
            t = f + s["offset"]
            age, life = t % SEED_LIFE, (t // SEED_LIFE) % (FRAMES // SEED_LIFE)
            rnd = random.Random(i * 100 + life)
            x0, y0 = rnd.uniform(-4, 50), rnd.uniform(6, 60)
            vx, vy = rnd.uniform(0.3, 0.55), rnd.uniform(-0.15, 0.04)
            phase = rnd.random()
            x = x0 + vx * age
            y = y0 + vy * age + 1.5 * math.sin(2 * math.pi * (age / 24 + phase))
            xi, yi = round(x), round(y)
            fading = age < SEED_FADE or age >= SEED_LIFE - SEED_FADE
            if not (0 <= xi < N and 0 <= yi < N):
                continue
            frame[yi][xi] = SEED_DIM if fading else SEED_CORE
            if s["big"] and not fading:
                for dx, dy in ((-1, 0), (1, 0), (0, -1)):
                    px, py = xi + dx, yi + dy
                    if 0 <= px < N and 0 <= py < N:
                        frame[py][px] = SEED_FLUFF
        frames.append(frame)
    return frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    ap.add_argument("--leaves-below", type=int, default=46)
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)

    img = read_bg(args.image)
    frames = animate(img, args.leaves_below)

    folder = os.path.join(OUT_DIR, args.name)
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old.startswith("frame_"):
            os.remove(os.path.join(folder, old))
    for i, f in enumerate(frames):
        write_png(os.path.join(folder, f"frame_{i:02d}.png"), f)
    write_png(os.path.join(OUT_DIR, f"{args.name}_80.png"), img)
    write_gif(os.path.join(OUT_DIR, f"{args.name}.gif"), frames, FRAME_CS, comment=comment)
    write_gif(os.path.join(OUT_DIR, f"{args.name}_preview.gif"), preview(frames, **look), FRAME_CS)
    colors = len({p for f in frames for row in f for p in row})
    size = os.path.getsize(os.path.join(OUT_DIR, f"{args.name}.gif"))
    print(f"{args.name}: {SEEDS} Samen, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS / 100:.1f} s Schleife), {size // 1024} KB")


if __name__ == "__main__":
    main()
