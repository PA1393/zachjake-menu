#!/usr/bin/env python3
"""Turns a TrueType font into small anti-aliased bitmap fonts for the DS.

Each glyph is stored with 4 shades (2 bits per pixel), so text looks smooth
on the DSi screens. Run:  python3 tools/make_fonts.py
Output: source/font_data.h
"""
from PIL import Image, ImageDraw, ImageFont
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "source", "font_data.h")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

FONTS = [("small", 10, 13), ("big", 18, 22)]  # name, pixel size, line height


def build(name, size, height):
    font = ImageFont.truetype(FONT, size)
    ascent, _ = font.getmetrics()
    top_pad = max(0, (height - (ascent + 2)) // 2)
    widths, offsets, data = [], [], []
    for code in range(32, 127):
        ch = chr(code)
        adv = int(round(font.getlength(ch)))
        w = max(adv, 1)
        img = Image.new("L", (w + 2, height), 0)
        ImageDraw.Draw(img).text((0, top_pad), ch, font=font, fill=255)
        img = img.crop((0, 0, w, height))
        px = img.load()
        offsets.append(len(data))
        widths.append(w)
        # pack 4 pixels per byte, row by row
        for y in range(height):
            row = [min(3, (px[x, y] + 42) // 85) for x in range(w)]
            while len(row) % 4:
                row.append(0)
            for i in range(0, len(row), 4):
                data.append(row[i] | row[i + 1] << 2 | row[i + 2] << 4 | row[i + 3] << 6)
    lines = [f"// {name}: generated from DejaVu Sans Bold {size}px by tools/make_fonts.py"]
    lines.append(f"#define FONT_{name.upper()}_HEIGHT {height}")
    lines.append(f"static const unsigned char font_{name}_w[95] = {{{','.join(map(str, widths))}}};")
    lines.append(f"static const unsigned short font_{name}_off[95] = {{{','.join(map(str, offsets))}}};")
    body = ",".join(map(str, data))
    lines.append(f"static const unsigned char font_{name}_px[{len(data)}] = {{{body}}};")
    return "\n".join(lines)


with open(OUT, "w") as f:
    f.write("// DejaVu fonts: Bitstream Vera license (free to use and embed).\n#pragma once\n")
    for spec in FONTS:
        f.write(build(*spec) + "\n")
print("wrote", OUT)
