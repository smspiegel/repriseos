/* SPDX-License-Identifier: GPL-3.0-only */

#include "metadata_draw.h"
#include <assert.h>
#include <stddef.h>

/* Run the real rasterizer on the host, where ARM interworking is unnecessary. */
#undef RV_ARM
#define RV_ARM
#include "native_glyphs.c"

static const struct glyph dot = {0x05d0, 0, 0, 3, 3, 3, 0};

const struct glyph *hebrew_glyph_lookup(uint32_t codepoint)
{
    return codepoint == dot.codepoint ? &dot : NULL;
}

const uint8_t *hebrew_glyph_pixels(const struct glyph *glyph)
{
    static const uint8_t pixels[9] = {0, 0, 0, 0, 15, 0, 0, 0, 0};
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
    uint32_t index = native_glyph_index(0, dot.codepoint, NULL);
    uint8_t output[9] = {0, 0, 0x55, 0, 0, 0x55, 0x55, 0x55, 0x55};
    assert(native_glyph_render(&font, 0, index, output, 3));
    assert(output[0] == 28 && output[1] == 28 && output[3] == 28 && output[4] == 28);
    assert(output[2] == 0x55 && output[5] == 0x55 && output[6] == 0x55);
    assert(!native_glyph_render(&font, 0, index, output, 1));

    size[FREETYPE_SIZE_PPEM / 2] = size[FREETYPE_SIZE_PPEM / 2 + 1] = 18;
    assert(native_glyph_render(&font, 0, index, output, 3));
    for (unsigned i = 0; i < sizeof(output); ++i)
        assert(output[i] == (i == 4 ? 255 : 0));
}
