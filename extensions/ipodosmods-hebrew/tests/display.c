/* SPDX-License-Identifier: GPL-3.0-only */

#include "hebrew_visual.h"
#include "metadata_draw.h"
#include <assert.h>
#include <string.h>

static int left, right, rectangles;
static char native[64];
static unsigned native_bytes;

int rv_gfx_measure(uint8_t font, const char *text)
{
    assert(font == RV_FONT_TEXT && *text);
    return 8;
}

int rv_gfx_line_height(uint8_t font)
{
    assert(font == RV_FONT_TEXT);
    return 16;
}

void rv_gfx_text(int x, int y, uint8_t font, rv_color color, const char *text)
{
    assert(x >= left && x + 8 <= right && y >= 0);
    assert(font == RV_FONT_TEXT && color == 0xff112233);
    size_t bytes = strlen(text);
    assert(native_bytes + bytes < sizeof(native));
    memcpy(native + native_bytes, text, bytes + 1);
    native_bytes += bytes;
}

void rv_gfx_fill(const struct rv_rect *rect, rv_color color)
{
    assert(rect->x >= left && rect->x + rect->width <= right);
    assert(rect->width > 0 && rect->height == 1 && rect->y >= 0);
    assert((color & 0xffffff) == 0x112233 && color >> 24);
    ++rectangles;
}

static void check_order(const char *logical, const char *expected)
{
    char visual[768];
    assert(strcmp(hebrew_visual_order(logical, visual, sizeof(visual)), expected) == 0);
}

int main(void)
{
    check_order("שלום עולם", "םלוע םולש");
    check_order("שלום (Live 12)", "(Live 12) םולש");
    check_order("Live 12 (שלום)", "Live 12 (םולש)");
    check_order("שָׁלוֹם", "םוֹלשָׁ");
    check_order("שלום\r\nתמר לוי", "םולש\r\nיול רמת");
    check_order("夜の散歩", "夜の散歩");
    check_order("Blue Circuit", "Blue Circuit");

    char visual[768];
    const char *hebrew = "שלום עולם";
    assert(hebrew_visual_order(hebrew, visual, 4) == hebrew);

    left = 12;
    right = 308;
    const char *mixed = hebrew_visual_order("שלום (Live 12)", visual, sizeof(visual));
    assert(metadata_draw_line(mixed, left, 20, right - left, 0, 0xff112233) == 0);
    assert(rectangles > 0 && strcmp(native, "(Live 12) ") == 0);

    native_bytes = 0;
    const char *japanese = "夜の散歩";
    assert(metadata_draw_line(japanese, left, 20, right - left, 0, 0xff112233) == 0);
    assert(strcmp(native, japanese) == 0);

    const char *logical = "זה שיר עם כותרת ארוכה במיוחד לבדיקת גלילה ושבירת שורה במסך הקטן";
    const char *long_title = hebrew_visual_order(logical, visual, sizeof(visual));
    int overflow = metadata_draw_line(long_title, left, 20, right - left, 0, 0xff112233);
    assert(overflow > 0);
    rectangles = 0;
    assert(metadata_draw_line(long_title, left, 20, right - left, overflow, 0xff112233) == overflow);
    assert(rectangles > 0);
    return 0;
}
