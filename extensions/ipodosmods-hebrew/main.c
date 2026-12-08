/* SPDX-License-Identifier: GPL-3.0-only */

#include "hebrew_visual.h"
#include "metadata_draw.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_media.h"
#include "rv_sites.h"
#include "rv_ui.h"

enum { FIELD_BYTES = 768, FIELD_COUNT = 3, MARGIN = 12 };

static rv_extension_handle extension;
static struct {
    char fields[FIELD_COUNT][FIELD_BYTES];
    int offset;
    int overflow;
    int available;
} metadata;

void *metadata_allocate(size_t bytes)
{
    return rv_alloc(extension, bytes);
}

void metadata_free(void *block)
{
    if (block)
        rv_free(extension, block);
}

static void snapshot(const void *item)
{
    static const uint32_t slots[FIELD_COUNT] = {
        MediaItem_title_method, MediaItem_artist_method, MediaItem_album_method,
    };

    metadata.available = rv_item_valid(item);
    if (!metadata.available)
        return;

    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        uint32_t string_storage[NativeString_bytes / sizeof(uint32_t)];
        struct NativeString *string = (void *)string_storage;
        const char *text = rv_item_text(item, slots[i], string);
        rv_copy_utf8(metadata.fields[i], sizeof(metadata.fields[i]), text ? text : "");
        NativeString_Destroy(string);
    }
}

static void reorder_snapshot(void)
{
    if (!metadata.available)
        return;

    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        char visual[FIELD_BYTES];
        if (hebrew_visual_order(metadata.fields[i], visual, sizeof(visual)) == visual)
            rv_copy_utf8(metadata.fields[i], sizeof(metadata.fields[i]), visual);
    }
}

static void show_metadata(const struct rv_context *ctx)
{
    metadata.offset = 0;
    metadata.overflow = 0;
    if (ctx->item) {
        snapshot(ctx->item);
    } else {
        uint32_t item_storage[MediaItem_bytes / sizeof(uint32_t)];
        struct MediaItem *item = (void *)item_storage;
        void *player = rv_player_lock();
        rv_player_current(player, item);
        snapshot(item);
        MediaItem_Destroy(item);
        rv_player_unlock(player);
    }
    reorder_snapshot();
    rv_ui_push(ctx->self, "metadata", NULL);
}

static void draw(const struct rv_context *ctx, int width, int height)
{
    (void)ctx;
    rv_color text = rv_gfx_color(RV_COLOR_TEXT);
    rv_color dim = rv_gfx_color(RV_COLOR_DIM);
    if (!metadata.available) {
        rv_gfx_text(MARGIN, MARGIN, RV_FONT_TEXT, text, "No track selected");
        return;
    }
    static const char *const labels[FIELD_COUNT] = {"Title", "Artist", "Album"};
    int overflow = 0;
    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        int y = MARGIN + 48 * (int)i;
        rv_gfx_text(MARGIN, y, RV_FONT_TEXT, dim, labels[i]);
        const char *value = metadata.fields[i][0] ? metadata.fields[i] : "—";
        int extra = metadata_draw_line(
            value, MARGIN, y + 18, width - 2 * MARGIN, metadata.offset, text);
        if (extra > overflow)
            overflow = extra;
    }
    metadata.overflow = overflow;
    if (overflow)
        rv_gfx_text(MARGIN, height - 26, RV_FONT_TEXT, dim, "Scroll for more");
}

static int input(const struct rv_context *ctx, const struct rv_input *event)
{
    if (event->kind != RV_INPUT_WHEEL || !metadata.overflow)
        return 0;
    int next = metadata.offset + 12 * event->delta;
    if (next < 0)
        next = 0;
    if (next > metadata.overflow)
        next = metadata.overflow;
    if (next != metadata.offset) {
        metadata.offset = next;
        rv_ui_invalidate(ctx->self, NULL);
    }
    return 1;
}

static uint32_t draw_hebrew_text(uint32_t view, uint32_t text, uint32_t style,
                                 const void *next)
{
    char visual[FIELD_BYTES];
    const char *display = hebrew_visual_order((const char *)(uintptr_t)text,
                                              visual, sizeof(visual));
    return rv_hook_next(next, view, (uintptr_t)display, style, 0, 0, 0);
}

static uint32_t set_marquee_text(uint32_t string, uint32_t text, const void *next)
{
    char visual[FIELD_BYTES];
    const char *display = hebrew_visual_order((const char *)(uintptr_t)text,
                                              visual, sizeof(visual));
    return rv_hook_next(next, string, (uintptr_t)display, 0, 0, 0, 0);
}

void *ImportGlyphFields_Get(void);

static uint32_t preload_hebrew(uint32_t preloader, uint32_t screen, const void *next)
{
    static const uint16_t letters[] = {
        0x05d0, 0x05d1, 0x05d2, 0x05d3, 0x05d4, 0x05d5, 0x05d6, 0x05d7, 0x05d8,
        0x05d9, 0x05da, 0x05db, 0x05dc, 0x05dd, 0x05de, 0x05df, 0x05e0, 0x05e1,
        0x05e2, 0x05e3, 0x05e4, 0x05e5, 0x05e6, 0x05e7, 0x05e8, 0x05e9, 0x05ea,
    };
    static const uint8_t music_fields[] = {0, 1, 2, 3, 5};
    void *fields = ImportGlyphFields_Get();
    if (fields) {
        for (unsigned i = 0; i < RV_COUNT(music_fields); ++i)
            ImportGlyphFields_AddUtf16(fields, music_fields[i], letters, RV_COUNT(letters));
    }
    return rv_hook_next(next, preloader, screen, 0, 0, 0, 0);
}

static const struct rv_hook hooks[] = {
    RV_HOOK_FILTER(RV_SITE_TextView_DrawString_entry, draw_hebrew_text),
    RV_HOOK_FILTER(RV_RAW_SITE(0), set_marquee_text),
    RV_HOOK_FILTER(RV_RAW_SITE(1), preload_hebrew),
};

static const struct rv_screen screens[] = {
    RV_SCREEN_CANVAS("metadata", "Hebrew Metadata", draw, input),
};

static const struct rv_menu_entry entries[] = {
    RV_MENUS_ENTRY(RV_MENU_BIT(RV_MENU_NOW_PLAYING_CONTEXT) |
                   RV_MENU_BIT(RV_MENU_SONG_CONTEXT), 0,
                   RV_ROW_ACTION("Hebrew Metadata", show_metadata)),
};

static const struct rv_descriptor descriptor = {
    .size = sizeof descriptor, RV_HOOKS(hooks), RV_SCREENS(screens), RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle self)
{
    extension = self;
    return &descriptor;
}
