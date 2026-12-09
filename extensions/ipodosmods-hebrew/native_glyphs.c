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

enum raster_size { RASTER_UNAVAILABLE, RASTER_STANDARD, RASTER_COMPACT };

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

static enum raster_size calculate_metrics(const void *font, const struct glyph *glyph,
                                          struct native_metrics *out)
{
    const uint8_t *bytes = font;
    if (*(const uint32_t *)(bytes + SCALABLE_FONT_SLOT) == UINT32_MAX)
        return RASTER_UNAVAILABLE;
    const uint8_t *size = *(const uint8_t *const *)(bytes + SCALABLE_FONT_SIZE);
    if (!size)
        return RASTER_UNAVAILABLE;
    const uint16_t *ppem = (const uint16_t *)(size + FREETYPE_SIZE_PPEM);
    if (!ppem[0] || !ppem[1] || ppem[0] > MAX_PPEM || ppem[1] > MAX_PPEM)
        return RASTER_UNAVAILABLE;
    unsigned x_ppem = ppem[0], y_ppem = ppem[1];
    /* The 2.0.5 small face is used by album track rows and secondary labels.
     * Keep one set of metrics and pixels per cached font and glyph index. */
    int compact = x_ppem == SMALL_FONT_PPEM && y_ppem == SMALL_FONT_PPEM;
    if (compact) {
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
    return compact ? RASTER_COMPACT : RASTER_STANDARD;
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
                             (struct native_metrics *)(uintptr_t)output) != RASTER_UNAVAILABLE;
}

static unsigned overlap(unsigned from, unsigned to, unsigned cell, unsigned unit)
{
    unsigned start = cell * unit, end = start + unit;
    return (end < to ? end : to) - (start > from ? start : from);
}

static void render_compact(const struct glyph *glyph, const uint8_t *source,
                           unsigned width, unsigned height, uint8_t *destination,
                           unsigned stride)
{
    /* In this integer grid, each output pixel covers glyph->width by glyph->height
     * units. Weight each intersecting source pixel by the area it contributes. */
    unsigned area = glyph->width * glyph->height;
    for (unsigned y = 0; y < height; ++y) {
        unsigned top = y * glyph->height, bottom = top + glyph->height;
        for (unsigned x = 0; x < width; ++x) {
            unsigned left = x * glyph->width, right = left + glyph->width;
            unsigned coverage = 0;
            for (unsigned row = top / height; row * height < bottom; ++row) {
                unsigned weight_y = overlap(top, bottom, row, height);
                for (unsigned column = left / width; column * width < right; ++column) {
                    unsigned weight_x = overlap(left, right, column, width);
                    coverage += source[row * glyph->width + column] * weight_x * weight_y;
                }
            }
            destination[x] = (coverage * 17 + area / 2) / area;
        }
        destination += stride;
    }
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
    enum raster_size raster = calculate_metrics(font, glyph, &metrics);
    if (raster == RASTER_UNAVAILABLE || stride < metrics.width)
        return 0;
    if (!metrics.width || !metrics.height)
        return 1;
    const uint8_t *source = hebrew_glyph_pixels(glyph);
    if (raster == RASTER_COMPACT) {
        render_compact(glyph, source, metrics.width, metrics.height, destination, stride);
        return 1;
    }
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
