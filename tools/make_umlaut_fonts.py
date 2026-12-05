"""Erzeugt LVGL-Schriften mit deutschen Umlauten (ÄÖÜäöüß) aus Montserrat-Medium.

Die eingebauten LVGL-Montserrat-Schriften enthalten nur ASCII und Symbole. Dieses Skript
rendert nur die fehlenden Zeichen und haengt die eingebaute Schrift als Fallback an:
font_de_N = Umlaute + (Fallback) lv_font_montserrat_N.

Ohne Zusatzbibliotheken (eigener TrueType-Parser und Rasterizer).
Aufruf (aus dem Projektordner):
    python tools/make_umlaut_fonts.py          -> src/font_de.c
    python tools/make_umlaut_fonts.py --check  -> vergleicht a/A/o mit den eingebauten Glyphen
                                                  und schreibt eine Vorschau nach font_preview.bmp
"""

import math
import os
import re
import struct
import sys

LVGL = os.path.join(".pio", "libdeps", "crowpanel", "lvgl")
TTF_PATH = os.path.join(LVGL, "scripts", "built_in_font", "Montserrat-Medium.ttf")
BUILTIN_PATH = os.path.join(LVGL, "src", "font", "lv_font_montserrat_{}.c")
OUT_PATH = os.path.join("src", "font_de.c")

CHARS = "ÄÖÜßäöü"  # nach Unicode sortiert
SIZES = [14, 20, 28]
SUBSAMPLES = 16  # Teil-Zeilen pro Pixel fuer die Kantenglaettung
CURVE_STEPS = 12


# ---------------------------------------------------------------- TrueType
class Font:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        num_tables = struct.unpack(">H", self.data[4:6])[0]
        self.tables = {}
        for i in range(num_tables):
            tag, _, offset, length = struct.unpack(">4sIII", self.data[12 + 16 * i:28 + 16 * i])
            self.tables[tag.decode("latin-1")] = (offset, length)
        head = self.tables["head"][0]
        self.units_per_em = self.u16(head + 18)
        self.loca_long = self.i16(head + 50) == 1
        self.num_glyphs = self.u16(self.tables["maxp"][0] + 4)
        self.num_hmetrics = self.u16(self.tables["hhea"][0] + 34)
        self.cmap = self.parse_cmap()

    def u16(self, o): return struct.unpack(">H", self.data[o:o + 2])[0]
    def i16(self, o): return struct.unpack(">h", self.data[o:o + 2])[0]
    def u32(self, o): return struct.unpack(">I", self.data[o:o + 4])[0]

    def parse_cmap(self):
        base = self.tables["cmap"][0]
        n = self.u16(base + 2)
        for i in range(n):
            platform, encoding, offset = struct.unpack(">HHI", self.data[base + 4 + 8 * i:base + 12 + 8 * i])
            sub = base + offset
            if platform == 3 and encoding in (1, 10) and self.u16(sub) == 4:
                return self.parse_cmap4(sub)
        raise RuntimeError("keine passende cmap (Format 4) gefunden")

    def parse_cmap4(self, sub):
        seg_x2 = self.u16(sub + 6)
        ends = sub + 14
        starts = ends + seg_x2 + 2
        deltas = starts + seg_x2
        range_offsets = deltas + seg_x2
        mapping = {}
        for s in range(seg_x2 // 2):
            end = self.u16(ends + 2 * s)
            start = self.u16(starts + 2 * s)
            delta = self.i16(deltas + 2 * s)
            ro_pos = range_offsets + 2 * s
            ro = self.u16(ro_pos)
            for c in range(start, end + 1):
                if c == 0xFFFF:
                    continue
                if ro == 0:
                    g = (c + delta) & 0xFFFF
                else:
                    g = self.u16(ro_pos + ro + 2 * (c - start))
                    if g:
                        g = (g + delta) & 0xFFFF
                if g:
                    mapping[c] = g
        return mapping

    def advance(self, gid):
        hmtx = self.tables["hmtx"][0]
        return self.u16(hmtx + 4 * min(gid, self.num_hmetrics - 1))

    def glyph_offset(self, gid):
        loca = self.tables["loca"][0]
        if self.loca_long:
            return self.u32(loca + 4 * gid), self.u32(loca + 4 * gid + 4)
        return self.u16(loca + 2 * gid) * 2, self.u16(loca + 2 * gid + 2) * 2

    def contours(self, gid):
        """Liste von Konturen, jede eine Liste (x, y, on_curve) in Font-Einheiten."""
        start, end = self.glyph_offset(gid)
        if start == end:
            return []
        g = self.tables["glyf"][0] + start
        n_contours = self.i16(g)
        if n_contours >= 0:
            return self.simple_contours(g, n_contours)
        return self.composite_contours(g)

    def simple_contours(self, g, n):
        end_pts = [self.u16(g + 10 + 2 * i) for i in range(n)]
        n_points = end_pts[-1] + 1
        p = g + 10 + 2 * n
        p += 2 + self.u16(p)  # Hinting-Instruktionen ueberspringen
        flags = []
        while len(flags) < n_points:
            f = self.data[p]
            p += 1
            flags.append(f)
            if f & 8:
                repeat = self.data[p]
                p += 1
                flags.extend([f] * repeat)

        def coords(short_bit, same_bit):
            nonlocal p
            values, v = [], 0
            for f in flags:
                if f & short_bit:
                    d = self.data[p]
                    p += 1
                    v += d if f & same_bit else -d
                elif not f & same_bit:
                    v += self.i16(p)
                    p += 2
                values.append(v)
            return values

        xs = coords(2, 16)
        ys = coords(4, 32)
        result, first = [], 0
        for last in end_pts:
            result.append([(xs[i], ys[i], bool(flags[i] & 1)) for i in range(first, last + 1)])
            first = last + 1
        return result

    def composite_contours(self, g):
        result = []
        p = g + 10
        while True:
            flags = self.u16(p)
            gid = self.u16(p + 2)
            p += 4
            if flags & 1:  # ARG_1_AND_2_ARE_WORDS
                a, b = self.i16(p), self.i16(p + 2)
                p += 4
            else:
                a, b = struct.unpack(">bb", self.data[p:p + 2])
                p += 2
            if not flags & 2:
                raise RuntimeError("Komponenten ueber Punkt-Zuordnung werden nicht unterstuetzt")
            xx, xy, yx, yy = 1.0, 0.0, 0.0, 1.0
            if flags & 8:
                xx = yy = self.i16(p) / 16384
                p += 2
            elif flags & 0x40:
                xx, yy = self.i16(p) / 16384, self.i16(p + 2) / 16384
                p += 4
            elif flags & 0x80:
                xx, xy, yx, yy = (self.i16(p + 2 * k) / 16384 for k in range(4))
                p += 8
            for contour in self.contours(gid):
                result.append([(x * xx + y * yx + a, x * xy + y * yy + b, on) for x, y, on in contour])
            if not flags & 0x20:  # MORE_COMPONENTS
                break
        return result


# ---------------------------------------------------------------- Rasterizer
def flatten(contour):
    """Quadratische Konturen -> geschlossener Polygonzug."""
    pts = contour
    n = len(pts)
    # Startpunkt: ein Punkt auf der Kurve (oder Mitte zweier Kontrollpunkte)
    start = next((i for i in range(n) if pts[i][2]), None)
    if start is None:
        x0 = (pts[0][0] + pts[1][0]) / 2
        y0 = (pts[0][1] + pts[1][1]) / 2
        pts = [(x0, y0, True)] + pts[1:] + pts[:1]
        start = 0
    pts = pts[start:] + pts[:start]
    out = [(pts[0][0], pts[0][1])]
    cur = (pts[0][0], pts[0][1])
    i = 1
    pts = pts + [pts[0]]
    while i < len(pts):
        x, y, on = pts[i]
        if on:
            out.append((x, y))
            cur = (x, y)
            i += 1
            continue
        nx, ny, non = pts[i + 1]
        end = (nx, ny) if non else ((x + nx) / 2, (y + ny) / 2)
        for s in range(1, CURVE_STEPS + 1):
            t = s / CURVE_STEPS
            mt = 1 - t
            out.append((mt * mt * cur[0] + 2 * mt * t * x + t * t * end[0],
                        mt * mt * cur[1] + 2 * mt * t * y + t * t * end[1]))
        cur = end
        i += 2 if non else 1
    return out


def rasterize(polys, scale):
    """Gibt (Abdeckung[zeilen][spalten] 0..1 von oben nach unten, x0, y0) zurueck; y0 = unterste Zeile."""
    edges = []
    for poly in polys:
        for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
            if y1 != y2:
                edges.append((x1 * scale, y1 * scale, x2 * scale, y2 * scale))
    if not edges:
        return [], 0, 0
    xmin = math.floor(min(min(e[0], e[2]) for e in edges)) - 1
    xmax = math.ceil(max(max(e[0], e[2]) for e in edges)) + 1
    ymin = math.floor(min(min(e[1], e[3]) for e in edges)) - 1
    ymax = math.ceil(max(max(e[1], e[3]) for e in edges)) + 1
    w, h = xmax - xmin, ymax - ymin
    cov = [[0.0] * w for _ in range(h)]
    for row in range(h):
        y_top = ymax - row
        for k in range(SUBSAMPLES):
            y = y_top - (k + 0.5) / SUBSAMPLES
            hits = []
            for x1, y1, x2, y2 in edges:
                if (y1 <= y < y2) or (y2 <= y < y1):
                    x = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
                    hits.append((x, 1 if y2 > y1 else -1))
            hits.sort()
            winding = 0
            for j in range(len(hits) - 1):
                winding += hits[j][1]
                if winding != 0:
                    add_span(cov[row], hits[j][0] - xmin, hits[j + 1][0] - xmin, 1 / SUBSAMPLES)
    return cov, xmin, ymin


def add_span(line, a, b, weight):
    if b <= a:
        return
    ia, ib = int(math.floor(a)), int(math.floor(b))
    if ia == ib:
        line[ia] += (b - a) * weight
        return
    line[ia] += (ia + 1 - a) * weight
    for i in range(ia + 1, ib):
        line[i] += weight
    if ib < len(line):
        line[ib] += (b - ib) * weight


def render_glyph(font, char, size):
    gid = font.cmap[ord(char)]
    scale = size / font.units_per_em
    polys = [flatten(c) for c in font.contours(gid)]
    cov, x0, y0 = rasterize(polys, scale)
    adv_w = round(font.advance(gid) * scale * 16)
    levels = [[min(15, int(round(min(v, 1.0) * 15))) for v in r] for r in cov]
    # Auf die tatsaechlich gefuellten Pixel zuschneiden (wie lv_font_conv)
    rows = [i for i, r in enumerate(levels) if any(r)]
    cols = [j for j in range(len(levels[0]) if levels else 0) if any(r[j] for r in levels)]
    if not rows:
        return {"adv_w": adv_w, "box_w": 0, "box_h": 0, "ofs_x": 0, "ofs_y": 0, "pixels": []}
    top, bottom, left, right = rows[0], rows[-1], cols[0], cols[-1]
    pixels = [r[left:right + 1] for r in levels[top:bottom + 1]]
    height = len(levels)
    return {
        "adv_w": adv_w,
        "box_w": right - left + 1,
        "box_h": bottom - top + 1,
        "ofs_x": x0 + left,
        "ofs_y": y0 + (height - 1 - bottom),
        "pixels": pixels,
    }


# ---------------------------------------------------------------- Ausgabe
def builtin_metrics(size):
    src = open(BUILTIN_PATH.format(size), encoding="utf-8").read()
    line_height = int(re.search(r"\.line_height = (\d+)", src).group(1))
    base_line = int(re.search(r"\.base_line = (\d+)", src).group(1))
    dsc = re.findall(r"\{\.bitmap_index = \d+, \.adv_w = (\d+), \.box_w = (\d+), \.box_h = (\d+), "
                     r"\.ofs_x = (-?\d+), \.ofs_y = (-?\d+)\}", src)
    return line_height, base_line, dsc


def pack_4bpp(pixels):
    flat = [v for r in pixels for v in r]
    if len(flat) % 2:
        flat.append(0)
    return bytes((flat[i] << 4) | flat[i + 1] for i in range(0, len(flat), 2))


def write_c(font):
    out = ['/* Automatisch erzeugt von tools/make_umlaut_fonts.py - nicht von Hand bearbeiten.',
           ' * Umlaute (' + CHARS + ') aus Montserrat-Medium, 4 bpp; alle anderen Zeichen',
           ' * kommen ueber den Fallback aus lv_font_montserrat_N.',
           ' * Montserrat: Copyright The Montserrat Project Authors, SIL Open Font License 1.1',
           ' * (siehe app/src/lib/fonts/OFL.txt). */',
           '#include "lvgl.h"', '']
    codes = [ord(c) for c in CHARS]
    for size in SIZES:
        line_height, base_line, _ = builtin_metrics(size)
        glyphs = [render_glyph(font, c, size) for c in CHARS]
        # Zeilenhoehe so erweitern, dass Umlaut-Punkte nicht abgeschnitten werden
        top = max(g["ofs_y"] + g["box_h"] for g in glyphs)
        line_height = max(line_height, top + base_line)
        bitmap, dscs, index = bytearray(), [], 0
        for g in glyphs:
            data = pack_4bpp(g["pixels"])
            dscs.append((index, g))
            bitmap += data
            index += len(data)
        p = f"de{size}_"
        out.append(f"/* ---------- {size} px ---------- */")
        out.append(f"static const uint8_t {p}bitmap[] = {{")
        for i in range(0, len(bitmap), 16):
            out.append("    " + ", ".join(f"0x{b:02x}" for b in bitmap[i:i + 16]) + ",")
        out.append("};")
        out.append(f"static const lv_font_fmt_txt_glyph_dsc_t {p}glyph_dsc[] = {{")
        out.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
        for (idx, g), ch in zip(dscs, CHARS):
            out.append(f"    {{.bitmap_index = {idx}, .adv_w = {g['adv_w']}, .box_w = {g['box_w']}, "
                       f".box_h = {g['box_h']}, .ofs_x = {g['ofs_x']}, .ofs_y = {g['ofs_y']}}}, /* U+{ord(ch):04X} */")
        out.append("};")
        out.append(f"static const uint16_t {p}unicode_list[] = {{"
                   + ", ".join(f"0x{c - codes[0]:x}" for c in codes) + "};")
        out.append(f"static const lv_font_fmt_txt_cmap_t {p}cmaps[] = {{")
        out.append(f"    {{.range_start = 0x{codes[0]:X}, .range_length = {codes[-1] - codes[0] + 1}, "
                   f".glyph_id_start = 1, .unicode_list = {p}unicode_list, .glyph_id_ofs_list = NULL, "
                   f".list_length = {len(codes)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}}")
        out.append("};")
        out.append(f"static lv_font_fmt_txt_glyph_cache_t {p}cache;")
        out.append(f"static const lv_font_fmt_txt_dsc_t {p}dsc = {{")
        out.append(f"    .glyph_bitmap = {p}bitmap, .glyph_dsc = {p}glyph_dsc, .cmaps = {p}cmaps,")
        out.append("    .kern_dsc = NULL, .kern_scale = 0, .cmap_num = 1, .bpp = 4, .kern_classes = 0,")
        out.append(f"    .bitmap_format = 0, .cache = &{p}cache")
        out.append("};")
        out.append(f"const lv_font_t font_de_{size} = {{")
        out.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
        out.append("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
        out.append(f"    .line_height = {line_height}, .base_line = {base_line},")
        out.append("    .subpx = LV_FONT_SUBPX_NONE, .underline_position = -1, .underline_thickness = 1,")
        out.append(f"    .dsc = &{p}dsc, .fallback = &lv_font_montserrat_{size}")
        out.append("};")
        out.append("")
    with open(OUT_PATH, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(out))
    print(f"{OUT_PATH} geschrieben ({', '.join(str(s) for s in SIZES)} px)")


def check(font):
    """Vergleicht selbst gerenderte Glyphen mit den eingebauten LVGL-Glyphen."""
    ok = True
    for size in SIZES:
        _, _, dsc = builtin_metrics(size)
        for ch in "aAo":
            mine = render_glyph(font, ch, size)
            ref = [int(v) for v in dsc[ord(ch) - 32 + 1]]  # Glyph-ID = Code - 32 + 1
            got = [mine["adv_w"], mine["box_w"], mine["box_h"], mine["ofs_x"], mine["ofs_y"]]
            diff = max(abs(a - b) for a, b in zip(got[1:], ref[1:]))
            status = "OK" if diff <= 1 and abs(got[0] - ref[0]) <= 2 else "ABWEICHUNG"
            ok &= status == "OK"
            print(f"{size:2d}px '{ch}': eigen {got}  LVGL {ref}  {status}")
    write_preview(font)
    return ok


def write_preview(font, path="font_preview.bmp"):
    """Schreibt alle Umlaute + Vergleichszeichen in allen Groessen als Graustufen-BMP."""
    text = "aoAO" + CHARS
    lines = []
    for size in SIZES:
        glyphs = [render_glyph(font, c, size) for c in text]
        lines.append((size, glyphs))
    width = 8 + sum(max(1, g["adv_w"] // 16) + 4 for g in lines[-1][1])
    height = sum(s * 2 for s in SIZES) + 8
    img = [[0] * width for _ in range(height)]
    y_base = 0
    for size, glyphs in lines:
        y_base += size * 2 - size // 3
        x = 4
        for g in glyphs:
            for r, row in enumerate(g["pixels"]):
                y = y_base - (g["ofs_y"] + g["box_h"] - 1 - r)
                for c, v in enumerate(row):
                    xx = x + g["ofs_x"] + c
                    if 0 <= y < height and 0 <= xx < width:
                        img[y][xx] = v * 17
            x += g["adv_w"] // 16 + 4
        y_base += size // 3
    row_bytes = (width + 3) & ~3
    pixel_data = b"".join(bytes(img[y]) + b"\0" * (row_bytes - width) for y in reversed(range(height)))
    palette = b"".join(bytes((i, i, i, 0)) for i in range(256))
    header_size = 14 + 40 + len(palette)
    bmp = b"BM" + struct.pack("<IHHI", header_size + len(pixel_data), 0, 0, header_size)
    bmp += struct.pack("<IiiHHIIiiII", 40, width, height, 1, 8, 0, len(pixel_data), 2835, 2835, 256, 0)
    open(path, "wb").write(bmp + palette + pixel_data)
    print(f"Vorschau: {path}")


if __name__ == "__main__":
    f = Font(TTF_PATH)
    if "--check" in sys.argv:
        sys.exit(0 if check(f) else 1)
    write_c(f)
