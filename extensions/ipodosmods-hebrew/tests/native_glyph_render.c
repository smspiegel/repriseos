/* SPDX-License-Identifier: GPL-3.0-only */

#include "metadata_draw.h"
#include <assert.h>
#include <stddef.h>
#include <string.h>

/* Run the real rasterizer on the host, where ARM interworking is unnecessary. */
#undef RV_ARM
#define RV_ARM
#include "native_glyphs.c"

static const struct glyph dot = {0x05d0, 0, -5, 5, 5, 5, 0};

const struct glyph *hebrew_glyph_lookup(uint32_t codepoint)
{
    return codepoint == dot.codepoint ? &dot : NULL;
}

const uint8_t *hebrew_glyph_pixels(const struct glyph *glyph)
{
    static const uint8_t pixels[25] = {[12] = 15};
    assert(glyph == &dot);
    return pixels;
}

uint32_t rv_hook_next(const void *next, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                      uint32_t e, uint32_t f)
{
    return 0;
}

int ScalableFont_RenderGlyph(void *font, uint32_t flags, uint32_t index,
                             uint8_t *destination, unsigned stride)
{
    return 0;
}

int main(void)
{
    uint16_t size[FREETYPE_SIZE_PPEM / 2 + 2] = {[FREETYPE_SIZE_PPEM / 2] = 13, 13};
    struct fake_font {
        uint8_t padding[SCALABLE_FONT_SLOT];
        uint32_t slot;
        const uint16_t *size;
    } font = {.size = size};
    assert(offsetof(struct fake_font, size) == SCALABLE_FONT_SIZE);
    const struct glyph body = {0x05d0, 0, -11, 11, 11, 11, 0};
    struct native_metrics metrics;
    assert(calculate_metrics(&font, &body, &metrics) == RASTER_COMPACT);
    assert(metrics.width == 10 && metrics.height == 10);
    assert(metrics.top == 10 && metrics.advance == 10);

    uint32_t index = native_glyph_index(0, dot.codepoint, NULL);
    uint8_t output[25];
    memset(output, 0x55, sizeof(output));
    assert(native_glyph_render(&font, 0, index, output, 5));
    const uint8_t expected[] = {
        0,  0,  0,  0,  0x55,
        0,  41, 41, 0,  0x55,
        0,  41, 41, 0,  0x55,
        0,  0,  0,  0,  0x55,
        0x55, 0x55, 0x55, 0x55, 0x55,
    };
    assert(memcmp(output, expected, sizeof(output)) == 0);
    assert(!native_glyph_render(&font, 0, index, output, 3));

    size[FREETYPE_SIZE_PPEM / 2] = size[FREETYPE_SIZE_PPEM / 2 + 1] = 18;
    assert(native_glyph_render(&font, 0, index, output, 5));
    for (unsigned i = 0; i < sizeof(output); ++i)
        assert(output[i] == (i == 12 ? 255 : 0));
}
