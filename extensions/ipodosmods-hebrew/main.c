/* SPDX-License-Identifier: GPL-3.0-only */

#include "hebrew_visual.h"
#include "metadata_draw.h"
#include "native_glyphs.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_media.h"
#include "rv_sites.h"
#include "rv_ui.h"

enum { FIELD_BYTES = 768, FIELD_COUNT = 3, MARGIN = 12 };

static rv_extension_handle extension;
static struct {
    char fields[FIELD_COUNT][FIELD_BYTES];
    unsigned rtl_fields;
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
    metadata.rtl_fields = 0;
    if (!metadata.available)
        return;

    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        char visual[FIELD_BYTES];
        if (hebrew_visual_order(metadata.fields[i], visual, sizeof(visual)) == visual) {
            if (metadata_starts_rtl(metadata.fields[i], FIELD_BYTES))
                metadata.rtl_fields |= 1u << i;
            rv_copy_utf8(metadata.fields[i], sizeof(metadata.fields[i]), visual);
        }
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
            value, (metadata.rtl_fields >> i) & 1u,
            MARGIN, y + 18, width - 2 * MARGIN, metadata.offset, text);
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

/* TextView_DrawString reads this alignment byte before laying out the line. */
enum { TEXT_HORIZONTAL_ALIGNMENT = 0xe9, TEXT_ALIGN_RIGHT = 2 };
enum { NOW_PLAYING_ARTIST = 0x0dad08cb, NOW_PLAYING_ALBUM = 0x0dad08cc };

struct label_font {
    uint32_t words[2];
    uint8_t flags;
    int changed;
};

static void restore_label_font(void *graphics, const struct label_font *saved)
{
    if (saved->changed) {
        GraphicsContext_SetFont(graphics, saved->words);
        RV_FIELD(graphics, GraphicsContext_font_flags, uint8_t) = saved->flags;
    }
}

static int measure_label(uint8_t *view, void *graphics, const char *text,
                         int width, struct label_font *saved)
{
    View_BindGraphicsContext(view, graphics);
    int measured = GraphicsContext_MeasureUtf8(graphics, text);
    if (RV_FIELD(view, View_id, uint32_t) != RES_CoverFlow_AlbumArtist_Text ||
        width <= 0 || measured <= width)
        return measured;

    /* The album backside already uses and preloads this native font size. */
    static uint32_t font[2];
    if (!font[0])
        Font_Construct(font, "Helvetica", 0x3a, 0);
    if (!font[0])
        return measured;

    memcpy(saved->words, (uint8_t *)graphics + GraphicsContext_font, sizeof(saved->words));
    saved->flags = RV_FIELD(graphics, GraphicsContext_font_flags, uint8_t);
    saved->changed = 1;
    GraphicsContext_SetFont(graphics, font);
    int compact = GraphicsContext_MeasureUtf8(graphics, text);
    if (compact > 0 && compact < measured)
        return compact;
    restore_label_font(graphics, saved);
    saved->changed = 0;
    return measured;
}

/* The firmware lays out these strings after RVX has reordered them. Reuse
 * the native renderer for the shortened string, including its view styling. */
static const char *fit_right(void *graphics, char *display, int width)
{
    if (GraphicsContext_MeasureUtf8(graphics, display) <= width)
        return display;
    if (GraphicsContext_MeasureUtf8(graphics, "…") > width)
        return "";

    size_t remaining = strlen(display);
    char *start = display;
    do {
        char *suffix = (char *)metadata_skip_cluster(start, remaining);
        remaining -= suffix - start;
        start = suffix;
        memcpy(start - 3, "…", 3);
    } while (remaining && GraphicsContext_MeasureUtf8(graphics, start - 3) > width);
    return start - 3;
}

static uint32_t drawing_marquee_view;
static const char *scroll_right(uint32_t view, const char *logical, void *graphics,
                                char *display, int width, int overflow);

static int should_scroll(const uint8_t *view)
{
    enum { VIEW_HIGHLIGHTED = 8 };
    uint32_t id = *(const uint32_t *)(view + View_id);
    uint32_t flags = *(const uint32_t *)(view + View_flags);
    return (flags & VIEW_HIGHLIGHTED) || id == NOW_PLAYING_ARTIST || id == NOW_PLAYING_ALBUM ||
           id == RES_CoverFlow_AlbumTitle_Text || id == RES_CoverFlow_AlbumArtist_Text ||
           id == RES_CoverFlow_Backside_AlbumTitle_Text || id == RES_CoverFlow_Backside_AlbumArtist_Text;
}

static uint32_t draw_hebrew_text(uint32_t view, uint32_t text, uint32_t style,
                                 const void *next)
{
    if (view == drawing_marquee_view)
        return rv_hook_next(next, view, text, style, 0, 0, 0);
    char visual[FIELD_BYTES + 3];
    const char *logical = (const char *)(uintptr_t)text;
    const char *display = hebrew_visual_order(logical, visual + 3, FIELD_BYTES);
    if (display == logical)
        return rv_hook_next(next, view, text, style, 0, 0, 0);

    uint8_t *native = (uint8_t *)(uintptr_t)view;
    int rtl = metadata_starts_rtl(logical, FIELD_BYTES);
    if (!rtl && RV_FIELD(native, View_id, uint32_t) != RES_CoverFlow_AlbumArtist_Text)
        return rv_hook_next(next, view, (uintptr_t)display, style, 0, 0, 0);

    void *graphics = native + TextView_context;
    int32_t rect[4];
    View_GetLocalContentRect(native, rect);
    int width = rect[3] - rect[1];
    struct label_font saved = {0};
    int overflow = measure_label(native, graphics, display, width, &saved) - width;
    uint8_t alignment = native[TEXT_HORIZONTAL_ALIGNMENT];
    if (rtl && width > 0 && overflow > 0) {
        display = should_scroll(native)
            ? scroll_right(view, logical, graphics, visual + 3, width, overflow)
            : fit_right(graphics, visual + 3, width);
        native[TEXT_HORIZONTAL_ALIGNMENT] = TEXT_ALIGN_RIGHT;
    }
    uint32_t result = rv_hook_next(next, view, (uintptr_t)display, style, 0, 0, 0);
    native[TEXT_HORIZONTAL_ALIGNMENT] = alignment;
    restore_label_font(graphics, &saved);
    return result;
}

enum {
    MARQUEE_INTERVAL_MS = 80,
    MARQUEE_PAUSE_US = 1250000,
    MARQUEE_PIXEL_US = 40000,
    MARQUEE_RECENT_US = 500000,
};

/* View addresses are keys only. A timer always redraws the current UI and
 * never dereferences a view that might have been destroyed or recycled. */
static struct marquee_state {
    uint32_t view, text_hash, started, seen;
    int overflow;
} marquees[4];
static struct rv_timer *marquee_timer;

static void redraw_marquees(void *unused)
{
    (void)unused;
    uint32_t now = Clock_GetMicroseconds();
    int active = 0;
    for (unsigned i = 0; i < RV_COUNT(marquees); ++i) {
        struct marquee_state *state = &marquees[i];
        if (state->view && state->overflow > 0 && now - state->seen < MARQUEE_RECENT_US)
            active = 1;
    }
    if (active)
        rv_ui_redraw(extension);
    else
        rv_timer_cancel(extension, &marquee_timer);
}

static int marquee_offset(uint32_t view, const char *logical, int overflow)
{
    uint32_t now = Clock_GetMicroseconds();
    uint32_t hash = 2166136261u;
    while (*logical)
        hash = (hash ^ (uint8_t)*logical++) * 16777619u;
    struct marquee_state *oldest = &marquees[0];
    struct marquee_state *state = NULL;
    for (unsigned i = 0; i < RV_COUNT(marquees); ++i) {
        struct marquee_state *candidate = &marquees[i];
        if (candidate->view == view) {
            state = candidate;
            break;
        }
        if (!candidate->view || now - candidate->seen > now - oldest->seen)
            oldest = candidate;
    }
    if (!state)
        state = oldest;
    if (state->view != view || state->text_hash != hash || now - state->seen >= MARQUEE_RECENT_US)
        *state = (struct marquee_state){view, hash, now, now, overflow};

    uint32_t elapsed = now - state->started;
    uint32_t pixels = elapsed > MARQUEE_PAUSE_US ? (elapsed - MARQUEE_PAUSE_US) / MARQUEE_PIXEL_US : 0;
    state->seen = now;
    state->overflow = pixels < (uint32_t)overflow ? overflow : 0;
    if (state->overflow && !marquee_timer)
        marquee_timer = rv_timer_start(extension, MARQUEE_INTERVAL_MS, 1, redraw_marquees, NULL);
    return pixels < (uint32_t)overflow ? (int)pixels : overflow;
}

static const char *scroll_right(uint32_t view, const char *logical, void *graphics,
                                char *display, int width, int overflow)
{
    int pixels = marquee_offset(view, logical, overflow);
    int at_end = pixels == overflow;
    size_t length = strlen(display);
    while (length && pixels > 0) {
        size_t previous = metadata_last_cluster(display, length);
        int advance = GraphicsContext_MeasureUtf8(graphics, display + previous);
        if (!at_end && pixels < advance)
            break;
        if (!at_end)
            pixels -= advance;
        length = previous;
        display[length] = '\0';
        if (at_end && GraphicsContext_MeasureUtf8(graphics, display) <= width)
            break;
    }
    return fit_right(graphics, display, width);
}

static uint32_t draw_marquee(uint32_t view, uint32_t text, uint32_t style, const void *next)
{
    const char *logical = (const char *)(uintptr_t)text;
    char visual[FIELD_BYTES + 3];
    if (!logical || !metadata_starts_rtl(logical, FIELD_BYTES) ||
        hebrew_visual_order(logical, visual + 3, FIELD_BYTES) == logical)
        return rv_hook_next(next, view, text, style, 0, 0, 0);

    uint8_t *native = (uint8_t *)(uintptr_t)view;
    void *graphics = native + TextView_context;
    int32_t rect[4];
    View_GetLocalContentRect(native, rect);
    int width = rect[3] - rect[1];
    struct label_font saved = {0};
    int overflow = measure_label(native, graphics, visual + 3, width, &saved) - width;
    if (width <= 0 || (overflow <= 0 && !saved.changed))
        return rv_hook_next(next, view, text, style, 0, 0, 0);

    const char *visible = overflow > 0
        ? scroll_right(view, logical, graphics, visual + 3, width, overflow) : visual + 3;
    uint8_t alignment = native[TEXT_HORIZONTAL_ALIGNMENT];
    uint32_t saved_view = drawing_marquee_view;
    drawing_marquee_view = view;
    if (overflow > 0)
        native[TEXT_HORIZONTAL_ALIGNMENT] = TEXT_ALIGN_RIGHT;
    TextView_DrawString(native, visible, (void *)(uintptr_t)style);
    native[TEXT_HORIZONTAL_ALIGNMENT] = alignment;
    drawing_marquee_view = saved_view;
    restore_label_font(graphics, &saved);
    return 0;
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
    RV_HOOK_FILTER(RV_RAW_SITE(2), draw_marquee),
    RV_HOOK_FILTER(RV_RAW_SITE(3), native_glyph_index),
    RV_HOOK_FILTER(RV_RAW_SITE(4), native_glyph_metrics),
    RV_HOOK_POINTER(RV_RAW_SITE(5), native_glyph_render),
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
