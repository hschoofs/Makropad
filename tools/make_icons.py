"""Wandelt die Pixel-Art-Symbole (assets/icons/*.png, 20x20, mit Transparenz) in LVGL-Bilder um.

Aufruf:  python tools/make_icons.py
Ausgabe: include/icons.h, src/icons.cpp

Format: LV_IMG_CF_TRUE_COLOR_ALPHA (RGB565 mit vertauschten Bytes wie LV_COLOR_16_SWAP, dazu 8 Bit Deckkraft).
Die Firmware vergroessert die Symbole bei Bedarf kantenscharf (2-fach im Menue-Ring).
Halbtransparente Randpixel werden auf voll deckend oder unsichtbar gerundet, damit die Pixel-Art scharf bleibt.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_finn_sprites  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ICON_DIR = os.path.join(ROOT, "assets", "icons")
SIZE = 20


def read_icon(path):
    make_finn_sprites.SIZE = SIZE  # read_png prueft die Groesse
    try:
        return make_finn_sprites.read_png(path)
    finally:
        make_finn_sprites.SIZE = 64


def encode(rows):
    out = []
    for row in rows:
        for r, g, b, a in row:
            if a < 128:
                out += [0, 0, 0]
                continue
            c = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
            out += [c >> 8, c & 0xFF, 255]  # LV_COLOR_16_SWAP: hoeherwertiges Byte zuerst
    return out


def main():
    names = sorted(f[:-4] for f in os.listdir(ICON_DIR) if f.endswith(".png"))
    h = [
        "#pragma once",
        "",
        "// Erzeugt von tools/make_icons.py aus assets/icons/*.png - nicht von Hand aendern.",
        "#include <lvgl.h>",
        "",
        "namespace icons {",
        "",
        f"constexpr int SIZE = {SIZE};",
        f"constexpr int COUNT = {len(names)};",
        "",
        "// Symbol nach Name (Dateiname ohne .png), nullptr wenn unbekannt",
        "const lv_img_dsc_t *find(const char *name);",
        "// Name des i-ten Symbols (alphabetisch)",
        "const char *name(int index);",
        "",
        "}  // namespace icons",
        "",
    ]
    c = [
        "// Erzeugt von tools/make_icons.py aus assets/icons/*.png - nicht von Hand aendern.",
        '#include "icons.h"',
        "",
        "#include <string.h>",
        "",
        "namespace {",
        "",
    ]
    for n in names:
        data = encode(read_icon(os.path.join(ICON_DIR, n + ".png")))
        c.append(f"const uint8_t DATA_{n.upper()}[] = {{")
        for i in range(0, len(data), 24):
            c.append("    " + ", ".join(f"0x{v:02X}" for v in data[i:i + 24]) + ",")
        c.append("};")
    c += ["", "struct Entry {", "  const char *name;", "  lv_img_dsc_t dsc;", "};", "",
          "#define ICON(n, data) {n, {{LV_IMG_CF_TRUE_COLOR_ALPHA, 0, 0, icons::SIZE, icons::SIZE}, sizeof(data), data}}",
          "const Entry ENTRIES[] = {"]
    for n in names:
        c.append(f'    ICON("{n}", DATA_{n.upper()}),')
    c += ["};", "#undef ICON", "", "}  // namespace", "", "namespace icons {", "",
          "const lv_img_dsc_t *find(const char *name) {",
          "  if (!name) return nullptr;",
          "  for (const Entry &e : ENTRIES) {",
          "    if (strcmp(e.name, name) == 0) return &e.dsc;",
          "  }",
          "  return nullptr;",
          "}",
          "",
          "const char *name(int index) {",
          "  return index >= 0 && index < COUNT ? ENTRIES[index].name : \"\";",
          "}",
          "",
          "}  // namespace icons",
          ""]
    with open(os.path.join(ROOT, "include", "icons.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(h))
    with open(os.path.join(ROOT, "src", "icons.cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(c))
    print(f"{len(names)} Symbole -> include/icons.h, src/icons.cpp ({len(names) * SIZE * SIZE * 3 // 1024} KB)")


if __name__ == "__main__":
    main()
