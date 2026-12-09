# iPodOSMods Hebrew Metadata

This build targets RepriseOS v0.5.2 and its Apple 2.0.5 runtime. It uses RVX
manifest format 5. The v0.4.0 build uses format 4 for RepriseOS v0.5.1.

Choose **Hebrew Metadata** in the song or Now Playing context menu. The extension
copies the title, artist and album into its own display and uses a bundled
Hebrew glyph atlas. The click wheel pans long values. English, Japanese, Latin
text in mixed titles, and punctuation use the stock glyph renderer inside the
extension's screen.

The extension also applies bidirectional ordering in the native Songs,
Now Playing, and Cover Flow views, including the album's track list. The
firmware uses the bundled Hebrew glyphs when its own scalable font is
missing one. The media library and its sort keys stay in logical order.

Each native view keeps its stock font size. The fallback scales both axes
with the native face and follows its regular or bold weight. Outlying marks
fit within the face's ascent and descent. Scrolling uses the same glyphs as
the static labels.

Each title, artist, and album field keeps its normal alignment when it fits.
For an overflowing line whose first strong character is right-to-left, the
resting text starts at the right edge with a left ellipsis. In views that
scroll, the native marquee controls the delay, pixel steps, wrap, and focus
resets. The Hebrew text moves right to reveal more text on the left. The same
reading order applies when the wheel pans the metadata screen. Leading digits
and punctuation do not decide the direction.

## Install

The build produces `build/ipodosmods-hebrew.rvx`. Copy this file to
`/Reprise/Extensions/` on an iPod running RepriseOS v0.5.2, eject, and restart
into RepriseOS. The firmware loads the extension at boot.

Hold **Select** on a song or in Now Playing and choose **Hebrew Metadata**.
The same file also supplies Hebrew glyphs to the native views when needed.
It works with the original firmware fonts on the verified QEMU setup.

## Build

Use the [RepriseOS v0.5.2 SDK](https://github.com/RepriseOS/repriseos/releases/tag/v0.5.2),
GNU Make, Python 3.11 or later, and an ARM bare-metal GCC toolchain.

```sh
make all SDK=/path/to/rvx-sdk CROSS_COMPILE=/path/to/arm-elf-eabi-
make check SDK=/path/to/rvx-sdk
```

The archive includes regular and bold glyph atlases. Rebuild them with
Pillow and fontTools when changing the donor font. The bold atlas uses
Noto Sans Hebrew Bold v3.001.

```sh
python3 scripts/make_glyphs.py /path/to/NotoSansHebrew-Regular.ttf hebrew_glyphs.inc
python3 scripts/make_glyphs.py --weight 700 /path/to/NotoSansHebrew-Bold.ttf hebrew_bold_glyphs.inc
```

SheenBidi v2.9.0 is bundled at commit `83f77108a2873600283f6da4b326a2dca7a3a7a6`.
Third-party notices are in `licenses/`. Hebrew combining marks remain with their
base characters and use approximate placement in the bundled glyph renderer.

## Verify in QEMU

Use a RepriseOS v0.5.2 guest with the original Apple 2.0.5 system fonts and
a disk with Hebrew and mixed-script tracks. Copy the RVX to
`/Reprise/Extensions/` on the test image's data volume. Open Songs, play a
track, and open an album in Cover Flow. Test both fitting and overflowing
Hebrew titles, artists, and albums. The older
`scripts/prepare_qemu_fonts.py` script can build a patched-font comparison
image for earlier extension versions.

## Verification

The package was built with the RVX 2.6 SDK and requires API 2.5 or newer. Host
checks cover Hebrew visual order, mixed text and numbers, Japanese and English,
combining marks, clipping during long-title scrolling, and the native line
bounds for all 87 bundled glyphs in both weights at five sizes. The QEMU runtime check
requires the matching RepriseOS 2.0.5 OSOS image.
