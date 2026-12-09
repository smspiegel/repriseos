/* SPDX-License-Identifier: GPL-3.0-only */

#include "metadata_draw.h"
#include "native_glyphs.h"

/* Apple 2.0.5 uses 16-bit indices. All four stock scalable faces end below
 * 0x4300, leaving this block available for the extension's Hebrew atlas. */
enum {
    HEBREW_FIRST = 0x0590,
    HEBREW_LAST = 0x05ff,
    ATLAS_INDEX = 0x6000,
    ATLAS_PPEM = 18,
    MAX_PPEM = 64,
    SMALL_FONT_PPEM = 13,
    COMPACT_WIDTH_PPEM = 11,
    COMPACT_HEIGHT_PPEM = 12,
    SCALABLE_FONT_SLOT = 0x64,
    SCALABLE_FONT_SIZE = 0x68,
    FREETYPE_SIZE_PPEM = 0x0c,
};

struct native_metrics {
    uint32_t reserved, width, height;
    int16_t advance, left, reserved_short, top;
};

extern int ScalableFont_RenderGlyph(void *font, uint32_t flags, uint32_t index,
                                    uint8_t *destination, unsigned stride);

static const struct glyph *atlas_glyph(uint32_t index)
{
    if (index < ATLAS_INDEX || index > ATLAS_INDEX + HEBREW_LAST - HEBREW_FIRST)
        return NULL;
    return hebrew_glyph_lookup(index - ATLAS_INDEX + HEBREW_FIRST);
}

static int scaled(int value, unsigned ppem)
{
    unsigned magnitude = value < 0 ? -value : value;
    int pixels = (magnitude * ppem + ATLAS_PPEM / 2) / ATLAS_PPEM;
    return value < 0 ? -pixels : pixels;
}

static unsigned extent(unsigned value, unsigned ppem)
{
    unsigned pixels = scaled(value, ppem);
    return value && !pixels ? 1 : pixels;
}

static int calculate_metrics(const void *font, const struct glyph *glyph,
                             struct native_metrics *out)
{
    const uint8_t *bytes = font;
    if (*(const uint32_t *)(bytes + SCALABLE_FONT_SLOT) == UINT32_MAX)
        return 0;
    const uint8_t *size = *(const uint8_t *const *)(bytes + SCALABLE_FONT_SIZE);
    if (!size)
        return 0;
    const uint16_t *ppem = (const uint16_t *)(size + FREETYPE_SIZE_PPEM);
    if (!ppem[0] || !ppem[1] || ppem[0] > MAX_PPEM || ppem[1] > MAX_PPEM)
        return 0;
    unsigned x_ppem = ppem[0], y_ppem = ppem[1];
    /* The 2.0.5 small face is used by album track rows and secondary labels.
     * Keep one set of metrics and pixels per cached font and glyph index. */
    if (x_ppem == SMALL_FONT_PPEM && y_ppem == SMALL_FONT_PPEM) {
        x_ppem = COMPACT_WIDTH_PPEM;
        y_ppem = COMPACT_HEIGHT_PPEM;
    }
    int left = scaled(glyph->left, x_ppem);
    unsigned width = extent(glyph->width, x_ppem);
    if (!glyph->advance)
        left -= (int)width;
    *out = (struct native_metrics){
        .width = width, .height = extent(glyph->height, y_ppem),
        .advance = extent(glyph->advance, x_ppem), .left = left,
        .top = -scaled(glyph->top, y_ppem),
    };
    return 1;
}

uint32_t native_glyph_index(uint32_t font, uint32_t codepoint, const void *next)
{
    uint32_t original = rv_hook_next(next, font, codepoint, 0, 0, 0, 0);
    return original || !hebrew_glyph_lookup(codepoint) ? original
        : ATLAS_INDEX + codepoint - HEBREW_FIRST;
}

uint32_t native_glyph_metrics(uint32_t font, uint32_t index, uint32_t output,
                              const void *next)
{
    const struct glyph *glyph = atlas_glyph(index);
    if (!glyph)
        return rv_hook_next(next, font, index, output, 0, 0, 0);
    return calculate_metrics((const void *)(uintptr_t)font, glyph,
                             (struct native_metrics *)(uintptr_t)output);
}

/* This vtable method has a fifth argument (stride). The raw word binding
 * preserves the complete native calling convention, including that argument. */
RV_ARM int native_glyph_render(void *font, uint32_t flags, uint32_t index,
                               uint8_t *destination, unsigned stride)
{
    const struct glyph *glyph = atlas_glyph(index);
    if (!glyph)
        return ScalableFont_RenderGlyph(font, flags, index, destination, stride);

    struct native_metrics metrics;
    if (!calculate_metrics(font, glyph, &metrics) || stride < metrics.width)
        return 0;
    const uint8_t *source = hebrew_glyph_pixels(glyph);
    for (unsigned y = 0; y < metrics.height; ++y) {
        unsigned row = y * glyph->height / metrics.height;
        for (unsigned x = 0; x < metrics.width; ++x) {
            unsigned column = x * glyph->width / metrics.width;
            destination[x] = source[row * glyph->width + column] * 17;
        }
        destination += stride;
    }
    return 1;
}
