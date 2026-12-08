#!/usr/bin/env python3
"""Generate the extension's Hebrew grayscale glyphs from an OFL TrueType font."""

import argparse
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import ImageFont


def make_glyphs(font_path):
    with TTFont(font_path) as font_info:
        available = set(font_info.getBestCmap())
    if not set(range(0x05D0, 0x05EB)) <= available:
        raise ValueError("The font must cover the Hebrew alphabet")
    font = ImageFont.truetype(
        font_path, 18, layout_engine=ImageFont.Layout.BASIC
    )
    glyphs, pixels = [], bytearray()
    for cp in sorted(available.intersection(range(0x0590, 0x0600))):
        char = chr(cp)
        mask, (left, top) = font.getmask2(char, "L", anchor="ls")
        width, height = mask.size
        glyphs.append((cp, left, top, width, height, round(font.getlength(char)), len(pixels)))
        pixels.extend((pixel + 8) // 17 for pixel in mask)

    yield "/* Generated Hebrew glyph coverage from Noto Sans Hebrew (OFL-1.1). */"
    yield "static const struct glyph glyphs[] = {"
    for cp, *metrics in glyphs:
        yield "    {" + f"0x{cp:04x}, " + ", ".join(map(str, metrics)) + "},"
    yield "};"
    yield ""
    yield "static const uint8_t glyph_pixels[] = {"
    for offset in range(0, len(pixels), 32):
        yield "    " + ", ".join(map(str, pixels[offset:offset + 32])) + ","
    yield "};"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text("\n".join(make_glyphs(args.font)) + "\n", encoding="ascii")
