#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Add Hebrew glyphs to a copy of a 2.0.5 QEMU disk image."""

import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont


FONTS = ("Helvetica.ttf", "HelveticaBold.ttf", "CJK11.ttf", "CJK16.ttf")
FONTS_DIR = "::/Resources/Fonts/"


def resources_offset(image):
    with image.open("rb") as disk:
        mbr = disk.read(512)
        if len(mbr) != 512 or mbr[-2:] != b"\x55\xaa":
            raise ValueError("Missing QEMU disk partition table")
        if mbr[0x1C2] not in (0x00, 0x3F):
            raise ValueError("The first partition must contain iPod firmware")
        start, blocks = struct.unpack_from("<II", mbr, 0x1C6)
        offset = start * 4096 + 0x7E00
        disk.seek(offset)
        boot = disk.read(512)
    if not start or boot[0x36:0x3E] != b"FAT16   " or boot[-2:] != b"\x55\xaa":
        raise ValueError("Missing the 2.0.5 FAT16 resource volume")
    sector_size = struct.unpack_from("<H", boot, 0x0B)[0]
    sectors = struct.unpack_from("<H", boot, 0x13)[0] or struct.unpack_from("<I", boot, 0x20)[0]
    if not sectors or sector_size != 512 or 0x7E00 + sectors * sector_size > blocks * 4096:
        raise ValueError("The resource volume extends beyond its firmware partition")
    if (start + blocks) * 4096 > image.stat().st_size:
        raise ValueError("The firmware partition extends beyond the image")
    return offset


def graft(original, donor, output):
    weight = 700 if original.stem.endswith("Bold") else 400
    source_glyphs = donor[weight].getGlyphSet()
    source_cmap = donor[weight].getBestCmap()
    with TTFont(original, recalcTimestamp=False) as font:
        target_cmap = font.getBestCmap()
        scale = font["head"].unitsPerEm / donor[weight]["head"].unitsPerEm
        order = list(font.getGlyphOrder())
        added = {}
        for point, name in sorted(source_cmap.items()):
            if point in target_cmap or not (0x0590 <= point <= 0x05FF):
                continue
            path = DecomposingRecordingPen(source_glyphs)
            source_glyphs[name].draw(path)
            pen = TTGlyphPen(None)
            path.replay(TransformPen(pen, (scale, 0, 0, scale, 0, 0)))
            handle = f"ipodHebrew{point:04X}"
            font["glyf"][handle] = pen.glyph()
            font["hmtx"][handle] = tuple(round(value * scale) for value in donor[weight]["hmtx"][name])
            order.append(handle)
            added[point] = handle
        if any(point not in target_cmap and point not in added for point in range(0x05D0, 0x05EB)):
            raise ValueError("The donor is missing Hebrew letters")
        font.setGlyphOrder(order)
        for table in font["cmap"].tables:
            if table.isUnicode() and table.format in (4, 12):
                table.cmap.update(added)
        if "OS/2" in font:
            font["OS/2"].setUnicodeRanges(font["OS/2"].getUnicodeRanges() | {11})
        font.save(output)


def copy_fonts(image, donor_path, destination):
    if not image.is_file():
        raise ValueError("The input must be a regular QEMU disk image")
    if destination.exists():
        raise FileExistsError(destination)
    offset = resources_offset(image)
    with TTFont(donor_path) as donor:
        faces = {
            weight: instantiateVariableFont(donor, {"wdth": 100, "wght": weight})
            for weight in (400, 700)
        }
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix=".qemu-hebrew-") as scratch:
        stage = Path(scratch)
        prepared = stage / "disk.img"
        shutil.copyfile(image, prepared)
        extracted = stage / "original"
        extracted.mkdir()
        volume = f"{prepared}@@{offset}"
        for name in FONTS:
            original = extracted / name
            output = stage / name
            subprocess.run(["mcopy", "-i", volume, FONTS_DIR + name, original], check=True)
            graft(original, faces, output)
            subprocess.run(["mcopy", "-o", "-i", volume, output, FONTS_DIR + name], check=True)
        os.link(prepared, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("donor", type=Path, help="NotoSansHebrew variable TrueType font")
    parser.add_argument("output", type=Path, help="new disk image")
    args = parser.parse_args()
    try:
        copy_fonts(args.image, args.donor, args.output)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
