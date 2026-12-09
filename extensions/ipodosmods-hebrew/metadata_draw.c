/* SPDX-License-Identifier: GPL-3.0-only */

#include "metadata_draw.h"
#include <SheenBidi/SheenBidi.h>

#include "hebrew_glyphs.inc"
#include "hebrew_bold_glyphs.inc"

const struct glyph *hebrew_glyph_lookup(uint32_t codepoint, int bold)
{
    if (codepoint < HEBREW_FIRST || codepoint > HEBREW_LAST)
        return NULL;
    const struct glyph *face = bold ? bold_glyphs : glyphs;
    unsigned low = 0;
    unsigned high = (bold ? sizeof(bold_glyphs) : sizeof(glyphs)) / sizeof(*face);
    while (low < high) {
        unsigned mid = low + (high - low) / 2;
        if (codepoint == face[mid].codepoint)
            return &face[mid];
        if (codepoint < face[mid].codepoint)
            high = mid;
        else
            low = mid + 1;
    }
    return NULL;
}

const uint8_t *hebrew_glyph_pixels(const struct glyph *glyph, int bold)
{
    return (bold ? bold_glyph_pixels : glyph_pixels) + glyph->pixels;
}

static void paint_glyph(const struct glyph *glyph, int pen, int baseline,
                        int left, int right, rv_color color)
{
    int x = pen + glyph->left;
    int y = baseline + glyph->top;
    for (unsigned row = 0; row < glyph->height; ++row) {
        const uint8_t *pixels = hebrew_glyph_pixels(glyph, 0) + row * glyph->width;
        for (unsigned begin = 0; begin < glyph->width;) {
            unsigned end = begin + 1;
            while (end < glyph->width && pixels[end] == pixels[begin])
                ++end;
            int first = x + (int)begin, last = x + (int)end;
            if (first < left)
                first = left;
            if (last > right)
                last = right;
            if (pixels[begin] && first < last) {
                struct rv_rect rectangle = {first, y + (int)row, last - first, 1};
                rv_color ink = (color & 0x00ffffff) | ((uint32_t)pixels[begin] * 17 << 24);
                rv_gfx_fill(&rectangle, ink);
            }
            begin = end;
        }
    }
}

static int line(const SBCodepointSequence *sequence, int x, int y,
                int left, int right, rv_color color, int paint)
{
    const char *text = sequence->stringBuffer;
    int pen = x, previous_advance = 0;
    for (SBUInteger index = 0; index < sequence->stringLength;) {
        SBUInteger first = index;
        SBCodepoint cp = SBCodepointSequenceGetCodepointAt(sequence, &index);
        if (index <= first || index > first + 4 || cp == '\n' || cp == '\r')
            break;
        const struct glyph *glyph = hebrew_glyph_lookup(cp, 0);
        if (glyph) {
            int origin = pen;
            if (!glyph->advance)
                origin -= (previous_advance + glyph->width) / 2 + glyph->left;
            if (paint)
                paint_glyph(glyph, origin, y + 16, left, right, color);
            pen += glyph->advance;
            if (glyph->advance)
                previous_advance = glyph->advance;
            continue;
        }
        char character[5] = {0};
        for (unsigned i = 0; i < index - first; ++i)
            character[i] = text[first + i];
        int advance = rv_gfx_measure(RV_FONT_TEXT, character);
        if (paint && pen >= left && pen + advance <= right) {
            int height = rv_gfx_line_height(RV_FONT_TEXT);
            rv_gfx_text(pen, y + (20 - height) / 2, RV_FONT_TEXT, color, character);
        }
        previous_advance = advance;
        pen += advance;
    }
    return pen - x;
}

int metadata_draw_line(const char *text, int rtl, int x, int y, int width, int offset,
                       rv_color color)
{
    if (width <= 0)
        return 0;
    SBUInteger length = 0;
    while (text[length])
        ++length;
    SBCodepointSequence sequence = {SBStringEncodingUTF8, text, length};
    int overflow = line(&sequence, x, y, x, x + width, color, 0) - width;
    if (overflow < 0)
        overflow = 0;
    if (offset > overflow)
        offset = overflow;

    int left = x, right = x + width;
    int origin = rtl ? x - overflow + offset : x - offset;
    if (offset < overflow) {
        const char *ellipsis = "…";
        int marker = rv_gfx_measure(RV_FONT_TEXT, ellipsis);
        if (marker > 0 && marker <= width) {
            int marker_x = rtl ? left : right - marker;
            int height = rv_gfx_line_height(RV_FONT_TEXT);
            rv_gfx_text(marker_x, y + (20 - height) / 2, RV_FONT_TEXT, color, ellipsis);
            if (rtl)
                left += marker;
            else
                right -= marker;
        }
    }
    line(&sequence, origin, y, left, right, color, 1);
    return overflow;
}
