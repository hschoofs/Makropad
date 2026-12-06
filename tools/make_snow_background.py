"""Laesst auf einem fertigen Hintergrund (80x80 PNG, z. B. von PixelLab) Schnee fallen.

Aufruf:
  python tools/make_snow_background.py BILD NAME [--finn-x N] [--finn-y N]

  BILD     80x80 PNG (Standbild ohne Schnee in der Luft)
  NAME     Name des Hintergrunds, z. B. winter
  --finn-x, --finn-y  Finns linke obere Ecke (logische Pixel 0..16, Standard 8 = Mitte); steht als Kommentar im GIF

Ausgabe in assets/backgrounds/ wie bei make_background.py:
  NAME_80.png, NAME/frame_NN.png, NAME.gif (Geraet, Ordner backgrounds/), NAME_preview.gif (mit Finn)

Schnee in zwei Ebenen: hinten kleine, blasse Flocken, langsam; vorne helle Flocken, doppelt so schnell. Jede Flocke
pendelt leicht seitlich. Geschwindigkeiten und Pendeln gehen in der Schleife genau auf, darum gibt es keinen Sprung.
"""

import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_finn_sprites  # noqa: E402
from make_background import N, OUT_DIR, preview, write_gif, write_png  # noqa: E402

FRAMES = 80     # Bilder pro Schleife
FRAME_CS = 10   # 100 ms pro Bild -> 8 s Schleife
# Ebenen: Anzahl, Pixel pro Bild nach unten, Farbe, Deckkraft, Pendel-Weite, Groesse (Pixel)
LAYERS = [
    (60, 1, (206, 220, 248), 0.75, 1.0, 1),  # hinten: klein, blass, langsam
    (30, 2, (255, 255, 255), 1.00, 1.5, 1),  # Mitte
    (9, 2, (255, 255, 255), 1.00, 2.0, 2),   # vorne: grosse Flocken
]


def read_bg(path):
    make_finn_sprites.SIZE = N  # read_png prueft die Groesse
    try:
        rows = make_finn_sprites.read_png(path)
    finally:
        make_finn_sprites.SIZE = 64
    return [[p[:3] for p in row] for row in rows]


def mix(a, b, t):
    return tuple(round(p + (q - p) * t) for p, q in zip(a, b))


def animate(img):
    random.seed(11)
    flakes = []
    for count, speed, color, alpha, sway, size in LAYERS:
        for _ in range(count):
            flakes.append({
                "x": random.uniform(0, N), "y": random.uniform(0, N),
                "speed": speed, "color": color, "alpha": alpha,
                "sway": sway * random.uniform(0.6, 1.0), "size": size,
                "cycles": random.choice((1, 2)),  # Pendelschwuenge pro Schleife
                "phase": random.random(),
            })
    frames = []
    for f in range(FRAMES):
        frame = [row[:] for row in img]
        for fl in flakes:
            y = int(fl["y"] + fl["speed"] * f) % N
            x = int(round(fl["x"] + fl["sway"] * math.sin(2 * math.pi * (f / FRAMES * fl["cycles"] + fl["phase"])))) % N
            for dy in range(fl["size"]):
                for dx in range(fl["size"]):
                    py, px = (y + dy) % N, (x + dx) % N
                    # grosse Flocken mit weicher Ecke unten rechts
                    a = fl["alpha"] * (0.6 if fl["size"] > 1 and dx and dy else 1.0)
                    frame[py][px] = mix(img[py][px], fl["color"], a)
        frames.append(frame)
    return frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("name")
    ap.add_argument("--finn-x", type=int, default=8)
    ap.add_argument("--finn-y", type=int, default=8)
    args = ap.parse_args()
    assert 0 <= args.finn_x <= 16 and 0 <= args.finn_y <= 16, "Finn muss ganz im Bild liegen (0..16)"

    img = read_bg(args.image)
    frames = animate(img)

    folder = os.path.join(OUT_DIR, args.name)
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old.startswith("frame_"):
            os.remove(os.path.join(folder, old))
    for i, f in enumerate(frames):
        write_png(os.path.join(folder, f"frame_{i:02d}.png"), f)
    write_png(os.path.join(OUT_DIR, f"{args.name}_80.png"), img)
    write_gif(os.path.join(OUT_DIR, f"{args.name}.gif"), frames, FRAME_CS,
              comment=f"makropad finn_x={args.finn_x} finn_y={args.finn_y}")
    write_gif(os.path.join(OUT_DIR, f"{args.name}_preview.gif"), preview(frames, args.finn_x, args.finn_y), FRAME_CS)
    colors = len({p for f in frames for row in f for p in row})
    print(f"{args.name}: {sum(l[0] for l in LAYERS)} Flocken, {colors} Farben, {len(frames)} Bilder "
          f"({FRAMES * FRAME_CS / 100:.1f} s Schleife)")


if __name__ == "__main__":
    main()
