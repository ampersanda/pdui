// Tests pdui through pdui.h only, against a fake Playdate API where every
// character is 8x10 px. Run: scripts/test.sh

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pdui.h"

static int failures;
#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            printf("  FAIL %s:%d  %s\n", __func__, __LINE__, #cond);                               \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)
#define NEAR(a, b) (fabsf((a) - (b)) < 0.01f)

// --- fake API ---------------------------------------------------------------

typedef struct {
    char text[64];
    int x, y;
} Drawn;
static Drawn drawn[32];
static int drawn_count;
static int tracking;
static int reduce_flashing;
static LCDFont* font;
static int filled[LCD_COLUMNS]; // rectangles covering each column
static PduiRect clip;
static PduiRect clip_outside; // of the bitmap being drawn into

static int codepoint_bytes(const char* s, size_t count) { // the SDK counts codepoints
    int i = 0;
    while (count > 0 && s[i] != '\0') {
        i++;
        while (((unsigned char)s[i] & 0xC0) == 0x80)
            i++;
        count--;
    }

    return i;
}
static int fake_width(LCDFont* f, const void* t, size_t len, PDStringEncoding e, int track) {
    (void)f, (void)e;
    int chars = 0;
    for (int i = 0, n = codepoint_bytes(t, len); i < n; i++)
        chars += (((const char*)t)[i] & 0xC0) != 0x80;

    return chars * (8 + track);
}
static uint8_t fake_height(LCDFont* f) {
    (void)f;

    return 10;
}
static int fake_draw(const void* t, size_t len, PDStringEncoding e, int x, int y) {
    (void)e;
    Drawn* d = &drawn[drawn_count++ % 32];
    snprintf(d->text, sizeof(d->text), "%.*s", codepoint_bytes(t, len), (const char*)t);
    d->x = x;
    d->y = y;

    return 0;
}
static void fake_font(LCDFont* f) {
    font = f;
}
static void fake_set_tracking(int t) {
    tracking = t;
}
static int fake_get_tracking(void) {
    return tracking;
}
static void fake_clip(int x, int y, int w, int h) {
    clip = (PduiRect){ (float)x, (float)y, (float)w, (float)h };
}
static void fake_clear_clip(void) {
    clip = (PduiRect){ 0.0f, 0.0f, LCD_COLUMNS, LCD_ROWS };
}
static LCDBitmap* fake_new_bitmap(int w, int h, LCDColor c) {
    (void)w, (void)h, (void)c;

    return malloc(1);
}
static void fake_free_bitmap(LCDBitmap* b) {
    free(b);
}
static void fake_draw_bitmap(LCDBitmap* b, int x, int y, LCDBitmapFlip f) {
    (void)b, (void)x, (void)y, (void)f;
}
#define PATCH 16 // px per side
static int misaligned; // nine-patch pieces whose unscaled edge is off the box's edge
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static void fake_bitmap_data(LCDBitmap* b, int* w, int* h, int* row, uint8_t** m, uint8_t** d) {
    (void)b, (void)row, (void)m, (void)d;
    *w = *h = PATCH;
}
static int off_edge(float at, float start, float extent) {
    return at != start && at + PATCH != start + extent;
}
static void fake_draw_scaled(LCDBitmap* b, int x, int y, float sx, float sy) {
    (void)b;
    misaligned += (sx == 1.0f && off_edge((float)x, clip.x, clip.width))
        || (sy == 1.0f && off_edge((float)y, clip.y, clip.height));
}
static void fake_push(LCDBitmap* b) { // one level is enough here
    (void)b;
    clip_outside = clip;
    fake_clear_clip();
}
static void fake_pop(void) {
    clip = clip_outside;
}
static void fake_rect(int x, int y, int w, int h, LCDColor c) {
    (void)y, (void)h, (void)c;
    for (int i = (x > 0) ? x : 0; i < x + w && i < LCD_COLUMNS; i++)
        filled[i]++;
}
static void fake_round_rect(int x, int y, int w, int h, int r, int line, LCDColor c) {
    (void)x, (void)y, (void)w, (void)h, (void)r, (void)line, (void)c;
}
static int fake_reduce(void) {
    return reduce_flashing;
}

static int shapes; // drawn on the canvas since reset()
static int first_point[2]; // of the last polygon
static PduiRect last_box;
static float last_angles[2];
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static void fake_polygon(int n, int* xy, LCDColor c, LCDPolygonFillRule rule) {
    (void)n, (void)c, (void)rule;
    shapes++;
    first_point[0] = xy[0];
    first_point[1] = xy[1];
}
static void fake_fill_ellipse(int x, int y, int w, int h, float from, float to, LCDColor c) {
    (void)c;
    shapes++;
    last_box = (PduiRect){ (float)x, (float)y, (float)w, (float)h };
    last_angles[0] = from;
    last_angles[1] = to;
}
static void fake_ellipse(int x, int y, int w, int h, int line, float from, float to, LCDColor c) {
    (void)line;
    fake_fill_ellipse(x, y, w, h, from, to, c);
}
static void fake_line(int x1, int y1, int x2, int y2, int width, LCDColor c) {
    (void)x1, (void)y1, (void)x2, (void)y2, (void)width, (void)c;
}
static void fake_line_cap(LCDLineCapStyle style) {
    (void)style;
}

static struct playdate_graphics gfx;
static struct playdate_sys sys;
static PlaydateAPI api;
static uint8_t memory[256 * 1024];
static PduiArena arena;

static void reset(void) {
    memset(memory, 0xA5, sizeof(memory)); // a reused arena is full of old widgets
    pdui_arena_init(&arena, memory, sizeof(memory));
    drawn_count = 0;
    shapes = 0;
}
static PduiSize render(PduiWidget* w, float width, float height) {
    PduiSize size = pdui_layout(w, pdui_constraints_loose(width, height));
    pdui_paint(w, &api, 0.0f, 0.0f);

    return size;
}
static int drawn_at(const char* text, int x, int y) {
    for (int i = 0; i < drawn_count && i < 32; i++) {
        if (strcmp(drawn[i].text, text) == 0)
            return drawn[i].x == x && drawn[i].y == y;
    }

    return 0;
}
static void count_press(void* userdata) {
    (*(int*)userdata)++;
}

// --- text -------------------------------------------------------------------

static void paragraph_wraps_at_words(void) {
    reset();
    PduiSize size
        = render(pdui_paragraph(&arena, "aaa bbb ccc", NULL), 60.0f, 200.0f); // 7 characters fit
    CHECK(drawn_count == 2);
    CHECK(strcmp(drawn[0].text, "aaa bbb") == 0);
    CHECK(strcmp(drawn[1].text, "ccc") == 0);
    CHECK(NEAR(size.height, 20.0f));
}

static void paragraph_breaks_a_word_wider_than_the_line(void) {
    reset();
    PduiSize size
        = render(pdui_paragraph(&arena, "a bcdefghijk l", NULL), 40.0f, 200.0f); // 5 characters fit
    CHECK(size.width <= 40.0f);
    CHECK(drawn_count == 4);
    CHECK(strcmp(drawn[1].text, "bcdef") == 0);
    CHECK(strcmp(drawn[2].text, "ghijk") == 0);
    CHECK(strcmp(drawn[3].text, "l") == 0);
}

static void paragraph_slices_utf8_by_codepoint(void) {
    reset();
    render(pdui_paragraph(&arena, "\xC3\xA9\xC3\xA9\xC3\xA9 zz", NULL), 32.0f, 200.0f);
    CHECK(drawn_count == 2);
    CHECK(strcmp(drawn[0].text, "\xC3\xA9\xC3\xA9\xC3\xA9") == 0);
    CHECK(strcmp(drawn[1].text, "zz") == 0);
}

// The game places things below a paragraph by its measured height.
static void paragraph_paints_the_lines_it_measured(void) {
    srand(1);
    for (int round = 0; round < 3000; round++) {
        char text[41];
        int n = rand() % 40;
        for (int i = 0; i < n; i++)
            text[i] = "ab  c\nd e"[rand() % 9];
        text[n] = '\0';
        reset();
        PduiSize size = render(pdui_paragraph(&arena, text, NULL), (float)(rand() % 90), 1000.0f);
        int lines = (int)(size.height / 10.0f + 0.5f);

        if (drawn_count != lines && !(n == 0 && lines == 1)) {
            printf("  text \"%s\": measured %d lines, drew %d\n", text, lines, drawn_count);
            CHECK(drawn_count == lines);
            return;
        }
    }
}

static void styled_text_aligns_tracks_and_leads(void) {
    reset();
    PduiWidget* w = pdui_paragraph_styled(
        &arena, "aaaa bb", NULL, (PduiTextStyle){ .align = kAlignTextRight, .leading = 4 });
    PduiSize size = render(w, 50.0f, 200.0f);
    CHECK(NEAR(size.width, 50.0f));
    CHECK(drawn[0].x == 50 - 32);
    CHECK(drawn[1].x == 50 - 16);
    CHECK(drawn[1].y == 14);
    CHECK(NEAR(size.height, 24.0f));

    reset();
    w = pdui_text_styled(
        &arena, "ab", NULL, (PduiTextStyle){ .align = kAlignTextCenter, .tracking = 2 });
    render(w, 100.0f, 200.0f);
    CHECK(drawn[0].x == 40);
    CHECK(tracking == 0); // restored
}

// --- grids ------------------------------------------------------------------

typedef struct {
    int built;
    int first;
} BuildLog;

static PduiWidget* logged_item(PduiArena* a, int index, void* userdata) {
    BuildLog* log = (BuildLog*)userdata;

    if (log->built++ == 0)
        log->first = index;

    return pdui_sized_box(a, 1.0f, 1.0f, NULL);
}

static void horizontal_grid_fills_down_then_right(void) {
    reset();
    static const char* const labels[5] = { "a", "b", "c", "d", "e" };
    PduiWidget* kids[5];
    for (int i = 0; i < 5; i++)
        kids[i] = pdui_text(&arena, labels[i], NULL);
    PduiWidget* g = pdui_grid_view(&arena,
        (PduiGridViewStyle){ .axis = PDUI_AXIS_HORIZONTAL, .cross_count = 2, .aspect_ratio = 2.0f },
        0.0f, kids, 5);
    render(g, 100.0f, 40.0f); // cells are 40x20
    CHECK(drawn_at("b", 0, 20));
    CHECK(drawn_at("c", 40, 0));
    CHECK(NEAR(pdui_grid_view_max_scroll(g), 20.0f));
    CHECK(NEAR(pdui_grid_view_reveal_offset(g, 4), 20.0f));
}

static void grid_builder_builds_only_visible_cells(void) {
    for (int axis = 0; axis < 2; axis++) {
        reset();
        BuildLog log = { 0 };
        PduiWidget* g = pdui_grid_view_builder(&arena,
            (PduiGridViewStyle){ .axis = (PduiAxis)axis, .cross_count = 4 }, 4000, 1005.0f,
            logged_item, &log);
        pdui_layout(g, pdui_constraints_loose(100.0f, 100.0f)); // 25 px cells
        CHECK(log.built == 5 * 4);
        CHECK(log.first == 40 * 4);
        CHECK(NEAR(pdui_grid_view_builder_max_scroll(g), 25000.0f - 100.0f));
    }
}

static void builders_build_nothing_outside_the_content(void) {
    const float offsets[] = { -110.0f, 99999.0f };
    for (int i = 0; i < 2; i++) {
        reset();
        BuildLog log = { 0 };
        render(pdui_grid_view_builder(&arena, (PduiGridViewStyle){ .cross_count = 2 }, 6,
                   offsets[i], logged_item, &log),
            100.0f, 100.0f);
        render(pdui_list_view_builder(
                   &arena, (PduiListViewStyle){ 0 }, 20.0f, 6, offsets[i], logged_item, &log),
            100.0f, 100.0f);
        CHECK(log.built == 0);
    }
}

// --- section view -----------------------------------------------------------

typedef struct {
    int headers;
    int items;
    int pressed_section;
} SectionLog;

static PduiWidget* sec_header(PduiArena* a, int section, void* userdata) {
    (void)section;
    ((SectionLog*)userdata)->headers++;

    return pdui_text(a, "H", NULL);
}
static void sec_press(void* userdata) {
    ((SectionLog*)userdata)->pressed_section = 1;
}
static PduiWidget* sec_item(PduiArena* a, int section, int index, void* userdata) {
    ((SectionLog*)userdata)->items++;

    return pdui_button(a, section == 1 && index == 0, sec_press, userdata, pdui_text(a, "i", NULL));
}

static const int sec_counts[] = { 3, 0, 200 };
static PduiWidget* make_sections(float offset, int pin, SectionLog* log) {
    reset();
    memset(log, 0, sizeof(*log));
    PduiWidget* v = pdui_section_view(&arena,
        (PduiSectionViewStyle){ .item_extent = 20.0f, .header_extent = 10.0f, .pin_headers = pin },
        sec_counts, 3, offset, sec_header, sec_item, log);
    render(v, 100.0f, 50.0f);

    return v;
}

static void section_view_builds_only_visible_rows(void) {
    SectionLog log;
    PduiWidget* v = make_sections(0.0f, 0, &log);
    CHECK(log.headers == 1 && log.items == 2);
    CHECK(NEAR(pdui_section_view_max_scroll(v), 70.0f + 10.0f + 4010.0f - 50.0f));
    make_sections(1000.0f, 0, &log);
    CHECK(log.headers == 0 && log.items == 3);
}

static void section_view_pins_and_pushes_the_header(void) {
    SectionLog log;
    make_sections(25.0f, 1, &log);
    CHECK(log.headers == 2); // the pinned one, and section 1's at the bottom
    CHECK(strcmp(drawn[drawn_count - 1].text, "H") == 0 && drawn[drawn_count - 1].y == 0);
    make_sections(65.0f, 1, &log); // 5 px of section 0 left: its header slides out
    CHECK(drawn[drawn_count - 1].y == -5);
}

static void section_view_reveals_items_clear_of_the_pinned_header(void) {
    SectionLog log;
    PduiWidget* v = make_sections(1000.0f, 1, &log);
    float offset = pdui_section_view_reveal_offset(v, 2, 10); // row top is at 80 + 10 + 200
    CHECK(NEAR(offset, 280.0f));
    CHECK(NEAR(pdui_section_view_reveal_offset(v, 0, 0), 0.0f));
    CHECK(NEAR(pdui_section_view_reveal_offset(v, 99, 0), 1000.0f)); // out of range: unchanged
}

static void section_view_dispatches_presses(void) {
    static const int counts[] = { 1, 1 };
    SectionLog log = { 0 };
    reset();
    PduiWidget* v = pdui_section_view(&arena, (PduiSectionViewStyle){ .item_extent = 20.0f },
        counts, 2, 0.0f, NULL, sec_item, &log);
    render(v, 100.0f, 100.0f);
    CHECK(pdui_dispatch_press(v, kButtonA) == 1);
    CHECK(log.pressed_section == 1);
}

// --- layout -----------------------------------------------------------------

static void flex_shares_out_what_fixed_children_leave(void) {
    reset();
    PduiWidget* row = pdui_row(&arena, (PduiFlexStyle){ .spacing = 10.0f },
        PDUI_CHILDREN(pdui_text(&arena, "ab", NULL), NULL,
            pdui_expanded(&arena, 1, pdui_text(&arena, "c", NULL)),
            pdui_expanded(&arena, 2, pdui_text(&arena, "d", NULL)), pdui_text(&arena, "e", NULL)));
    // 200 - 16 - 8 - 3 gaps leaves 146: shares of 48.67 and 97.33.
    CHECK(NEAR(render(row, 200.0f, 50.0f).width, 200.0f));
    CHECK(drawn_at("c", 26, 0));
    CHECK(drawn_at("d", 84, 0));
    CHECK(drawn_at("e", 192, 0));
}

static void a_full_arena_never_crashes(void) {
    for (size_t capacity = 8; capacity < 8192; capacity += 8) {
        static const int counts[] = { 2, 3 };
        BuildLog log = { 0 };
        SectionLog sections = { 0 };
        PduiListViewStyle list = { 0 };
        static const char* const tabs[] = { "a", "b" };
        void* buffer = malloc(capacity); // exact, so ASan sees any overrun
        pdui_arena_init(&arena, buffer, capacity);
        PduiWidget* root = pdui_overlay(&arena,
            pdui_column(&arena, (PduiFlexStyle){ 0 },
                PDUI_CHILDREN(pdui_tab_bar(&arena, tabs, 2, 0, NULL, NULL),
                    pdui_checkbox(&arena, 1, 1, NULL, NULL, pdui_text(&arena, "c", NULL)),
                    pdui_expanded(&arena, 1,
                        pdui_list_view_builder(&arena, list, 20.0f, 50, 0.0f, logged_item, &log)),
                    pdui_expanded(&arena, 1,
                        pdui_section_view(&arena,
                            (PduiSectionViewStyle){ .item_extent = 20.0f, .header_extent = 10.0f },
                            counts, 2, 0.0f, sec_header, sec_item, &sections)))),
            pdui_center(&arena, pdui_text(&arena, pdui_arena_printf(&arena, "%d", 5), NULL)),
            PDUI_ALIGNMENT_CENTER, kColorBlack, 1);
        pdui_focus_apply(root, 0);
        pdui_render_frame(root, &api);
        pdui_focus_move(root, 0, kButtonDown);
        pdui_dispatch_press(root, kButtonA);
        free(buffer);
    }
}

static uint8_t system_font_bytes;
static LCDFont* fake_load_font(const char* path, const char** err) {
    (void)err;

    return strstr(path, "Asheville-Sans-14-Light") ? (LCDFont*)&system_font_bytes : NULL;
}

// The device measures a NULL font as 0 px tall, so pdui never passes one.
static void text_without_a_font_uses_the_system_font(void) {
    reset();
    render(pdui_text(&arena, "a", NULL), 50.0f, 20.0f);
    CHECK(font == (LCDFont*)&system_font_bytes);
}

static void null_text_style_keeps_the_outer_font(void) {
    reset();
    LCDFont* outer = (LCDFont*)memory;
    render(pdui_default_text_style(
               &arena, outer, pdui_default_text_style(&arena, NULL, pdui_text(&arena, "a", NULL))),
        50.0f, 20.0f);
    CHECK(font == outer);
}

// The strips between the corners once sat 1 px off, which clipped the border.
static void nine_patch_edges_line_up_at_fractional_positions(void) {
    misaligned = 0;
    for (int i = 0; i < 40; i++) {
        reset();
        PduiWidget* patch = pdui_nine_patch(&arena, (LCDBitmap*)memory, pdui_edge_insets_all(5.0f),
            pdui_sized_box(&arena, 50.0f + (float)i * 0.3f, 40.0f + (float)i * 0.7f, NULL));
        render(pdui_padding_all(&arena, 10.0f + (float)i * 0.37f, patch), 300.0f, 200.0f);
    }
    CHECK(misaligned == 0);
}

// --- rounding, sizing and memory ---------------------------------------------

static void rows_keep_their_distance_while_scrolling(void) {
    reset();
    PduiWidget* rows[2];
    for (int i = 0; i < 2; i++)
        rows[i] = pdui_sized_box(&arena, 50.0f, 20.0f, pdui_text(&arena, i ? "b" : "a", NULL));
    render(pdui_list_view(&arena, (PduiListViewStyle){ 0 }, 3.5f, rows, 2), 50.0f, 30.0f);
    CHECK(drawn_at("a", 0, -4));
    CHECK(drawn_at("b", 0, 16));
}

static void text_stays_put_inside_a_scrolling_row(void) {
    int gap = 0;
    for (int step = 0; step < 8; step++) {
        reset();
        PduiWidget* label = pdui_align(&arena, PDUI_ALIGNMENT_CENTER, pdui_text(&arena, "a", NULL));
        PduiWidget* row = pdui_stack(&arena, PDUI_ALIGNMENT_TOP_LEFT,
            PDUI_CHILDREN(
                pdui_text(&arena, "top", NULL), pdui_sized_box(&arena, 50.0f, 21.0f, label)));
        render(pdui_list_view(&arena, (PduiListViewStyle){ 0 }, (float)step * 0.25f, &row, 1),
            50.0f, 20.0f);
        int now = drawn[1].y - drawn[0].y;

        if (step == 0)
            gap = now;
        CHECK(drawn_count == 2 && now == gap);
    }
}

static void flex_shares_leave_no_gaps_or_overlaps(void) {
    for (int count = 3; count <= 9; count++) {
        reset();
        memset(filled, 0, sizeof(filled));
        PduiWidget* boxes[9];
        for (int i = 0; i < count; i++)
            boxes[i] = pdui_expanded(&arena, 1,
                pdui_colored_box(
                    &arena, kColorBlack, pdui_sized_box(&arena, PDUI_UNSET, 9.0f, NULL)));
        render(pdui_row(&arena, (PduiFlexStyle){ 0 }, boxes, count), LCD_COLUMNS, 20.0f);
        for (int x = 0; x < LCD_COLUMNS; x++)
            CHECK(filled[x] == 1);
    }
}

static void aspect_ratio_uses_the_height_when_the_width_is_unbounded(void) {
    reset();
    PduiSize size = pdui_layout(pdui_aspect_ratio(&arena, 2.0f, NULL),
        (PduiConstraints){ 0.0f, PDUI_INFINITY, 0.0f, 30.0f });
    CHECK(NEAR(size.width, 60.0f) && NEAR(size.height, 30.0f));
}

static void paragraph_measures_every_line_when_unbounded(void) {
    reset();
    PduiSize size
        = render(pdui_paragraph(&arena, "aa\nbbb\nc", NULL), PDUI_INFINITY, PDUI_INFINITY);
    CHECK(drawn_count == 3);
    CHECK(NEAR(size.width, 24.0f) && NEAR(size.height, 30.0f));
}

static void arena_aligns_memory_in_any_buffer(void) {
    for (int shift = 0; shift < 8; shift++) {
        pdui_arena_init(&arena, memory + shift, 64);
        CHECK((uintptr_t)pdui_arena_alloc(&arena, 1) % 8 == 0);
        CHECK((uintptr_t)pdui_arena_alloc(&arena, 1) % 8 == 0);
    }
}

// --- painting ---------------------------------------------------------------

static void note_clip(PlaydateAPI* pd, PduiRect bounds, void* userdata) {
    (void)pd, (void)bounds;
    *(PduiRect*)userdata = clip;
}

static void painting_offscreen_keeps_the_clip(void) {
    reset();
    PduiRect after = { 0 };
    PduiRepaintCache cache = { 0 };
    PduiWidget* cached = pdui_repaint_boundary(
        &arena, &cache, 0, pdui_clip_rect(&arena, pdui_sized_box(&arena, 5.0f, 5.0f, NULL)));
    PduiWidget* list = pdui_list_view(&arena, (PduiListViewStyle){ 0 }, 0.0f,
        PDUI_CHILDREN(cached,
            pdui_sized_box(
                &arena, PDUI_UNSET, 100.0f, pdui_custom_paint(&arena, note_clip, &after))));
    render(list, 100.0f, 50.0f);
    pdui_repaint_cache_free(&cache, &api);
    CHECK(NEAR(after.width, 100.0f) && NEAR(after.y, 5.0f) && NEAR(after.height, 45.0f));
}

// --- focus and presses ------------------------------------------------------

static PduiWidget* counting_button(int* presses) {
    return pdui_button(&arena, 1, count_press, presses, pdui_sized_box(&arena, 10.0f, 10.0f, NULL));
}

static void only_reachable_buttons_take_focus_and_presses(void) {
    int hidden = 0;
    int shown = 0;
    for (int kind = 0; kind < 4; kind++) {
        reset();
        PduiWidget* a = counting_button(&hidden);
        PduiWidget* b = counting_button(&shown);
        PduiWidget* root = (kind == 0)
            ? pdui_indexed_stack(&arena, 1, PDUI_ALIGNMENT_TOP_LEFT, PDUI_CHILDREN(a, b))
            : (kind == 1) ? pdui_page_view(&arena, 0.6f, PDUI_CHILDREN(a, b))
            : (kind == 2) ? pdui_overlay(&arena, a, b, PDUI_ALIGNMENT_CENTER, kColorBlack, 0)
                          : pdui_column(&arena, (PduiFlexStyle){ 0 },
                                PDUI_CHILDREN(pdui_visibility(&arena, 0, 1, a), b));
        render(root, 100.0f, 100.0f);
        CHECK(pdui_dispatch_press(root, kButtonA) == 1);
        CHECK(hidden == 0 && shown == 2 * kind + 1);
        CHECK(pdui_focus_apply(root, 0) == 1);
        CHECK(pdui_dispatch_press(root, kButtonA) == 1);
        CHECK(hidden == 0 && shown == 2 * kind + 2);
        pdui_focus_apply(root, 7);
        CHECK(pdui_dispatch_press(root, kButtonA) == 0);
    }
}

static void focus_moves_by_position(void) {
    reset();
    int presses = 0;
    PduiWidget* grid[4];
    for (int i = 0; i < 4; i++)
        grid[i] = counting_button(&presses);
    PduiWidget* root
        = pdui_grid_view(&arena, (PduiGridViewStyle){ .cross_count = 2 }, 0.0f, grid, 4);
    render(root, 100.0f, 100.0f);
    CHECK(pdui_focus_move(root, 0, kButtonRight) == 1);
    CHECK(pdui_focus_move(root, 0, kButtonDown) == 2);
    CHECK(pdui_focus_move(root, 3, kButtonUp) == 1);
    CHECK(pdui_focus_move(root, 3, kButtonLeft) == 2);
    CHECK(pdui_focus_move(root, 0, kButtonLeft) == 0);
    CHECK(pdui_focus_move(root, 9, kButtonRight) == 9);
}

static PduiWidget* build_button(PduiArena* a, PduiConstraints c, void* userdata) {
    (void)c;

    return pdui_button(a, 0, NULL, userdata, pdui_sized_box(a, 10.0f, 10.0f, NULL));
}

static void focus_index_is_the_same_before_and_after_layout(void) {
    reset();
    PduiWidget* root = pdui_column(&arena, (PduiFlexStyle){ 0 },
        PDUI_CHILDREN(pdui_layout_builder(&arena, build_button, NULL),
            build_button(&arena, pdui_constraints_loose(0.0f, 0.0f), NULL),
            build_button(&arena, pdui_constraints_loose(0.0f, 0.0f), NULL)));
    CHECK(pdui_focus_apply(root, 0) == 2);
    render(root, 100.0f, 100.0f);
    CHECK(pdui_focus_apply(root, 0) == 2);
}

// --- keyboard ---------------------------------------------------------------

static void keyboard_types_deletes_and_stops_at_capacity(void) {
    char buffer[4] = "";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    for (int i = 0; i < 3; i++)
        CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED);
    CHECK(strcmp(buffer, "qqq") == 0);
    CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_IDLE);
    CHECK(pdui_keyboard_handle(&kb, kButtonB) == PDUI_KEYBOARD_CHANGED);
    CHECK(strcmp(buffer, "qq") == 0);
}

static void keyboard_bottom_row_moves_one_key_at_a_time(void) {
    char buffer[8] = "ab";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    for (int i = 0; i < 4; i++)
        pdui_keyboard_handle(&kb, kButtonDown); // shift, space, del, ok
    pdui_keyboard_handle(&kb, kButtonRight);
    CHECK(
        pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "ab ") == 0);
    pdui_keyboard_handle(&kb, kButtonRight);
    CHECK(
        pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "ab") == 0);
    pdui_keyboard_handle(&kb, kButtonRight);
    CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_SUBMIT);
    pdui_keyboard_handle(&kb, kButtonLeft);
    CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "a") == 0);
}

static void backspace_removes_a_whole_character(void) {
    char buffer[8] = "a\xC3\xA9";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    pdui_keyboard_handle(&kb, kButtonB);
    CHECK(strcmp(buffer, "a") == 0);
}

static void text_field_shows_the_cursor_of_a_long_text(void) {
    reset();
    char buffer[32] = "abcdefghij";
    PduiTextFieldState field;
    pdui_text_field_init(&field, buffer, sizeof(buffer));
    field.editing = 1;
    render(pdui_text_field(&arena, &field, NULL, 1, NULL), 48.0f, 40.0f); // 5 characters fit
    CHECK(drawn_count == 1 && strcmp(drawn[0].text, "ghij_") == 0);
}

// --- crank, blink, easing ---------------------------------------------------

static void empty_text_field_keeps_its_height_when_opened(void) {
    reset();
    char buffer[8] = "";
    PduiTextFieldState field;
    pdui_text_field_init(&field, buffer, sizeof(buffer));
    PduiSize closed = render(pdui_text_field(&arena, &field, NULL, 1, NULL), 80.0f, 40.0f);
    field.editing = 1;
    PduiSize open = render(pdui_text_field(&arena, &field, NULL, 1, NULL), 80.0f, 40.0f);
    CHECK(NEAR(closed.height, open.height));
}

static void crank_ticks_accumulate_both_ways(void) {
    PduiCrankTicks t = { 0 };
    CHECK(pdui_crank_ticks(&t, 20.0f, 12) == 0);
    CHECK(pdui_crank_ticks(&t, 20.0f, 12) == 1);
    CHECK(pdui_crank_ticks(&t, -45.0f, 12) == -1);
    CHECK(pdui_crank_ticks(&t, 95.0f, 12) == 3);
    CHECK(pdui_crank_ticks(&t, 95.0f, 0) == 0);
}

static void blink_holds_steady_when_flashing_is_reduced(void) {
    reduce_flashing = 0;
    CHECK(pdui_blink_on(0.2f, 0.5f, 0.5f) && !pdui_blink_on(0.7f, 0.5f, 0.5f));
    reduce_flashing = 1;
    CHECK(pdui_blink_on(0.7f, 0.5f, 0.5f));
    reduce_flashing = 0;
}

static void easing_curves_start_at_0_and_end_at_1(void) {
    const PduiEaseFn fns[] = { pdui_ease_in_quad, pdui_ease_in_cubic, pdui_ease_in_quart,
        pdui_ease_in_quint, pdui_ease_in_sine, pdui_ease_in_expo, pdui_ease_in_circ,
        pdui_ease_in_back, pdui_ease_in_elastic, pdui_ease_in_bounce, pdui_ease_out_bounce };
    for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
        CHECK(NEAR(fns[i](0.0f), 0.0f) && NEAR(fns[i](1.0f), 1.0f));
        CHECK(NEAR(pdui_ease_out(fns[i], 0.0f), 0.0f) && NEAR(pdui_ease_out(fns[i], 1.0f), 1.0f));
        CHECK(NEAR(pdui_ease_in_out(fns[i], 0.5f), 0.5f));
        CHECK(NEAR(pdui_ease_out_in(fns[i], 0.4999f), 0.5f));
    }
}

// --- QR ---------------------------------------------------------------------

static void qr_codes_are_the_ones_a_decoder_read(void) {
    static PduiQrCode qr;
    static char text[PDUI_QR_MAX_TEXT + 2];
    uint32_t hash = 2166136261u;
    const int limits[10] = { 17, 32, 53, 78, 106, 134, 154, 192, 230, 271 };
    for (int v = 0; v < 10; v++) {
        memset(text, 'x', sizeof(text));
        text[limits[v]] = '\0';
        CHECK(pdui_qr_encode(&qr, text) == 1 && qr.size == 21 + 4 * v);
        for (size_t i = 0; i < sizeof(qr.modules); i++)
            hash = (hash ^ qr.modules[i]) * 16777619u;
    }
    // A real decoder read these ten codes back. If this fails after a change to
    // the encoder, scan them again: scripts/test.sh "some text" prints a PBM.
    CHECK(hash == 2011034183u);
    memset(text, 'x', sizeof(text));
    text[PDUI_QR_MAX_TEXT + 1] = '\0';
    CHECK(pdui_qr_encode(&qr, text) == 0 && qr.size == 0);
}

// --- canvas and numbers -----------------------------------------------------

static void sketch_moves_and_turns(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_no_stroke(c);
    pdui_canvas_translate(c, 50.0f, 40.0f);
    pdui_canvas_circle(c, 0.0f, 0.0f, 20.0f);
    CHECK(last_box.x == 50.0f && last_box.y == 40.0f); // the widget is at 10, 10
    CHECK(last_box.width == 20.0f && last_box.height == 20.0f);

    pdui_canvas_push(c);
    pdui_canvas_rotate(c, 90.0f);
    pdui_canvas_rect(c, 10.0f, 0.0f, 5.0f, 5.0f); // right turns into down
    CHECK(first_point[0] == 60 && first_point[1] == 60);
    pdui_canvas_scale(c, 2.0f, 1.0f); // along the turned axis
    pdui_canvas_rect(c, 10.0f, 0.0f, 5.0f, 5.0f);
    CHECK(first_point[0] == 60 && first_point[1] == 70);
    pdui_canvas_pop(c);

    pdui_canvas_arc(c, 0.0f, 0.0f, 20.0f, 20.0f, -90.0f, 0.0f); // the top right quarter
    CHECK(NEAR(last_angles[0], 0.0f) && NEAR(last_angles[1], 90.0f));

    int before = shapes;
    pdui_canvas_arc(c, 0.0f, 0.0f, 20.0f, 20.0f, 30.0f, 30.0f);
    pdui_canvas_no_fill(c);
    pdui_canvas_circle(c, 0.0f, 0.0f, 20.0f);
    CHECK(shapes == before);
}
static void canvas_follows_its_transform(void) {
    reset();
    render(pdui_padding_all(&arena, 10.0f, pdui_canvas(&arena, sketch_moves_and_turns, NULL)),
        200.0f, 200.0f);
    CHECK(shapes == 4);
}

static void sketch_nests_too_deep(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_pop(c); // one too many
    for (int i = 0; i < PDUI_CANVAS_STACK + 5; i++) {
        pdui_canvas_push(c);

        if (i == 0)
            pdui_canvas_translate(c, 30.0f, 0.0f);
    }
    for (int i = 0; i < PDUI_CANVAS_STACK + 5; i++)
        pdui_canvas_pop(c);
    pdui_canvas_circle(c, 5.0f, 5.0f, 10.0f);
    CHECK(last_box.x == 0.0f);
    float many[2 * (PDUI_CANVAS_MAX_POINTS + 10)] = { 0 };
    pdui_canvas_polygon(c, many, PDUI_CANVAS_MAX_POINTS + 10);
}
static void canvas_survives_unbalanced_pushes_and_long_polygons(void) {
    reset();
    render(pdui_canvas(&arena, sketch_nests_too_deep, NULL), 200.0f, 200.0f);
}

static void numbers_stay_in_their_ranges(void) {
    CHECK(NEAR(pdui_mapf(2.0f, 0.0f, 10.0f, 0.0f, 100.0f), 20.0f));
    CHECK(NEAR(pdui_mapf(11.0f, 0.0f, 10.0f, 100.0f, 0.0f), -10.0f));
    CHECK(pdui_mapf(5.0f, 3.0f, 3.0f, 7.0f, 9.0f) == 7.0f);
    CHECK(NEAR(pdui_ping_pongf(12.0f, 10.0f), 8.0f) && NEAR(pdui_ping_pongf(-3.0f, 10.0f), 3.0f));
    CHECK(pdui_ping_pongf(5.0f, 0.0f) == 0.0f);

    PduiRandom one = { 42 }, same = { 42 };
    float sum = 0.0f;
    for (int i = 0; i < 10000; i++) {
        float value = pdui_randomf(&one, -2.0f, 6.0f);
        CHECK(value >= -2.0f && value < 6.0f && value == pdui_randomf(&same, -2.0f, 6.0f));
        CHECK(pdui_randomf(&one, 1.0f, 1.0000001f) == 1.0f); // rounds up to max
        pdui_randomf(&same, 0.0f, 1.0f);
        sum += value;
    }
    CHECK(fabsf(sum / 10000.0f - 2.0f) < 0.1f);

    float low = 1.0f, high = 0.0f, last = pdui_noise2f(-20.0f, 3.3f);
    for (float x = -20.0f; x < 20.0f; x += 0.01f) {
        float value = pdui_noise2f(x, 3.3f);
        CHECK(fabsf(value - last) < 0.03f);
        last = value;
        low = fminf(low, value);
        high = fmaxf(high, value);
    }
    CHECK(low >= 0.0f && high <= 1.0f && high - low > 0.5f);
}

// --- sound ------------------------------------------------------------------

static uint32_t sound_time;
static uint32_t fake_sound_time(void) {
    return sound_time;
}

static void notes_scales_and_chords_follow_music_theory(void) {
    CHECK(pdui_note("C4") == 60 && pdui_note("A4") == 69 && pdui_note("C-1") == 0);
    CHECK(pdui_note("F#3") == 54 && pdui_note("Gb3") == 54 && pdui_note("Cb4") == 59);
    CHECK(pdui_note("G9") == 127 && pdui_note("G#9") == -1 && pdui_note("Cb-1") == -1);
    const char* bad[] = { "", "C", "H4", "c4", "C#", "C44", "C4 ", "C-", "4" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        CHECK(pdui_note(bad[i]) == -1);
    CHECK(pdui_note(NULL) == -1);

    CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, 2) == 64);
    for (int scale = PDUI_SCALE_MAJOR; scale <= PDUI_SCALE_CHROMATIC; scale++) {
        CHECK(pdui_scale_note(60, (PduiScale)scale, 0) == 60);
        for (int degree = -30; degree < 30; degree++) // always climbs
            CHECK(pdui_scale_note(60, (PduiScale)scale, degree)
                < pdui_scale_note(60, (PduiScale)scale, degree + 1));
    }
    CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, 7) == 72);
    CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, -1) == 59);
    CHECK(pdui_scale_note(60, PDUI_SCALE_MINOR_PENTATONIC, -5) == 48);

    int notes[PDUI_CHORD_MAX];
    CHECK(pdui_chord_notes(notes, 57, PDUI_CHORD_MINOR7) == 4);
    CHECK(notes[0] == 57 && notes[1] == 60 && notes[2] == 64 && notes[3] == 67);
}

static void metronome_beats_are_even_whatever_the_frame_rate(void) {
    PduiMetronome m = { .bpm = 120.0f };
    uint32_t when = 0, last = 0;
    int beats = 0;
    srand(2);
    sound_time = UINT32_MAX - 100000u; // the clock wraps on the way
    for (int frame = 0; frame < 2000; frame++) {
        while (pdui_metronome_next(&m, &when)) {
            if (beats++ > 0)
                CHECK(when - last == 22050u);
            CHECK((int32_t)(when - sound_time) >= 0);
            last = when;
        }
        sound_time += (uint32_t)(rand() % 3000);
    }
    CHECK(beats > 100);

    sound_time += 10u * 44100u; // a pause does not replay the missed beats
    beats = 0;
    while (pdui_metronome_next(&m, &when))
        beats++;
    CHECK(beats == 1 && when == sound_time);
    m.bpm = 0.0f;
    CHECK(!pdui_metronome_next(&m, &when));
}

// --- async ------------------------------------------------------------------

// A fake server: hands `server_body` over in the given pieces.
static struct {
    enum accessReply reply;
    AccessRequestCallback* answer;
    void* answer_userdata;
    int open, live; // requests sent, and connections not yet released
    void* userdata;
    HTTPConnectionCallback *on_data, *on_complete, *on_closed;
    const char* body;
    size_t arrived, taken;
    int status, total;
    int stalled; // bytes are announced, but reading gives none yet
    PDNetErr error;
} web;
static int blocks; // allocated and not freed

static void* fake_realloc(void* memory, size_t size) {
    if (memory == NULL && size == 0)
        return NULL;

    if (size == 0) {
        free(memory);
        blocks--;
        return NULL;
    }
    blocks += (memory == NULL);

    return realloc(memory, size);
}
static enum accessReply fake_access(const char* server, int port, bool ssl, const char* purpose,
    AccessRequestCallback* answer, void* userdata) {
    (void)server, (void)purpose;
    CHECK(port == 443 && ssl);
    web.answer = answer;
    web.answer_userdata = userdata;

    return web.reply;
}
static enum accessReply fake_mic_access(
    const char* purpose, AccessRequestCallback* answer, void* userdata) {
    return fake_access(NULL, 443, true, purpose, answer, userdata);
}
static HTTPConnection* fake_connection(const char* server, int port, bool ssl) {
    (void)server, (void)port, (void)ssl;
    web.live++;

    return (HTTPConnection*)&web;
}
static void fake_release(HTTPConnection* c) {
    (void)c;
    web.live--;
}
static void fake_set_userdata(HTTPConnection* c, void* userdata) {
    (void)c;
    web.userdata = userdata;
}
static void* fake_get_userdata(HTTPConnection* c) {
    (void)c;

    return web.userdata;
}
static void fake_timeout(HTTPConnection* c, int ms) {
    (void)c, (void)ms;
}
static void fake_on_data(HTTPConnection* c, HTTPConnectionCallback* fn) {
    (void)c;
    web.on_data = fn;
}
static void fake_on_complete(HTTPConnection* c, HTTPConnectionCallback* fn) {
    (void)c;
    web.on_complete = fn;
}
static void fake_on_closed(HTTPConnection* c, HTTPConnectionCallback* fn) {
    (void)c;
    web.on_closed = fn;
}
static PDNetErr fake_get(HTTPConnection* c, const char* path, const char* headers, size_t n) {
    (void)c, (void)path, (void)headers, (void)n;
    web.open++;

    return NET_OK;
}
static PDNetErr fake_error(HTTPConnection* c) {
    (void)c;

    return web.error;
}
static void fake_progress(HTTPConnection* c, int* read, int* total) {
    (void)c;
    *read = (int)web.taken;
    *total = web.total;
}
static int fake_status(HTTPConnection* c) {
    (void)c;

    return web.status;
}
static size_t fake_available(HTTPConnection* c) {
    (void)c;

    return web.arrived - web.taken;
}
static int fake_read(HTTPConnection* c, void* buffer, unsigned int size) {
    (void)c;
    unsigned int n = web.stalled ? 0 : (size > 3) ? 3 : size; // a short read
    memcpy(buffer, web.body + web.taken, n);
    web.taken += n;

    return (int)n;
}
static void fake_close(HTTPConnection* c) { // calls back at once, the worst case
    if (web.on_closed != NULL)
        web.on_closed(c);
}

static void serve(const char* body, int status, PDNetErr error) {
    web.body = body;
    web.arrived = web.taken = 0;
    web.status = status;
    web.total = (int)strlen(body);
    web.error = error;
    web.reply = kAccessAllow;
}
static void arrive(size_t bytes) {
    web.arrived += bytes;
    web.on_data((HTTPConnection*)&web);
}
static void complete(void) {
    web.on_complete((HTTPConnection*)&web);
}

static PduiWidget* build_state(PduiArena* a, const PduiSnapshot* s, void* userdata) {
    (void)userdata;
    static const char* const names[] = { "waiting", "data", "error" };

    return pdui_text(a, names[s->state], font);
}

static void async_builder_shows_the_latest_snapshot(void) {
    static const char* const expected[] = { "waiting", "data", "data", "error" };
    PduiSnapshot s = { 0 };
    for (int i = 0; i < 4; i++) {
        if (i == 1 || i == 2)
            pdui_snapshot_set(&s, &failures);

        if (i == 3)
            pdui_snapshot_fail(&s, "broken");
        reset();
        render(pdui_async_builder(&arena, &s, build_state, NULL), 200, 200);
        CHECK(drawn_at(expected[i], 0, 0));
    }
    CHECK(s.data == &failures); // still there to show next to the error
    reset();
    render(pdui_async_builder(&arena, NULL, build_state, NULL), 200, 200);
    CHECK(drawn_at("waiting", 0, 0));
    CHECK(pdui_async_builder(&arena, &s, NULL, NULL) == NULL);
}

static void permissions_follow_the_answer(void) {
    PduiPermission p = PDUI_PERMISSION_UNKNOWN;
    web.reply = kAccessAsk;
    pdui_request_microphone(&p, "why");
    CHECK(p == PDUI_PERMISSION_ASKING);
    web.answer(false, web.answer_userdata);
    CHECK(p == PDUI_PERMISSION_DENIED);
    web.reply = kAccessAllow; // answered before
    pdui_request_network(&p, "example.com", "why");
    CHECK(p == PDUI_PERMISSION_GRANTED);
}

static void fetch_collects_a_response_in_pieces(void) {
    PduiFetch f = { 0 };
    serve("hello, world", 200, NET_OK);
    pdui_fetch(&f, "example.com", "/");
    CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    arrive(5);
    CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    web.arrived = 12; // the rest only shows up with the last callback
    complete();
    complete();
    CHECK(f.snapshot.state == PDUI_ASYNC_DATA && f.size == 12);
    CHECK(strcmp(f.snapshot.data, "hello, world") == 0);

    serve("", 204, NET_OK); // the old data stays until the new data is here
    pdui_fetch(&f, "example.com", "/");
    CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    CHECK(strcmp(f.snapshot.data, "hello, world") == 0);
    complete();
    CHECK(f.snapshot.state == PDUI_ASYNC_DATA && strcmp(f.snapshot.data, "") == 0);

    serve("abcdef", 200, NET_CONNECTION_CLOSED); // no length: closing is the end
    web.total = 0;
    pdui_fetch(&f, "example.com", "/");
    web.stalled = 1;
    arrive(6);
    CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    web.stalled = 0;
    web.on_closed((HTTPConnection*)&web);
    CHECK(f.snapshot.state == PDUI_ASYNC_DATA && strcmp(f.snapshot.data, "abcdef") == 0);
    pdui_fetch_free(&f);
    CHECK(f.snapshot.data == NULL && blocks == 0 && web.live == 0);
}

static void fetch_reports_what_went_wrong(void) {
    static const struct {
        const char* body;
        int status;
        PDNetErr error;
        size_t arrives;
        const char* message;
    } cases[] = {
        { "gone", 404, NET_OK, 4, "HTTP 404" },
        { "", 0, NET_NOT_CONNECTED_TO_AP, 0, "No Wi-Fi" },
        { "half of it", 200, NET_READ_TIMEOUT, 4, "Network error -8" },
        { "more than sixteen bytes", 200, NET_OK, 23, "Response too large" },
    };
    PduiFetch f = { .max_size = 16 };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        serve(cases[i].body, cases[i].status, cases[i].error);
        pdui_fetch(&f, "example.com", "/");
        arrive(cases[i].arrives);
        complete();
        CHECK(f.snapshot.state == PDUI_ASYNC_ERROR);
        CHECK(f.snapshot.error != NULL && strcmp(f.snapshot.error, cases[i].message) == 0);
    }
    pdui_fetch_free(&f);
    CHECK(blocks == 0 && web.live == 0);
}

static void fetch_waits_for_permission(void) {
    PduiFetch f = { 0 };
    serve("x", 200, NET_OK);
    web.reply = kAccessAsk;
    web.open = 0;
    pdui_fetch(&f, "example.com", "/");
    CHECK(web.open == 0 && f.snapshot.state == PDUI_ASYNC_WAITING);
    pdui_fetch_free(&f); // the player answers after the game gave up
    web.answer(true, web.answer_userdata);
    CHECK(web.open == 0);

    pdui_fetch(&f, "example.com", "/");
    web.answer(true, web.answer_userdata);
    web.answer(true, web.answer_userdata);
    CHECK(web.open == 1);
    pdui_fetch(&f, "example.com", "/");
    web.answer(false, web.answer_userdata);
    CHECK(f.snapshot.state == PDUI_ASYNC_ERROR);
    CHECK(strcmp(f.snapshot.error, "Permission denied") == 0);
    pdui_fetch_free(&f);
    CHECK(blocks == 0 && web.live == 0);
}

int main(int argc, char** argv) {
    if (argc == 2) { // dump a code as a PBM, to check with a real decoder
        static PduiQrCode qr;

        if (!pdui_qr_encode(&qr, argv[1]))
            return 1;
        printf("P1\n%d %d\n", qr.size, qr.size);
        for (int i = 0; i < qr.size * qr.size; i++)
            printf("%d%c", (qr.modules[i >> 3] >> (i & 7)) & 1, (i + 1) % qr.size ? ' ' : '\n');
        return 0;
    }
    gfx.getTextWidth = fake_width;
    gfx.getFontHeight = fake_height;
    gfx.drawText = fake_draw;
    gfx.setFont = fake_font;
    gfx.loadFont = fake_load_font;
    gfx.setTextTracking = fake_set_tracking;
    gfx.getTextTracking = fake_get_tracking;
    gfx.setClipRect = fake_clip;
    gfx.clearClipRect = fake_clear_clip;
    gfx.fillRect = fake_rect;
    gfx.drawRect = fake_rect;
    gfx.drawRoundRect = fake_round_rect;
    gfx.newBitmap = fake_new_bitmap;
    gfx.freeBitmap = fake_free_bitmap;
    gfx.drawBitmap = fake_draw_bitmap;
    gfx.drawScaledBitmap = fake_draw_scaled;
    gfx.getBitmapData = fake_bitmap_data;
    gfx.pushContext = fake_push;
    gfx.popContext = fake_pop;
    gfx.fillPolygon = fake_polygon;
    gfx.fillEllipse = fake_fill_ellipse;
    gfx.drawEllipse = fake_ellipse;
    gfx.drawLine = fake_line;
    gfx.setLineCapStyle = fake_line_cap;
    sys.getReduceFlashing = fake_reduce;
    api.graphics = &gfx;
    api.system = &sys;
    static struct playdate_sound sound;
    sound.getCurrentTime = fake_sound_time;
    sound.requestMicAccess = fake_mic_access;
    api.sound = &sound;
    sys.realloc = fake_realloc;
    static const struct playdate_http http = {
        .requestAccess = fake_access,
        .newConnection = fake_connection,
        .release = fake_release,
        .setUserdata = fake_set_userdata,
        .getUserdata = fake_get_userdata,
        .setConnectTimeout = fake_timeout,
        .setResponseCallback = fake_on_data,
        .setRequestCompleteCallback = fake_on_complete,
        .setConnectionClosedCallback = fake_on_closed,
        .get = fake_get,
        .getError = fake_error,
        .getProgress = fake_progress,
        .getResponseStatus = fake_status,
        .getBytesAvailable = fake_available,
        .read = fake_read,
        .close = fake_close,
    };
    static const struct playdate_network network = { .http = &http };
    api.network = &network;
    pdui_init(&api);

    paragraph_wraps_at_words();
    paragraph_breaks_a_word_wider_than_the_line();
    paragraph_slices_utf8_by_codepoint();
    paragraph_paints_the_lines_it_measured();
    styled_text_aligns_tracks_and_leads();
    horizontal_grid_fills_down_then_right();
    grid_builder_builds_only_visible_cells();
    builders_build_nothing_outside_the_content();
    section_view_builds_only_visible_rows();
    section_view_pins_and_pushes_the_header();
    section_view_reveals_items_clear_of_the_pinned_header();
    section_view_dispatches_presses();
    flex_shares_out_what_fixed_children_leave();
    a_full_arena_never_crashes();
    null_text_style_keeps_the_outer_font();
    text_without_a_font_uses_the_system_font();
    nine_patch_edges_line_up_at_fractional_positions();
    rows_keep_their_distance_while_scrolling();
    text_stays_put_inside_a_scrolling_row();
    flex_shares_leave_no_gaps_or_overlaps();
    aspect_ratio_uses_the_height_when_the_width_is_unbounded();
    paragraph_measures_every_line_when_unbounded();
    arena_aligns_memory_in_any_buffer();
    painting_offscreen_keeps_the_clip();
    only_reachable_buttons_take_focus_and_presses();
    focus_moves_by_position();
    focus_index_is_the_same_before_and_after_layout();
    keyboard_types_deletes_and_stops_at_capacity();
    keyboard_bottom_row_moves_one_key_at_a_time();
    backspace_removes_a_whole_character();
    text_field_shows_the_cursor_of_a_long_text();
    empty_text_field_keeps_its_height_when_opened();
    crank_ticks_accumulate_both_ways();
    blink_holds_steady_when_flashing_is_reduced();
    easing_curves_start_at_0_and_end_at_1();
    qr_codes_are_the_ones_a_decoder_read();
    canvas_follows_its_transform();
    canvas_survives_unbalanced_pushes_and_long_polygons();
    numbers_stay_in_their_ranges();
    notes_scales_and_chords_follow_music_theory();
    metronome_beats_are_even_whatever_the_frame_rate();
    async_builder_shows_the_latest_snapshot();
    permissions_follow_the_answer();
    fetch_collects_a_response_in_pieces();
    fetch_reports_what_went_wrong();
    fetch_waits_for_permission();

    if (failures == 0)
        printf("all tests passed\n");
    else
        printf("%d check(s) failed\n", failures);

    return failures != 0;
}
