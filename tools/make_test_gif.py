"""Erzeugt ein Test-GIF fuer den Bildschirmschoner: rotierendes Farbrad, 240x240.

Ohne Zusatzbibliotheken (eigener GIF/LZW-Encoder).
Aufruf:  python tools/make_test_gif.py [ausgabe.gif]
Standard-Ausgabe: data/gifs/test_farbrad.gif
"""

import colorsys
import math
import os
import struct
import sys

SIZE = 240
FRAMES = 36          # 36 Bilder x 10 Grad = eine volle Umdrehung
DELAY_CS = 5         # Anzeigedauer pro Bild in 1/100 s
INNER_RADIUS = 45    # schwarzer Kreis in der Mitte
OUTER_RADIUS = 120


def palette():
    """Index 0 = schwarz, 1..255 = Farbkreis."""
    colors = [(0, 0, 0)]
    for i in range(255):
        r, g, b = colorsys.hsv_to_rgb(i / 255, 1.0, 1.0)
        colors.append((int(r * 255), int(g * 255), int(b * 255)))
    return colors


def frame_pixels(frame):
    offset = frame * 255 / FRAMES
    c = (SIZE - 1) / 2
    pixels = bytearray(SIZE * SIZE)
    for y in range(SIZE):
        dy = y - c
        for x in range(SIZE):
            dx = x - c
            r = math.hypot(dx, dy)
            if r < INNER_RADIUS or r > OUTER_RADIUS:
                continue  # bleibt 0 = schwarz
            angle = (math.atan2(dy, dx) / (2 * math.pi)) % 1.0
            pixels[y * SIZE + x] = 1 + int(angle * 255 + offset) % 255
    return pixels


def lzw_encode(data, min_code_size):
    clear = 1 << min_code_size
    eoi = clear + 1
    out = bytearray()
    bit_buf = 0
    bit_count = 0

    def emit(code, size):
        nonlocal bit_buf, bit_count
        bit_buf |= code << bit_count
        bit_count += size
        while bit_count >= 8:
            out.append(bit_buf & 0xFF)
            bit_buf >>= 8
            bit_count -= 8

    def reset():
        return {bytes([i]): i for i in range(clear)}, eoi + 1, min_code_size + 1

    table, next_code, code_size = reset()
    emit(clear, code_size)
    w = b""
    for b in data:
        wc = w + bytes([b])
        if wc in table:
            w = wc
            continue
        emit(table[w], code_size)
        if next_code < 4096:
            table[wc] = next_code
            next_code += 1
            if next_code > (1 << code_size) and code_size < 12:
                code_size += 1
        else:
            emit(clear, code_size)
            table, next_code, code_size = reset()
        w = bytes([b])
    if w:
        emit(table[w], code_size)
    emit(eoi, code_size)
    if bit_count:
        out.append(bit_buf & 0xFF)
    return bytes(out)


def sub_blocks(data):
    out = bytearray()
    for i in range(0, len(data), 255):
        chunk = data[i:i + 255]
        out.append(len(chunk))
        out += chunk
    out.append(0)
    return bytes(out)


def write_gif(path):
    gif = bytearray(b"GIF89a")
    gif += struct.pack("<HHBBB", SIZE, SIZE, 0xF7, 0, 0)  # globale Palette, 256 Farben
    for r, g, b in palette():
        gif += bytes((r, g, b))
    # Endlosschleife (NETSCAPE2.0)
    gif += b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00"
    for f in range(FRAMES):
        gif += b"\x21\xF9\x04" + struct.pack("<BHBB", 0x04, DELAY_CS, 0, 0)
        gif += b"\x2C" + struct.pack("<HHHHB", 0, 0, SIZE, SIZE, 0)
        gif += b"\x08" + sub_blocks(lzw_encode(frame_pixels(f), 8))
        print(f"\rBild {f + 1}/{FRAMES}", end="", flush=True)
    gif += b"\x3B"
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "wb") as fh:
        fh.write(gif)
    print(f"\n{path}: {len(gif) // 1024} KB")


if __name__ == "__main__":
    write_gif(sys.argv[1] if len(sys.argv) > 1 else os.path.join("data", "gifs", "test_farbrad.gif"))
