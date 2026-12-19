"""Belebt einen fertigen Fenster-Hintergrund (80x80 PNG, z. B. von PixelLab): Regen draussen, Tropfen auf der Scheibe.

Aufruf:
  python tools/make_rain_background.py BILD NAME [--finn-x N] [--finn-y N] [--shadow P] [--tint RRGGBB,P]

  BILD     80x80 PNG (Standbild mit Fenster; die Scheiben sind blaugrau)
  NAME     Name des Hintergrunds, z. B. rain
  --finn-x, --finn-y, --shadow, --tint  Finns Position und Aussehen, wie bei make_background.py

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Glas: blaugraue Pixel (blau deutlich ueber rot) sind Scheibe; Rahmen, Pflanze und Decke bleiben unveraendert.
Regen: schmale, leicht schraege Streifen fallen schnell hinter der Scheibe, sie hellen das Glas nur etwas auf.
Tropfen: haengen eine Weile an der Scheibe, rutschen dann nach unten und ziehen eine kurze, verblassende Spur.
Alles geht in der Schleife genau auf.
"""

import argparse
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_background import N, add_look_args, look_from_args, save_background  # noqa: E402
from make_snow_background import mix, read_bg  # noqa: E402

FRAMES = 80          # Bilder pro Schleife
FRAME_CS = 10        # 100 ms pro Bild -> 8 s Schleife
STREAKS = 26         # Regenstreifen hinter der Scheibe
STREAK_SPEED = 4     # Pixel pro Bild (FRAMES * Tempo ist ein Vielfaches von N: die Schleife geht auf)
STREAK_LEN = 4
STREAK_SLANT = 4     # ein Pixel nach rechts je 4 Pixel nach unten
RAIN = (206, 218, 236)
STREAK_LEVELS = (0.5, 0.36, 0.22, 0.1)  # Kopf bis Ende
DROPS = 7
DROP_HOLD = 34       # so lange haengt ein Tropfen still
DROP_SPEED = 1       # Pixel pro Bild beim Rutschen
DROP_LIGHT = (236, 242, 248)
TRAIL_FADE = 14      # Bilder, bis die Spur verschwunden ist
TRAIL_LEVELS = (0.22, 0.12)


def is_glass(c):
    r, g, b = c
    return b > r + 12 and b > 60


def animate(img):
    random.seed(5)
    glass = [[is_glass(img[y][x]) for x in range(N)] for y in range(N)]
    streaks = [(random.randrange(N), random.randrange(N)) for _ in range(STREAKS)]
    # Tropfen nur dort, wo unter ihnen ein Stueck Scheibe ist
    starts = [(x, y) for y in range(8, 40) for x in range(N)
              if all(glass[y + d][x] for d in range(0, 12))]
    drops = []
    for i in range(DROPS):
        x, y = random.choice(starts)
        drops.append({"x": x, "y": y, "offset": i * FRAMES // DROPS + random.randrange(6)})

    frames = []
    for f in range(FRAMES):
        frame = [row[:] for row in img]

        def tint(x, y, t, color=RAIN):
            if 0 <= x < N and 0 <= y < N and glass[y][x]:
                frame[y][x] = mix(frame[y][x], color, t)

        # Regen hinter der Scheibe
        for x0, y0 in streaks:
            head = (y0 + STREAK_SPEED * f) % N
            for k, level in enumerate(STREAK_LEVELS[:STREAK_LEN]):
                y = head - k
                x = (x0 + (y0 + STREAK_SPEED * f - k) // STREAK_SLANT) % N
                tint(x, y % N, level)
        # Tropfen auf der Scheibe
        for d in drops:
            age = (f + d["offset"]) % FRAMES
            x, y0 = d["x"], d["y"]
            # Rutschen bis zum Ende der Scheibe
            bottom = y0
            while bottom + 1 < N and glass[bottom + 1][x]:
                bottom += 1
            if age < DROP_HOLD:
                y = y0
            else:
                y = y0 + (age - DROP_HOLD) * DROP_SPEED
            if y > bottom:
                # unten angekommen: Spur verblasst noch
                y = None
            # Spur hinter dem rutschenden Tropfen
            if age >= DROP_HOLD:
                slid_until = min(bottom, y0 + (age - DROP_HOLD) * DROP_SPEED)
                for ty in range(y0, slid_until):
                    since = (age - DROP_HOLD) - (ty - y0) // DROP_SPEED
                    if since < TRAIL_FADE:
                        tint(x, ty, TRAIL_LEVELS[0] if since < TRAIL_FADE // 2 else TRAIL_LEVELS[1], DROP_LIGHT)
            if y is not None:
                tint(x, y, 0.85, DROP_LIGHT)          # Glanzlicht
                if y + 1 < N and glass[y + 1][x]:
                    frame[y + 1][x] = mix(img[y + 1][x], (0, 0, 0), 0.25)  # Schatten unter dem Tropfen
                tint(x + 1, y, 0.3, DROP_LIGHT)
        frames.append(frame)
    return frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)
    img = read_bg(args.image)
    frames = animate(img)
    colors, size = save_background(args.name, img, frames, FRAME_CS, comment, look)
    print(f"{args.name}: {STREAKS} Regenstreifen, {DROPS} Tropfen, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS / 100:.1f} s Schleife), {size // 1024} KB")


if __name__ == "__main__":
    main()
