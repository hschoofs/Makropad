"""Belebt einen fertigen Nacht-Hintergrund (80x80 PNG, z. B. von PixelLab): Sterne funkeln, eine Sternschnuppe,
Gluehwuermchen ueber der Wiese.

Aufruf:
  python tools/make_night_background.py BILD NAME [--stars N] [--meadow-from Y] [--finn-x N] [--finn-y N]
                                         [--shadow P] [--tint RRGGBB,P]

  BILD     80x80 PNG (Standbild mit Nachthimmel)
  NAME     Name des Hintergrunds, z. B. night
  --stars  so viele Sterne zusaetzlich zu denen im Bild (Standard 26)
  --meadow-from Y  Gluehwuermchen ab dieser Zeile (Standard 50)
  --finn-x, --finn-y, --shadow, --tint  Finns Position und Aussehen, wie bei make_background.py

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Himmel: helle Einzelpixel vor dunklem Grund sind Sterne; die Farben rund um sie sind Himmelsfarben, der Himmel ist
alles, was von oben ueber diese Farben erreichbar ist (Berge, Baeume und Mond gehoeren nicht dazu). Neue Sterne
nur mitten im Himmel und mit Abstand zueinander. Jeder Stern funkelt mit eigenem Takt (ganze Zahl pro Schleife),
helle Sterne zeigen im hellsten Moment ein kleines Kreuz. Alles geht in der Schleife genau auf.
"""

import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_background import N, OUT_DIR, add_look_args, look_from_args, lum, preview, write_gif, write_png  # noqa: E402
from make_snow_background import mix, read_bg  # noqa: E402

FRAMES = 80          # Bilder pro Schleife
FRAME_CS = 10        # 100 ms pro Bild -> 8 s Schleife
STAR = (255, 246, 216)
STAR_COOL = (200, 212, 255)
STAR_LEVELS = (0.25, 0.55, 1.0)  # Helligkeitsstufen (begrenzt die Farbanzahl)
# Sternschnuppe: ab Bild SHOOT_START, fliegt SHOOT_FRAMES Bilder, verglueht danach in SHOOT_FADE Bildern
SHOOT_START, SHOOT_FRAMES, SHOOT_FADE, SHOOT_TAIL = 28, 9, 3, 7
SHOOT_FROM, SHOOT_DIR, SHOOT_SPEED = (40, 17), (3, 1), 2.6  # rechts neben dem Kopf, unter dem Mond durch
FIREFLIES = 6
FIREFLY = (226, 255, 120)
FIREFLY_DIM = (120, 150, 70)


def neighbors(x, y):
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if (dx or dy) and 0 <= x + dx < N and 0 <= y + dy < N:
                yield x + dx, y + dy


def find_stars(img):
    stars = []
    for y in range(N):
        for x in range(N):
            around = [lum(img[ny][nx]) for nx, ny in neighbors(x, y)]
            # deutlich heller als alle Nachbarn, die selbst dunkel sind (schliesst den Mond aus)
            if lum(img[y][x]) > 70 and max(around) < 100 and lum(img[y][x]) - max(around) > 35:
                stars.append((x, y))
    return stars


def sky_mask(img, stars):
    sky_colors = {img[ny][nx] for x, y in stars for nx, ny in neighbors(x, y)}
    star_set = set(stars)
    mask = [[False] * N for _ in range(N)]
    todo = [(x, 0) for x in range(N) if img[0][x] in sky_colors]
    while todo:
        x, y = todo.pop()
        if mask[y][x]:
            continue
        mask[y][x] = True
        for nx, ny in neighbors(x, y):
            if not mask[ny][nx] and (img[ny][nx] in sky_colors or (nx, ny) in star_set):
                todo.append((nx, ny))
    return mask


def animate(img, extra, meadow_from):
    random.seed(5)
    stars = find_stars(img)
    mask = sky_mask(img, stars)
    base = [row[:] for row in img]
    # vorhandene Sterne aus dem Bild nehmen (sie funkeln jetzt selbst) und neue dazu
    bright = []
    for x, y in stars:
        bright.append((x, y, img[y][x]))
        others = [img[ny][nx] for nx, ny in neighbors(x, y) if mask[ny][nx]]
        base[y][x] = max(set(others), key=others.count) if others else img[y][x]
    taken = {(x, y) for x, y, _ in bright}
    candidates = [(x, y) for y in range(1, N - 1) for x in range(1, N - 1)
                  if all(mask[ny][nx] for nx, ny in neighbors(x, y))]
    random.shuffle(candidates)
    for x, y in candidates:
        if len(bright) >= len(stars) + extra:
            break
        if any(abs(x - tx) < 4 and abs(y - ty) < 4 for tx, ty in taken):
            continue
        taken.add((x, y))
        bright.append((x, y, STAR if random.random() < 0.6 else STAR_COOL))
    twinkle = [{"cycles": random.choice((1, 2, 3)), "phase": random.random(),
                "big": random.random() < 0.25} for _ in bright]

    flies = [{"x": random.uniform(4, N - 4), "y": random.uniform(meadow_from, N - 6),
              "rx": random.uniform(2, 5), "ry": random.uniform(1, 3), "cx": random.choice((1, 2)),
              "cy": random.choice((1, 2, 3)), "glow": random.choice((1, 2)), "phase": random.random()}
             for _ in range(FIREFLIES)]

    frames = []
    for f in range(FRAMES):
        frame = [row[:] for row in base]
        for (x, y, color), tw in zip(bright, twinkle):
            w = 0.5 + 0.5 * math.sin(2 * math.pi * (tw["cycles"] * f / FRAMES + tw["phase"]))
            level = STAR_LEVELS[min(int(w * len(STAR_LEVELS)), len(STAR_LEVELS) - 1)]
            frame[y][x] = mix(base[y][x], color, level)
            if tw["big"] and level == 1.0:
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if 0 <= nx < N and 0 <= ny < N and mask[ny][nx]:
                        frame[ny][nx] = mix(base[ny][nx], color, 0.35)
        # Sternschnuppe: durchgehende Spur, die nach hinten ausblendet; nur im Himmel (verschwindet hinter Bergen)
        t = f - SHOOT_START
        if 0 <= t < SHOOT_FRAMES + SHOOT_FADE:
            length = math.hypot(*SHOOT_DIR)
            ux, uy = SHOOT_DIR[0] / length, SHOOT_DIR[1] / length
            head = SHOOT_SPEED * min(t, SHOOT_FRAMES - 1)
            fade = 1.0 if t < SHOOT_FRAMES else 1.0 - (t - SHOOT_FRAMES + 1) / (SHOOT_FADE + 1)
            done = set()
            for k in range(SHOOT_TAIL):
                d = head - k
                if d < 0:
                    break
                x, y = round(SHOOT_FROM[0] + ux * d), round(SHOOT_FROM[1] + uy * d)
                if (x, y) in done or not (0 <= x < N and 0 <= y < N and mask[y][x]):
                    continue
                done.add((x, y))
                level = round(4 * fade * (1.0 - k / SHOOT_TAIL)) / 4  # wenige Stufen
                if level > 0:
                    frame[y][x] = mix(base[y][x], STAR, level)
        # Gluehwuermchen: kreisen langsam, leuchten auf und verloeschen
        for fl in flies:
            a = 2 * math.pi * (f / FRAMES + fl["phase"])
            x = round(fl["x"] + fl["rx"] * math.sin(fl["cx"] * a))
            y = round(fl["y"] + fl["ry"] * math.sin(fl["cy"] * a + 1.3))
            g = 0.5 + 0.5 * math.sin(fl["glow"] * a * 2)
            if g < 0.3 or not (0 <= x < N and 0 <= y < N):
                continue
            frame[y][x] = FIREFLY if g > 0.7 else FIREFLY_DIM
        frames.append(frame)
    return frames, len(stars), len(bright)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    ap.add_argument("--stars", type=int, default=26)
    ap.add_argument("--meadow-from", type=int, default=50)
    add_look_args(ap)
    args = ap.parse_args()
    comment, look = look_from_args(args)

    img = read_bg(args.image)
    frames, found, total = animate(img, args.stars, args.meadow_from)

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
    print(f"{args.name}: {found} Sterne im Bild, {total} insgesamt, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS / 100:.1f} s Schleife), {size // 1024} KB")


if __name__ == "__main__":
    main()
