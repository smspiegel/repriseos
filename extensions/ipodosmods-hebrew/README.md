# iPodOSMods Hebrew Metadata

This RVX extension targets RepriseOS v0.5.1, RVX API 2.4, and the Apple 2.0.5
runtime used by RepriseOS. A Classic can retain its original Apple 2.0.4 system.

Choose **Hebrew Metadata** in the song or Now Playing context menu. The extension
copies the title, artist and album into its own display and uses a bundled
Hebrew glyph atlas. The click wheel pans long values. English, Japanese, Latin
text in mixed titles, and punctuation use the stock glyph renderer inside the
extension's screen.

With Hebrew-capable firmware fonts, the extension also applies bidirectional
ordering to the stock Songs, Now Playing, and Cover Flow views. It formats
temporary display strings, including the copy used to lay out a marquee, and
adds the Hebrew alphabet to the music glyph preload. The media library and its
sort keys stay in logical order. Language filtering is outside this extension.

Each title, artist, and album field keeps its normal alignment when it fits.
For an overflowing line whose first strong character is right-to-left, the
visible text starts at the right edge and the ellipsis goes on the left.
Selected rows and active Now Playing and Cover Flow labels reveal more text to
the left, so the letters move right. The same reading order applies when the
wheel pans the metadata screen. Leading digits and punctuation do not decide
the direction.

## Install

The build produces `build/ipodosmods-hebrew.rvx`. Connect an iPod already
running RepriseOS v0.5.1. In the RepriseOS Installer, choose **Manage
extensions**, install the local RVX, and choose **Restart iPod**. For a manual
install, copy `ipodosmods-hebrew.rvx` to `/Reprise/Extensions/` on the iPod,
eject it, and restart into RepriseOS.

Look for **Hebrew Metadata** in the song or Now Playing context menu. If the
extension is disabled, enable it in **Settings → Extensions**. The metadata
screen works with the original Apple system fonts in the v0.5.1 QEMU test.
Hebrew lettering in native music views still needs Hebrew-capable system
fonts. The RVX carries the metadata screen's glyph atlas and leaves the system
fonts on disk untouched.

## Build

Use the [RepriseOS v0.5.1 SDK](https://github.com/RepriseOS/repriseos/releases/tag/v0.5.1),
GNU Make, Python 3.11 or later, and an ARM bare-metal GCC toolchain.

```sh
make all SDK=/path/to/rvx-sdk CROSS_COMPILE=/path/to/arm-elf-eabi-
make check SDK=/path/to/rvx-sdk
```

The archive includes a generated glyph atlas. Rebuild it when changing the
donor font with Pillow and fontTools installed.

```sh
python3 scripts/make_glyphs.py /path/to/NotoSansHebrew-Regular.ttf hebrew_glyphs.inc
```

SheenBidi v2.9.0 is bundled at commit `83f77108a2873600283f6da4b326a2dca7a3a7a6`.
Third-party notices are in `licenses/`. Hebrew combining marks remain with their
base characters and use approximate placement in the bundled glyph renderer.

## Prepare a QEMU disk

The metadata screen includes its own Hebrew glyphs. Stock layouts need the
glyphs in their native fonts. With mtools and Python fontTools installed, use a
local copy of the Noto Sans Hebrew variable TTF to prepare a new disk image.

```sh
python3 scripts/prepare_qemu_fonts.py baseline.img NotoSansHebrew.ttf hebrew.img
```

The script extracts the existing fonts from a 2.0.5 4K-sector QEMU disk and adds
the Hebrew outlines to a copy. It does not distribute Apple's font files or
overwrite the input image. Install the built RVX at `/Reprise/Extensions/` on
the test image's FAT data volume and include the assembled RepriseOS v0.5.1
image at `/Reprise/Firmware/reprise.bin`. Use the iPod Classic QEMU machine
with that image and the matching 2.0.5 body and payload.

## Verification

The package was built for RVX 2.4 and inspected with the release SDK. Host
checks cover Hebrew visual order, mixed text and numbers, Japanese and English,
combining marks, and clipping during long-title scrolling. The QEMU runtime
check requires the matching RepriseOS 2.0.5 OSOS image.
