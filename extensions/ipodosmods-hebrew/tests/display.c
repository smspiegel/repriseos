/* SPDX-License-Identifier: GPL-3.0-only */

#include "hebrew_visual.h"
#include "metadata_draw.h"
#include <assert.h>
#include <string.h>

static int left, right, rectangles;
static char native[64];
static unsigned native_bytes;
static int first_x;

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
    if (!native_bytes)
        first_x = x;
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
    assert(metadata_starts_rtl("שלום (Live 12)", 64));
    assert(metadata_starts_rtl("02 — שלום", 64));
    assert(!metadata_starts_rtl("Live 12 — שלום", 64));
    assert(!metadata_starts_rtl("日本語 — שלום", 64));
    assert(!metadata_starts_rtl("123 —", 64));
    assert(!metadata_starts_rtl("\u2067שלום\u2069 English", 64));
    const char *with_mark = "שָלום";
    assert(strcmp(metadata_skip_cluster(with_mark, strlen(with_mark)), "לום") == 0);
    const char *last_mark = "אָשָ";
    assert(strcmp(last_mark + metadata_last_cluster(last_mark, strlen(last_mark)), "שָ") == 0);

    char visual[768];
    const char *hebrew = "שלום עולם";
    assert(hebrew_visual_order(hebrew, visual, 4) == hebrew);

    left = 12;
    right = 308;
    const char *mixed = hebrew_visual_order("שלום (Live 12)", visual, sizeof(visual));
    assert(metadata_draw_line(mixed, 1, left, 20, right - left, 90, 0xff112233) == 0);
    assert(first_x == left && rectangles > 0 && strcmp(native, "(Live 12) ") == 0);

    native_bytes = 0;
    const char *japanese = "夜の散歩";
    assert(metadata_draw_line(japanese, 0, left, 20, right - left, 0, 0xff112233) == 0);
    assert(strcmp(native, japanese) == 0);

    right = left + 40;
    native_bytes = 0;
    assert(metadata_draw_line("abcde", 1, left, 20, 40, 0, 0xff112233) == 0);
    assert(first_x == left && strcmp(native, "abcde") == 0);
    native_bytes = 0;
    assert(metadata_draw_line("abcdefgh", 1, left, 20, 40, 0, 0xff112233) == 24);
    assert(first_x == left && strcmp(native, "…efgh") == 0);
    native_bytes = 0;
    assert(metadata_draw_line("abcdefgh", 1, left, 20, 40, 8, 0xff112233) == 24);
    assert(first_x == left && strcmp(native, "…defg") == 0);
    native_bytes = 0;
    assert(metadata_draw_line("abcdefgh", 1, left, 20, 40, 24, 0xff112233) == 24);
    assert(first_x == left && strcmp(native, "abcde") == 0);
    native_bytes = 0;
    assert(metadata_draw_line("abcdefgh", 0, left, 20, 40, 0, 0xff112233) == 24);
    assert(first_x == right - 8 && strcmp(native, "…abcd") == 0);

    right = 308;

    const char *logical = "זה שיר עם כותרת ארוכה במיוחד לבדיקת גלילה ושבירת שורה במסך הקטן";
    const char *long_title = hebrew_visual_order(logical, visual, sizeof(visual));
    int overflow = metadata_draw_line(long_title, 1, left, 20, right - left, 0, 0xff112233);
    assert(overflow > 0);
    rectangles = 0;
    assert(metadata_draw_line(long_title, 1, left, 20, right - left, overflow, 0xff112233) == overflow);
    assert(rectangles > 0);
    return 0;
}
