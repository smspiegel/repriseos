/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef IPODOSMODS_METADATA_DRAW_H
#define IPODOSMODS_METADATA_DRAW_H

#include "rv_api.h"

enum { HEBREW_FIRST = 0x0590, HEBREW_LAST = 0x05ff };

struct glyph {
    uint16_t codepoint;
    int8_t left, top;
    uint8_t width, height, advance;
    uint16_t pixels;
};

const struct glyph *hebrew_glyph_lookup(uint32_t codepoint, int bold);
const uint8_t *hebrew_glyph_pixels(const struct glyph *glyph, int bold);

/* The offset counts pixels from the reading start and applies only to overflow. */
int metadata_draw_line(const char *visual, int rtl, int x, int y, int width, int offset,
                       rv_color color);

#endif
