"""Erzeugt app/src/lib/symbols.ts: die LVGL-Symbole (wie auf dem Display) als PNG-Daten-URLs.

Quelle ist die eingebaute LVGL-Schrift lv_font_montserrat_48.c (4 bpp). Die PNGs sind weiss mit
Transparenz, die App faerbt sie per CSS-Maske ein. Ohne Zusatzbibliotheken.
Aufruf (aus dem Projektordner):  python tools/make_app_symbols.py
"""

import base64
import os
import re
import struct
import zlib

LVGL_FONT = os.path.join(".pio", "libdeps", "crowpanel", "lvgl", "src", "font")
FONT_FILE = os.path.join(LVGL_FONT, "lv_font_montserrat_48.c")
SYMBOL_DEF = os.path.join(LVGL_FONT, "lv_symbol_def.h")
OUT = os.path.join("app", "src", "lib", "symbols.ts")


def png(width, height, alpha_rows):
    """Weisses RGBA-PNG mit gegebener Deckkraft pro Pixel."""
    raw = bytearray()
    for row in alpha_rows:
        raw.append(0)  # Filter: keiner
        for a in row:
            raw += bytes((255, 255, 255, a))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + chunk(b"IEND", b""))


def main():
    src = open(FONT_FILE, encoding="utf-8").read()

    # Bitmaps: pro Glyph ein Kommentar "/* U+XXXX ... */" gefolgt von den Bytes
    bitmap_part = src[src.index("glyph_bitmap[] = {"):src.index("};", src.index("glyph_bitmap[] = {"))]
    # Nicht-gierig bis "*/": der Kommentar zum Zeichen "*" enthaelt selbst einen Stern
    pieces = re.split(r"/\* U\+([0-9A-F]+) .*?\*/", bitmap_part)
    codes, bitmaps = [], []
    for i in range(1, len(pieces), 2):
        codes.append(int(pieces[i], 16))
        # Bytes stehen teils einstellig da ("0x0", "0xf")
        bitmaps.append(bytes(int(h, 16) for h in re.findall(r"0x([0-9a-fA-F]{1,2})\b", pieces[i + 1])))

    dscs = re.findall(r"\{\.bitmap_index = \d+, \.adv_w = \d+, \.box_w = (\d+), \.box_h = (\d+)", src)
    dscs = [(int(w), int(h)) for w, h in dscs[1:]]  # Eintrag 0 ist reserviert
    assert len(dscs) == len(codes), (len(dscs), len(codes))
    glyphs = dict(zip(codes, zip(dscs, bitmaps)))

    names = re.findall(r'#define LV_SYMBOL_(\w+)\s+"[^"]*"\s*/\*\d+, 0x([0-9A-F]+)\*/', open(SYMBOL_DEF).read())
    lines = ["// Automatisch erzeugt von tools/make_app_symbols.py - nicht von Hand bearbeiten.",
             "// LVGL-Symbole wie auf dem Display (weiss, per CSS-Maske einfaerben).",
             "export interface SymbolImage {", "  src: string;", "  width: number;", "  height: number;", "}", "",
             "export const SYMBOLS: Record<string, SymbolImage> = {"]
    count = 0
    for name, code in names:
        code = int(code, 16)
        if code < 0xF000 or code not in glyphs:
            continue
        (w, h), data = glyphs[code]
        assert len(data) == (w * h * 4 + 7) // 8, f"{name}: {len(data)} Bytes, erwartet {(w * h * 4 + 7) // 8}"
        # 4 bpp, fortlaufend gepackt (ohne Auffuellen pro Zeile)
        values = [v for b in data for v in (b >> 4, b & 0x0F)][:w * h]
        rows = [[v * 17 for v in values[r * w:(r + 1) * w]] for r in range(h)]
        uri = "data:image/png;base64," + base64.b64encode(png(w, h, rows)).decode()
        lines.append(f'  {name.lower()}: {{ src: "{uri}", width: {w}, height: {h} }},')
        count += 1
    lines.append("};")
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{OUT}: {count} Symbole")


if __name__ == "__main__":
    main()
