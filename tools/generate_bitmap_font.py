#!/usr/bin/env python3
"""Generate a tiny kernel bitmap font from a TrueType font.

The generated font covers printable ASCII (0x20..0x7e). It stores one 16-bit
row mask per glyph row; bit 15 is the leftmost pixel.
"""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


FIRST = 0x20
LAST = 0x7E


def render_glyph(font: ImageFont.FreeTypeFont, ch: str, width: int, height: int) -> list[int]:
    image = Image.new("L", (width, height), 0)
    draw = ImageDraw.Draw(image)
    bbox = draw.textbbox((0, 0), ch, font=font)
    x = max(0, (width - (bbox[2] - bbox[0])) // 2 - bbox[0])
    y = max(0, (height - (bbox[3] - bbox[1])) // 2 - bbox[1])
    draw.text((x, y), ch, font=font, fill=255)

    rows: list[int] = []
    for y in range(height):
        mask = 0
        for x in range(width):
            if image.getpixel((x, y)) >= 96:
                mask |= 1 << (15 - x)
        rows.append(mask)
    return rows


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--font", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--size", type=int, default=16)
    parser.add_argument("--width", type=int, default=8)
    parser.add_argument("--height", type=int, default=18)
    args = parser.parse_args()

    font_path = Path(args.font)
    out_path = Path(args.out)
    font = ImageFont.truetype(str(font_path), args.size)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="ascii") as f:
        f.write("/* Generated from assets/fonts/D2Coding.ttf. Do not edit by hand. */\n")
        f.write('#include "smos/drivers/framebuffer_font.h"\n\n')
        f.write(f"#define GLYPH_WIDTH {args.width}U\n")
        f.write(f"#define GLYPH_HEIGHT {args.height}U\n")
        f.write(f"#define GLYPH_FIRST {FIRST}U\n")
        f.write(f"#define GLYPH_COUNT {LAST - FIRST + 1}U\n\n")
        f.write("static const uint16_t d2coding_rows[GLYPH_COUNT][GLYPH_HEIGHT] = {\n")
        for code in range(FIRST, LAST + 1):
            rows = render_glyph(font, chr(code), args.width, args.height)
            printable = chr(code) if chr(code) not in "\\'\\" else " "
            f.write(f"    /* 0x{code:02x} '{printable}' */ {{")
            f.write(", ".join(f"0x{row:04x}" for row in rows))
            f.write("},\n")
        f.write("};\n\n")
        f.write("const BitmapFont d2coding_font = {\n")
        f.write("    .width = GLYPH_WIDTH,\n")
        f.write("    .height = GLYPH_HEIGHT,\n")
        f.write("    .first = GLYPH_FIRST,\n")
        f.write("    .count = GLYPH_COUNT,\n")
        f.write("    .rows = &d2coding_rows[0][0],\n")
        f.write("};\n")


if __name__ == "__main__":
    main()
