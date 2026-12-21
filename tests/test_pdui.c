// Tests pdui on the fake Playdate of pdui_test, where each character is
// 8 x 10 px. Run: scripts/test.sh [part of a test's name]

#include "pdui_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define sound_time pdui_fake.sound_time
#define NEAR(a, b) (fabsf((a) - (b)) < 0.01f)
#define arena pdui_test_arena
#define drawn pdui_fake.drawn
#define drawn_count pdui_fake.drawn_count

static int drawn_at(const char* text, int x, int y) {
    for (int i = 0; i < drawn_count; i++) {
        if (strcmp(drawn[i].text, text) == 0)
            return drawn[i].x == x && drawn[i].y == y;
    }

    return 0;
}

static void count_press(void* userdata) {
    (*(int*)userdata)++;
}

// --- recorders for what a few tests look at -------------------------------------

static PduiRect clip;
static PduiRect clip_outside; // of the bitmap being drawn into
static void record_clip(int x, int y, int w, int h) {
    clip = (PduiRect){ (float)x, (float)y, (float)w, (float)h };
}
static void record_clear_clip(void) {
    clip = (PduiRect){ 0.0f, 0.0f, LCD_COLUMNS, LCD_ROWS };
}
static void record_push(LCDBitmap* b) { // one level is enough here
    (void)b;
    clip_outside = clip;
    record_clear_clip();
}
static void record_pop(void) {
    clip = clip_outside;
}
static void record_clips(void) {
    pdui_fake.graphics.setClipRect = record_clip;
    pdui_fake.graphics.clearClipRect = record_clear_clip;
    pdui_fake.graphics.pushContext = record_push;
    pdui_fake.graphics.popContext = record_pop;
    record_clear_clip();
}

#define PATCH 16 // px per side
static int misaligned; // nine-patch pieces whose unscaled edge is off the box's edge
static int off_edge(float at, float start, float extent) {
    return at != start && at + PATCH != start + extent;
}
static void record_scaled(LCDBitmap* b, int x, int y, float sx, float sy) {
    (void)b;
    misaligned += (sx == 1.0f && off_edge((float)x, clip.x, clip.width))
        || (sy == 1.0f && off_edge((float)y, clip.y, clip.height));
}

static int filled[LCD_COLUMNS]; // rectangles covering each column
static void record_rect(int x, int y, int w, int h, LCDColor c) {
    (void)y, (void)h, (void)c;
    for (int i = (x > 0) ? x : 0; i < x + w && i < LCD_COLUMNS; i++)
        filled[i]++;
}

static int shapes; // drawn on the canvas
static int first_point[2]; // of the last polygon
static PduiRect last_box;
static float last_angles[2];
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static void record_polygon(int n, int* xy, LCDColor c, LCDPolygonFillRule rule) {
    (void)n, (void)c, (void)rule;
    shapes++;
    first_point[0] = xy[0];
    first_point[1] = xy[1];
}
static void record_ellipse(int x, int y, int w, int h, float from, float to, LCDColor c) {
    (void)c;
    shapes++;
    last_box = (PduiRect){ (float)x, (float)y, (float)w, (float)h };
    last_angles[0] = from;
    last_angles[1] = to;
}
static void record_shapes(void) {
    pdui_fake.graphics.fillPolygon = record_polygon;
    pdui_fake.graphics.fillEllipse = record_ellipse;
    shapes = 0;
}

// --- text -------------------------------------------------------------------

PDUI_TEST(paragraph_wraps_at_words) {
    pdui_test_clear();
    PduiSize size = pdui_pump_widget(
        pdui_paragraph(&arena, "aaa bbb ccc", NULL), 60.0f, 200.0f); // 7 characters fit
    PDUI_CHECK(drawn_count == 2);
    PDUI_CHECK(strcmp(drawn[0].text, "aaa bbb") == 0);
    PDUI_CHECK(strcmp(drawn[1].text, "ccc") == 0);
    PDUI_CHECK(NEAR(size.height, 20.0f));
}

PDUI_TEST(paragraph_breaks_a_word_wider_than_the_line) {
    pdui_test_clear();
    PduiSize size = pdui_pump_widget(
        pdui_paragraph(&arena, "a bcdefghijk l", NULL), 40.0f, 200.0f); // 5 characters fit
    PDUI_CHECK(size.width <= 40.0f);
    PDUI_CHECK(drawn_count == 4);
    PDUI_CHECK(strcmp(drawn[1].text, "bcdef") == 0);
    PDUI_CHECK(strcmp(drawn[2].text, "ghijk") == 0);
    PDUI_CHECK(strcmp(drawn[3].text, "l") == 0);
}

PDUI_TEST(paragraph_slices_utf8_by_codepoint) {
    pdui_test_clear();
    pdui_pump_widget(pdui_paragraph(&arena, "\xC3\xA9\xC3\xA9\xC3\xA9 zz", NULL), 32.0f, 200.0f);
    PDUI_CHECK(drawn_count == 2);
    PDUI_CHECK(strcmp(drawn[0].text, "\xC3\xA9\xC3\xA9\xC3\xA9") == 0);
    PDUI_CHECK(strcmp(drawn[1].text, "zz") == 0);
}

// The game places things below a paragraph by its measured height.
PDUI_TEST(paragraph_paints_the_lines_it_measured) {
    srand(1);
    for (int round = 0; round < 3000; round++) {
        char text[41];
        int n = rand() % 40;
        for (int i = 0; i < n; i++)
            text[i] = "ab  c\nd e"[rand() % 9];
        text[n] = '\0';
        pdui_test_clear();
        PduiSize size
            = pdui_pump_widget(pdui_paragraph(&arena, text, NULL), (float)(rand() % 90), 1000.0f);
        int lines = (int)(size.height / 10.0f + 0.5f);

        if (drawn_count != lines && !(n == 0 && lines == 1)) {
            printf("  text \"%s\": measured %d lines, drew %d\n", text, lines, drawn_count);
            PDUI_CHECK(drawn_count == lines);
            return;
        }
    }
}

PDUI_TEST(styled_text_aligns_tracks_and_leads) {
    pdui_test_clear();
    PduiWidget* w = pdui_paragraph_styled(
        &arena, "aaaa bb", NULL, (PduiTextStyle){ .align = kAlignTextRight, .leading = 4 });
    PduiSize size = pdui_pump_widget(w, 50.0f, 200.0f);
    PDUI_CHECK(NEAR(size.width, 50.0f));
    PDUI_CHECK(drawn[0].x == 50 - 32);
    PDUI_CHECK(drawn[1].x == 50 - 16);
    PDUI_CHECK(drawn[1].y == 14);
    PDUI_CHECK(NEAR(size.height, 24.0f));

    pdui_test_clear();
    w = pdui_text_styled(
        &arena, "ab", NULL, (PduiTextStyle){ .align = kAlignTextCenter, .tracking = 2 });
    pdui_pump_widget(w, 100.0f, 200.0f);
    PDUI_CHECK(drawn[0].x == 40);
    PDUI_CHECK(pdui_fake.tracking == 0); // restored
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

PDUI_TEST(horizontal_grid_fills_down_then_right) {
    pdui_test_clear();
    static const char* const labels[5] = { "a", "b", "c", "d", "e" };
    PduiWidget* kids[5];
    for (int i = 0; i < 5; i++)
        kids[i] = pdui_text(&arena, labels[i], NULL);
    PduiWidget* g = pdui_grid_view(&arena,
        (PduiGridViewStyle){ .axis = PDUI_AXIS_HORIZONTAL, .cross_count = 2, .aspect_ratio = 2.0f },
        0.0f, kids, 5);
    pdui_pump_widget(g, 100.0f, 40.0f); // cells are 40x20
    PDUI_CHECK(drawn_at("b", 0, 20));
    PDUI_CHECK(drawn_at("c", 40, 0));
    PDUI_CHECK(NEAR(pdui_grid_view_max_scroll(g), 20.0f));
    PDUI_CHECK(NEAR(pdui_grid_view_reveal_offset(g, 4), 20.0f));
}

PDUI_TEST(grid_builder_builds_only_visible_cells) {
    for (int axis = 0; axis < 2; axis++) {
        pdui_test_clear();
        BuildLog log = { 0 };
        PduiWidget* g = pdui_grid_view_builder(&arena,
            (PduiGridViewStyle){ .axis = (PduiAxis)axis, .cross_count = 4 }, 4000, 1005.0f,
            logged_item, &log);
        pdui_layout(g, pdui_constraints_loose(100.0f, 100.0f)); // 25 px cells
        PDUI_CHECK(log.built == 5 * 4);
        PDUI_CHECK(log.first == 40 * 4);
        PDUI_CHECK(NEAR(pdui_grid_view_builder_max_scroll(g), 25000.0f - 100.0f));
    }
}

PDUI_TEST(builders_build_nothing_outside_the_content) {
    const float offsets[] = { -110.0f, 99999.0f };
    for (int i = 0; i < 2; i++) {
        pdui_test_clear();
        BuildLog log = { 0 };
        pdui_pump_widget(pdui_grid_view_builder(&arena, (PduiGridViewStyle){ .cross_count = 2 }, 6,
                             offsets[i], logged_item, &log),
            100.0f, 100.0f);
        pdui_pump_widget(pdui_list_view_builder(&arena, (PduiListViewStyle){ 0 }, 20.0f, 6,
                             offsets[i], logged_item, &log),
            100.0f, 100.0f);
        PDUI_CHECK(log.built == 0);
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
    pdui_test_clear();
    memset(log, 0, sizeof(*log));
    PduiWidget* v = pdui_section_view(&arena,
        (PduiSectionViewStyle){ .item_extent = 20.0f, .header_extent = 10.0f, .pin_headers = pin },
        sec_counts, 3, offset, sec_header, sec_item, log);
    pdui_pump_widget(v, 100.0f, 50.0f);

    return v;
}

PDUI_TEST(section_view_builds_only_visible_rows) {
    SectionLog log;
    PduiWidget* v = make_sections(0.0f, 0, &log);
    PDUI_CHECK(log.headers == 1 && log.items == 2);
    PDUI_CHECK(NEAR(pdui_section_view_max_scroll(v), 70.0f + 10.0f + 4010.0f - 50.0f));
    make_sections(1000.0f, 0, &log);
    PDUI_CHECK(log.headers == 0 && log.items == 3);
}

PDUI_TEST(section_view_pins_and_pushes_the_header) {
    SectionLog log;
    make_sections(25.0f, 1, &log);
    PDUI_CHECK(log.headers == 2); // the pinned one, and section 1's at the bottom
    PDUI_CHECK(strcmp(drawn[drawn_count - 1].text, "H") == 0 && drawn[drawn_count - 1].y == 0);
    make_sections(65.0f, 1, &log); // 5 px of section 0 left: its header slides out
    PDUI_CHECK(drawn[drawn_count - 1].y == -5);
}

PDUI_TEST(section_view_reveals_items_clear_of_the_pinned_header) {
    SectionLog log;
    PduiWidget* v = make_sections(1000.0f, 1, &log);
    float offset = pdui_section_view_reveal_offset(v, 2, 10); // row top is at 80 + 10 + 200
    PDUI_CHECK(NEAR(offset, 280.0f));
    PDUI_CHECK(NEAR(pdui_section_view_reveal_offset(v, 0, 0), 0.0f));
    PDUI_CHECK(NEAR(pdui_section_view_reveal_offset(v, 99, 0), 1000.0f)); // out of range: unchanged
}

PDUI_TEST(section_view_dispatches_presses) {
    static const int counts[] = { 1, 1 };
    SectionLog log = { 0 };
    pdui_test_clear();
    PduiWidget* v = pdui_section_view(&arena, (PduiSectionViewStyle){ .item_extent = 20.0f },
        counts, 2, 0.0f, NULL, sec_item, &log);
    pdui_pump_widget(v, 100.0f, 100.0f);
    PDUI_CHECK(pdui_dispatch_press(v, kButtonA) == 1);
    PDUI_CHECK(log.pressed_section == 1);
}

// --- layout -----------------------------------------------------------------

PDUI_TEST(flex_shares_out_what_fixed_children_leave) {
    pdui_test_clear();
    PduiWidget* row = pdui_row(&arena, (PduiFlexStyle){ .spacing = 10.0f },
        PDUI_CHILDREN(pdui_text(&arena, "ab", NULL), NULL,
            pdui_expanded(&arena, 1, pdui_text(&arena, "c", NULL)),
            pdui_expanded(&arena, 2, pdui_text(&arena, "d", NULL)), pdui_text(&arena, "e", NULL)));
    // 200 - 16 - 8 - 3 gaps leaves 146: shares of 48.67 and 97.33.
    PDUI_CHECK(NEAR(pdui_pump_widget(row, 200.0f, 50.0f).width, 200.0f));
    PDUI_CHECK(drawn_at("c", 26, 0));
    PDUI_CHECK(drawn_at("d", 84, 0));
    PDUI_CHECK(drawn_at("e", 192, 0));
}

PDUI_TEST(a_full_arena_never_crashes) {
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
        pdui_render_frame(root, &pdui_fake.api);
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
PDUI_TEST(text_without_a_font_uses_the_system_font) {
    pdui_fake.graphics.loadFont = fake_load_font;
    pdui_init(&pdui_fake.api);
    pdui_test_clear();
    pdui_pump_widget(pdui_text(&arena, "a", NULL), 50.0f, 20.0f);
    PDUI_CHECK(pdui_fake.font == (LCDFont*)&system_font_bytes);
}

PDUI_TEST(null_text_style_keeps_the_outer_font) {
    pdui_test_clear();
    LCDFont* outer = (LCDFont*)&system_font_bytes;
    pdui_pump_widget(pdui_default_text_style(&arena, outer,
                         pdui_default_text_style(&arena, NULL, pdui_text(&arena, "a", NULL))),
        50.0f, 20.0f);
    PDUI_CHECK(pdui_fake.font == outer);
}

// The strips between the corners once sat 1 px off, which clipped the border.
PDUI_TEST(nine_patch_edges_line_up_at_fractional_positions) {
    LCDBitmap* image = pdui_fake.graphics.newBitmap(PATCH, PATCH, kColorWhite);
    pdui_fake.graphics.drawScaledBitmap = record_scaled;
    record_clips();
    misaligned = 0;
    for (int i = 0; i < 40; i++) {
        pdui_test_clear();
        PduiWidget* patch = pdui_nine_patch(&arena, image, pdui_edge_insets_all(5.0f),
            pdui_sized_box(&arena, 50.0f + (float)i * 0.3f, 40.0f + (float)i * 0.7f, NULL));
        pdui_pump_widget(pdui_padding_all(&arena, 10.0f + (float)i * 0.37f, patch), 300.0f, 200.0f);
    }
    pdui_fake.graphics.freeBitmap(image);
    PDUI_CHECK(misaligned == 0);
}

// --- rounding, sizing and memory ---------------------------------------------

PDUI_TEST(rows_keep_their_distance_while_scrolling) {
    pdui_test_clear();
    PduiWidget* rows[2];
    for (int i = 0; i < 2; i++)
        rows[i] = pdui_sized_box(&arena, 50.0f, 20.0f, pdui_text(&arena, i ? "b" : "a", NULL));
    pdui_pump_widget(pdui_list_view(&arena, (PduiListViewStyle){ 0 }, 3.5f, rows, 2), 50.0f, 30.0f);
    PDUI_CHECK(drawn_at("a", 0, -4));
    PDUI_CHECK(drawn_at("b", 0, 16));
}

PDUI_TEST(text_stays_put_inside_a_scrolling_row) {
    int gap = 0;
    for (int step = 0; step < 8; step++) {
        pdui_test_clear();
        PduiWidget* label = pdui_align(&arena, PDUI_ALIGNMENT_CENTER, pdui_text(&arena, "a", NULL));
        PduiWidget* row = pdui_stack(&arena, PDUI_ALIGNMENT_TOP_LEFT,
            PDUI_CHILDREN(
                pdui_text(&arena, "top", NULL), pdui_sized_box(&arena, 50.0f, 21.0f, label)));
        pdui_pump_widget(
            pdui_list_view(&arena, (PduiListViewStyle){ 0 }, (float)step * 0.25f, &row, 1), 50.0f,
            20.0f);
        int now = drawn[1].y - drawn[0].y;

        if (step == 0)
            gap = now;
        PDUI_CHECK(drawn_count == 2 && now == gap);
    }
}

PDUI_TEST(flex_shares_leave_no_gaps_or_overlaps) {
    pdui_fake.graphics.fillRect = record_rect;
    for (int count = 3; count <= 9; count++) {
        pdui_test_clear();
        memset(filled, 0, sizeof(filled));
        PduiWidget* boxes[9];
        for (int i = 0; i < count; i++)
            boxes[i] = pdui_expanded(&arena, 1,
                pdui_colored_box(
                    &arena, kColorBlack, pdui_sized_box(&arena, PDUI_UNSET, 9.0f, NULL)));
        pdui_pump_widget(pdui_row(&arena, (PduiFlexStyle){ 0 }, boxes, count), LCD_COLUMNS, 20.0f);
        for (int x = 0; x < LCD_COLUMNS; x++)
            PDUI_CHECK(filled[x] == 1);
    }
}

PDUI_TEST(aspect_ratio_uses_the_height_when_the_width_is_unbounded) {
    pdui_test_clear();
    PduiSize size = pdui_layout(pdui_aspect_ratio(&arena, 2.0f, NULL),
        (PduiConstraints){ 0.0f, PDUI_INFINITY, 0.0f, 30.0f });
    PDUI_CHECK(NEAR(size.width, 60.0f) && NEAR(size.height, 30.0f));
}

PDUI_TEST(paragraph_measures_every_line_when_unbounded) {
    pdui_test_clear();
    PduiSize size = pdui_pump_widget(
        pdui_paragraph(&arena, "aa\nbbb\nc", NULL), PDUI_INFINITY, PDUI_INFINITY);
    PDUI_CHECK(drawn_count == 3);
    PDUI_CHECK(NEAR(size.width, 24.0f) && NEAR(size.height, 30.0f));
}

PDUI_TEST(arena_aligns_memory_in_any_buffer) {
    static uint8_t memory[80];
    for (int shift = 0; shift < 8; shift++) {
        pdui_arena_init(&arena, memory + shift, 64);
        PDUI_CHECK((uintptr_t)pdui_arena_alloc(&arena, 1) % 8 == 0);
        PDUI_CHECK((uintptr_t)pdui_arena_alloc(&arena, 1) % 8 == 0);
    }
}

// --- painting ---------------------------------------------------------------

static void note_clip(PlaydateAPI* pd, PduiRect bounds, void* userdata) {
    (void)pd, (void)bounds;
    *(PduiRect*)userdata = clip;
}

PDUI_TEST(painting_offscreen_keeps_the_clip) {
    record_clips();
    pdui_test_clear();
    PduiRect after = { 0 };
    PduiRepaintCache cache = { 0 };
    PduiWidget* cached = pdui_repaint_boundary(
        &arena, &cache, 0, pdui_clip_rect(&arena, pdui_sized_box(&arena, 5.0f, 5.0f, NULL)));
    PduiWidget* list = pdui_list_view(&arena, (PduiListViewStyle){ 0 }, 0.0f,
        PDUI_CHILDREN(cached,
            pdui_sized_box(
                &arena, PDUI_UNSET, 100.0f, pdui_custom_paint(&arena, note_clip, &after))));
    pdui_pump_widget(list, 100.0f, 50.0f);
    pdui_repaint_cache_free(&cache, &pdui_fake.api);
    PDUI_CHECK(NEAR(after.width, 100.0f) && NEAR(after.y, 5.0f) && NEAR(after.height, 45.0f));
}

// --- focus and presses ------------------------------------------------------

static PduiWidget* counting_button(int* presses) {
    return pdui_button(&arena, 1, count_press, presses, pdui_sized_box(&arena, 10.0f, 10.0f, NULL));
}

PDUI_TEST(only_reachable_buttons_take_focus_and_presses) {
    int hidden = 0;
    int shown = 0;
    for (int kind = 0; kind < 4; kind++) {
        pdui_test_clear();
        PduiWidget* a = counting_button(&hidden);
        PduiWidget* b = counting_button(&shown);
        PduiWidget* root = (kind == 0)
            ? pdui_indexed_stack(&arena, 1, PDUI_ALIGNMENT_TOP_LEFT, PDUI_CHILDREN(a, b))
            : (kind == 1) ? pdui_page_view(&arena, 0.6f, PDUI_CHILDREN(a, b))
            : (kind == 2) ? pdui_overlay(&arena, a, b, PDUI_ALIGNMENT_CENTER, kColorBlack, 0)
                          : pdui_column(&arena, (PduiFlexStyle){ 0 },
                                PDUI_CHILDREN(pdui_visibility(&arena, 0, 1, a), b));
        pdui_pump_widget(root, 100.0f, 100.0f);
        PDUI_CHECK(pdui_dispatch_press(root, kButtonA) == 1);
        PDUI_CHECK(hidden == 0 && shown == 2 * kind + 1);
        PDUI_CHECK(pdui_focus_apply(root, 0) == 1);
        PDUI_CHECK(pdui_dispatch_press(root, kButtonA) == 1);
        PDUI_CHECK(hidden == 0 && shown == 2 * kind + 2);
        pdui_focus_apply(root, 7);
        PDUI_CHECK(pdui_dispatch_press(root, kButtonA) == 0);
    }
}

PDUI_TEST(focus_moves_by_position) {
    pdui_test_clear();
    int presses = 0;
    PduiWidget* grid[4];
    for (int i = 0; i < 4; i++)
        grid[i] = counting_button(&presses);
    PduiWidget* root
        = pdui_grid_view(&arena, (PduiGridViewStyle){ .cross_count = 2 }, 0.0f, grid, 4);
    pdui_pump_widget(root, 100.0f, 100.0f);
    PDUI_CHECK(pdui_focus_move(root, 0, kButtonRight) == 1);
    PDUI_CHECK(pdui_focus_move(root, 0, kButtonDown) == 2);
    PDUI_CHECK(pdui_focus_move(root, 3, kButtonUp) == 1);
    PDUI_CHECK(pdui_focus_move(root, 3, kButtonLeft) == 2);
    PDUI_CHECK(pdui_focus_move(root, 0, kButtonLeft) == 0);
    PDUI_CHECK(pdui_focus_move(root, 9, kButtonRight) == 9);
}

static PduiWidget* build_button(PduiArena* a, PduiConstraints c, void* userdata) {
    (void)c;

    return pdui_button(a, 0, NULL, userdata, pdui_sized_box(a, 10.0f, 10.0f, NULL));
}

PDUI_TEST(focus_index_is_the_same_before_and_after_layout) {
    pdui_test_clear();
    PduiWidget* root = pdui_column(&arena, (PduiFlexStyle){ 0 },
        PDUI_CHILDREN(pdui_layout_builder(&arena, build_button, NULL),
            build_button(&arena, pdui_constraints_loose(0.0f, 0.0f), NULL),
            build_button(&arena, pdui_constraints_loose(0.0f, 0.0f), NULL)));
    PDUI_CHECK(pdui_focus_apply(root, 0) == 2);
    pdui_pump_widget(root, 100.0f, 100.0f);
    PDUI_CHECK(pdui_focus_apply(root, 0) == 2);
}

// --- keyboard ---------------------------------------------------------------

PDUI_TEST(keyboard_types_deletes_and_stops_at_capacity) {
    char buffer[4] = "";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    for (int i = 0; i < 3; i++)
        PDUI_CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED);
    PDUI_CHECK(strcmp(buffer, "qqq") == 0);
    PDUI_CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_IDLE);
    PDUI_CHECK(pdui_keyboard_handle(&kb, kButtonB) == PDUI_KEYBOARD_CHANGED);
    PDUI_CHECK(strcmp(buffer, "qq") == 0);
}

PDUI_TEST(keyboard_bottom_row_moves_one_key_at_a_time) {
    char buffer[8] = "ab";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    for (int i = 0; i < 4; i++)
        pdui_keyboard_handle(&kb, kButtonDown); // shift, space, del, ok
    pdui_keyboard_handle(&kb, kButtonRight);
    PDUI_CHECK(
        pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "ab ") == 0);
    pdui_keyboard_handle(&kb, kButtonRight);
    PDUI_CHECK(
        pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "ab") == 0);
    pdui_keyboard_handle(&kb, kButtonRight);
    PDUI_CHECK(pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_SUBMIT);
    pdui_keyboard_handle(&kb, kButtonLeft);
    PDUI_CHECK(
        pdui_keyboard_handle(&kb, kButtonA) == PDUI_KEYBOARD_CHANGED && strcmp(buffer, "a") == 0);
}

PDUI_TEST(backspace_removes_a_whole_character) {
    char buffer[8] = "a\xC3\xA9";
    PduiKeyboardState kb;
    pdui_keyboard_init(&kb, buffer, sizeof(buffer));
    pdui_keyboard_handle(&kb, kButtonB);
    PDUI_CHECK(strcmp(buffer, "a") == 0);
}

PDUI_TEST(text_field_shows_the_cursor_of_a_long_text) {
    pdui_test_clear();
    char buffer[32] = "abcdefghij";
    PduiTextFieldState field;
    pdui_text_field_init(&field, buffer, sizeof(buffer));
    field.editing = 1;
    pdui_pump_widget(
        pdui_text_field(&arena, &field, NULL, 1, NULL), 48.0f, 40.0f); // 5 characters fit
    PDUI_CHECK(drawn_count == 1 && strcmp(drawn[0].text, "ghij_") == 0);
}

// --- crank, blink, easing ---------------------------------------------------

PDUI_TEST(empty_text_field_keeps_its_height_when_opened) {
    pdui_test_clear();
    char buffer[8] = "";
    PduiTextFieldState field;
    pdui_text_field_init(&field, buffer, sizeof(buffer));
    PduiSize closed
        = pdui_pump_widget(pdui_text_field(&arena, &field, NULL, 1, NULL), 80.0f, 40.0f);
    field.editing = 1;
    PduiSize open = pdui_pump_widget(pdui_text_field(&arena, &field, NULL, 1, NULL), 80.0f, 40.0f);
    PDUI_CHECK(NEAR(closed.height, open.height));
}

PDUI_TEST(crank_ticks_accumulate_both_ways) {
    PduiCrankTicks t = { 0 };
    PDUI_CHECK(pdui_crank_ticks(&t, 20.0f, 12) == 0);
    PDUI_CHECK(pdui_crank_ticks(&t, 20.0f, 12) == 1);
    PDUI_CHECK(pdui_crank_ticks(&t, -45.0f, 12) == -1);
    PDUI_CHECK(pdui_crank_ticks(&t, 95.0f, 12) == 3);
    PDUI_CHECK(pdui_crank_ticks(&t, 95.0f, 0) == 0);
}

PDUI_TEST(blink_holds_steady_when_flashing_is_reduced) {
    pdui_fake.reduce_flashing = 0;
    PDUI_CHECK(pdui_blink_on(0.2f, 0.5f, 0.5f) && !pdui_blink_on(0.7f, 0.5f, 0.5f));
    pdui_fake.reduce_flashing = 1;
    PDUI_CHECK(pdui_blink_on(0.7f, 0.5f, 0.5f));
}

PDUI_TEST(easing_curves_start_at_0_and_end_at_1) {
    const PduiEaseFn fns[] = { pdui_ease_in_quad, pdui_ease_in_cubic, pdui_ease_in_quart,
        pdui_ease_in_quint, pdui_ease_in_sine, pdui_ease_in_expo, pdui_ease_in_circ,
        pdui_ease_in_back, pdui_ease_in_elastic, pdui_ease_in_bounce, pdui_ease_out_bounce };
    for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
        PDUI_CHECK(NEAR(fns[i](0.0f), 0.0f) && NEAR(fns[i](1.0f), 1.0f));
        PDUI_CHECK(
            NEAR(pdui_ease_out(fns[i], 0.0f), 0.0f) && NEAR(pdui_ease_out(fns[i], 1.0f), 1.0f));
        PDUI_CHECK(NEAR(pdui_ease_in_out(fns[i], 0.5f), 0.5f));
        PDUI_CHECK(NEAR(pdui_ease_out_in(fns[i], 0.4999f), 0.5f));
    }
}

// --- QR ---------------------------------------------------------------------

PDUI_TEST(qr_codes_are_the_ones_a_decoder_read) {
    static PduiQrCode qr;
    static char text[PDUI_QR_MAX_TEXT + 2];
    uint32_t hash = 2166136261u;
    const int limits[10] = { 17, 32, 53, 78, 106, 134, 154, 192, 230, 271 };
    for (int v = 0; v < 10; v++) {
        memset(text, 'x', sizeof(text));
        text[limits[v]] = '\0';
        PDUI_CHECK(pdui_qr_encode(&qr, text) == 1 && qr.size == 21 + 4 * v);
        for (size_t i = 0; i < sizeof(qr.modules); i++)
            hash = (hash ^ qr.modules[i]) * 16777619u;
    }
    // A real decoder read these ten codes back. If this fails after a change to
    // the encoder, scan them again: scripts/test.sh --qr "some text" prints a PBM.
    PDUI_CHECK(hash == 2011034183u);
    memset(text, 'x', sizeof(text));
    text[PDUI_QR_MAX_TEXT + 1] = '\0';
    PDUI_CHECK(pdui_qr_encode(&qr, text) == 0 && qr.size == 0);
}

// --- canvas and numbers -----------------------------------------------------

static void sketch_moves_and_turns(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_no_stroke(c);
    pdui_canvas_translate(c, 50.0f, 40.0f);
    pdui_canvas_circle(c, 0.0f, 0.0f, 20.0f);
    PDUI_CHECK(last_box.x == 50.0f && last_box.y == 40.0f); // the widget is at 10, 10
    PDUI_CHECK(last_box.width == 20.0f && last_box.height == 20.0f);

    pdui_canvas_push(c);
    pdui_canvas_rotate(c, 90.0f);
    pdui_canvas_rect(c, 10.0f, 0.0f, 5.0f, 5.0f); // right turns into down
    PDUI_CHECK(first_point[0] == 60 && first_point[1] == 60);
    pdui_canvas_scale(c, 2.0f, 1.0f); // along the turned axis
    pdui_canvas_rect(c, 10.0f, 0.0f, 5.0f, 5.0f);
    PDUI_CHECK(first_point[0] == 60 && first_point[1] == 70);
    pdui_canvas_pop(c);

    pdui_canvas_arc(c, 0.0f, 0.0f, 20.0f, 20.0f, -90.0f, 0.0f); // the top right quarter
    PDUI_CHECK(NEAR(last_angles[0], 0.0f) && NEAR(last_angles[1], 90.0f));

    int before = shapes;
    pdui_canvas_arc(c, 0.0f, 0.0f, 20.0f, 20.0f, 30.0f, 30.0f);
    pdui_canvas_no_fill(c);
    pdui_canvas_circle(c, 0.0f, 0.0f, 20.0f);
    PDUI_CHECK(shapes == before);
}
PDUI_TEST(canvas_follows_its_transform) {
    record_shapes();
    pdui_test_clear();
    pdui_pump_widget(
        pdui_padding_all(&arena, 10.0f, pdui_canvas(&arena, sketch_moves_and_turns, NULL)), 200.0f,
        200.0f);
    PDUI_CHECK(shapes == 4);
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
    PDUI_CHECK(last_box.x == 0.0f);
    float many[2 * (PDUI_CANVAS_MAX_POINTS + 10)] = { 0 };
    pdui_canvas_polygon(c, many, PDUI_CANVAS_MAX_POINTS + 10);
}
PDUI_TEST(canvas_survives_unbalanced_pushes_and_long_polygons) {
    record_shapes();
    pdui_test_clear();
    pdui_pump_widget(pdui_canvas(&arena, sketch_nests_too_deep, NULL), 200.0f, 200.0f);
}

static float line_length; // of all lines
static void record_line(int x1, int y1, int x2, int y2, int width, LCDColor c) {
    (void)width, (void)c;
    line_length += pdui_distf((float)x1, (float)y1, (float)x2, (float)y2);
}

static void sketch_path(PduiCanvas* c, void* userdata) {
    static const float corner[] = { 0, 0, 30, 0, 30, 10 };
    pdui_canvas_path(c, corner, 3, *(const float*)userdata);
}
PDUI_TEST(a_path_is_drawn_bit_by_bit) {
    static const float parts[] = { -1.0f, 0.0f, 0.5f, 1.0f, 2.0f };
    static const float expected[] = { 0.0f, 0.0f, 20.0f, 40.0f, 40.0f };
    pdui_fake.graphics.drawLine = record_line;
    for (int i = 0; i < 5; i++) {
        float now = parts[i];
        line_length = 0.0f;
        pdui_test_clear();
        pdui_pump_widget(pdui_canvas(&arena, sketch_path, &now), 100.0f, 100.0f);
        PDUI_CHECK(NEAR(line_length, expected[i]));
    }
}

static PduiSize formula_size(const char* tex) {
    static int a_font;
    pdui_test_clear();
    PduiWidget* w = pdui_math(&arena, tex, (LCDFont*)&a_font, (LCDFont*)&a_font, 1.0f);
    pdui_pump_widget(w, 400.0f, 240.0f);

    return pdui_layout(w, pdui_constraints_loose(400.0f, 240.0f));
}
PDUI_TEST(formulas_measure_their_parts) { // letters are 8 x 10 px
    PDUI_CHECK(formula_size("ab").width == 16.0f && formula_size("ab").height == 10.0f);
    PDUI_CHECK(formula_size("\xC2\xB1").width == 8.0f); // one letter of two bytes
    PDUI_CHECK(formula_size("r^2").width == 17.0f && formula_size("r^2").height > 10.0f);
    PDUI_CHECK(formula_size("r^2_1").width == formula_size("r^2").width); // one above the other
    PDUI_CHECK(formula_size("\\frac{ab}{c}").width == 20.0f);
    PDUI_CHECK(formula_size("\\frac{ab}{c}").height == 22.0f);
    PDUI_CHECK(formula_size("\\pi r").width == formula_size("\\pi{r}").width);
    PDUI_CHECK(formula_size("\\sqrt{a}").width > 8.0f);
}
PDUI_TEST(formulas_know_commands_by_their_whole_name) {
    PDUI_CHECK(formula_size("\\sin").width == 24.0f); // unknown names are written out
    PDUI_CHECK(formula_size("\\infty").width > formula_size("\\in").width);
    PDUI_CHECK(formula_size("\\{").width == 8.0f);
    PDUI_CHECK(formula_size("\\left(a\\right)").width == 24.0f);
    PDUI_CHECK(formula_size("\\left(a\\Rightarrow b\\right)").width > 32.0f);
    PDUI_CHECK(formula_size("\\bar{ab}").width == 16.0f);
    PDUI_CHECK(formula_size("\\bar{ab}").height == 11.0f);
}
PDUI_TEST(limits_go_above_and_below_a_sum) {
    float alone = formula_size("\\sum").width;
    PDUI_CHECK(formula_size("\\sum^n_1").width == alone); // 8 px fit over the sign
    PDUI_CHECK(formula_size("\\sum_{abc}").width == 24.0f);
    PDUI_CHECK(formula_size("\\sum^n_1").height > formula_size("\\int^n_1").height);
    PDUI_CHECK(formula_size("\\lim_{ab}").width == 24.0f);
}
static void sketch_label(PduiCanvas* c, void* userdata) {
    LCDFont* a_font = userdata;
    pdui_canvas_translate(c, 50.0f, 40.0f);
    pdui_canvas_math(c, "\\frac{a}{b}", 0.0f, 0.0f, a_font, a_font, 1.0f);
    pdui_canvas_math(c, NULL, 0.0f, 0.0f, NULL, NULL, 1.0f);
}
PDUI_TEST(a_canvas_takes_a_formula) {
    static int a_font;
    pdui_fake.graphics.drawLine = record_line;
    line_length = 0.0f;
    pdui_test_clear();
    pdui_pump_widget(pdui_canvas(&arena, sketch_label, &a_font), 100.0f, 100.0f);
    PDUI_CHECK(NEAR(line_length, 10.0f)); // the bar of the fraction
}
PDUI_TEST(broken_formulas_do_no_harm) {
    static const char* const broken[] = { "", "}", "{", "^", "a^", "_^_", "\\", "\\frac",
        "\\frac{", "\\frac{a}", "\\sqrt", "{{{{{{{{{{a}}}}}}}}}}",
        "\\frac\\frac\\frac\\frac\\frac\\frac\\frac\\frac\\frac\\frac\\frac\\frac", "a}b",
        "\\left", "\\left(",
        "\\left(a", "\\right)", "a\\right)b", "\\left(\\frac{\\right)}", "\\bar", "\\sum^",
        "\\notacommand" };
    for (size_t i = 0; i < sizeof(broken) / sizeof(broken[0]); i++)
        PDUI_CHECK(formula_size(broken[i]).height >= 0.0f);
    PDUI_CHECK(pdui_math(&arena, NULL, NULL, NULL, 1.0f) == NULL);
}

PDUI_TEST(numbers_stay_in_their_ranges) {
    PDUI_CHECK(pdui_progress(1.0f, 2.0f, 4.0f) == 0.0f && pdui_progress(9.0f, 2.0f, 4.0f) == 1.0f);
    PDUI_CHECK(NEAR(pdui_progress(3.0f, 2.0f, 4.0f), 0.25f));
    PDUI_CHECK(pdui_progress(2.0f, 2.0f, 0.0f) == 0.0f && pdui_progress(2.1f, 2.0f, 0.0f) == 1.0f);
    PDUI_CHECK(NEAR(pdui_mapf(2.0f, 0.0f, 10.0f, 0.0f, 100.0f), 20.0f));
    PDUI_CHECK(NEAR(pdui_mapf(11.0f, 0.0f, 10.0f, 100.0f, 0.0f), -10.0f));
    PDUI_CHECK(pdui_mapf(5.0f, 3.0f, 3.0f, 7.0f, 9.0f) == 7.0f);
    PDUI_CHECK(
        NEAR(pdui_ping_pongf(12.0f, 10.0f), 8.0f) && NEAR(pdui_ping_pongf(-3.0f, 10.0f), 3.0f));
    PDUI_CHECK(pdui_ping_pongf(5.0f, 0.0f) == 0.0f);

    PduiRandom one = { 42 }, same = { 42 };
    float sum = 0.0f;
    for (int i = 0; i < 10000; i++) {
        float value = pdui_randomf(&one, -2.0f, 6.0f);
        PDUI_CHECK(value >= -2.0f && value < 6.0f && value == pdui_randomf(&same, -2.0f, 6.0f));
        PDUI_CHECK(pdui_randomf(&one, 1.0f, 1.0000001f) == 1.0f); // rounds up to max
        pdui_randomf(&same, 0.0f, 1.0f);
        sum += value;
    }
    PDUI_CHECK(fabsf(sum / 10000.0f - 2.0f) < 0.1f);

    float low = 1.0f, high = 0.0f, last = pdui_noise2f(-20.0f, 3.3f);
    for (float x = -20.0f; x < 20.0f; x += 0.01f) {
        float value = pdui_noise2f(x, 3.3f);
        PDUI_CHECK(fabsf(value - last) < 0.03f);
        last = value;
        low = fminf(low, value);
        high = fmaxf(high, value);
    }
    PDUI_CHECK(low >= 0.0f && high <= 1.0f && high - low > 0.5f);
}

// --- sound ------------------------------------------------------------------

PDUI_TEST(notes_scales_and_chords_follow_music_theory) {
    PDUI_CHECK(pdui_note("C4") == 60 && pdui_note("A4") == 69 && pdui_note("C-1") == 0);
    PDUI_CHECK(pdui_note("F#3") == 54 && pdui_note("Gb3") == 54 && pdui_note("Cb4") == 59);
    PDUI_CHECK(pdui_note("G9") == 127 && pdui_note("G#9") == -1 && pdui_note("Cb-1") == -1);
    const char* bad[] = { "", "C", "H4", "c4", "C#", "C44", "C4 ", "C-", "4" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        PDUI_CHECK(pdui_note(bad[i]) == -1);
    PDUI_CHECK(pdui_note(NULL) == -1);

    PDUI_CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, 2) == 64);
    for (int scale = PDUI_SCALE_MAJOR; scale <= PDUI_SCALE_CHROMATIC; scale++) {
        PDUI_CHECK(pdui_scale_note(60, (PduiScale)scale, 0) == 60);
        for (int degree = -30; degree < 30; degree++) // always climbs
            PDUI_CHECK(pdui_scale_note(60, (PduiScale)scale, degree)
                < pdui_scale_note(60, (PduiScale)scale, degree + 1));
    }
    PDUI_CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, 7) == 72);
    PDUI_CHECK(pdui_scale_note(60, PDUI_SCALE_MAJOR, -1) == 59);
    PDUI_CHECK(pdui_scale_note(60, PDUI_SCALE_MINOR_PENTATONIC, -5) == 48);

    int notes[PDUI_CHORD_MAX];
    PDUI_CHECK(pdui_chord_notes(notes, 57, PDUI_CHORD_MINOR7) == 4);
    PDUI_CHECK(notes[0] == 57 && notes[1] == 60 && notes[2] == 64 && notes[3] == 67);
}

PDUI_TEST(metronome_beats_are_even_whatever_the_frame_rate) {
    PduiMetronome m = { .bpm = 120.0f };
    uint32_t when = 0, last = 0;
    int beats = 0;
    srand(2);
    sound_time = UINT32_MAX - 100000u; // the clock wraps on the way
    for (int frame = 0; frame < 2000; frame++) {
        while (pdui_metronome_next(&m, &when)) {
            if (beats++ > 0)
                PDUI_CHECK(when - last == 22050u);
            PDUI_CHECK((int32_t)(when - sound_time) >= 0);
            last = when;
        }
        sound_time += (uint32_t)(rand() % 3000);
    }
    PDUI_CHECK(beats > 100);

    sound_time += 10u * 44100u; // a pause does not replay the missed beats
    beats = 0;
    while (pdui_metronome_next(&m, &when))
        beats++;
    PDUI_CHECK(beats == 1 && when == sound_time);
    m.bpm = 0.0f;
    PDUI_CHECK(!pdui_metronome_next(&m, &when));
}

// --- async ------------------------------------------------------------------

// A server that hands `body` over in the given pieces, to test what
// pdui_fake_response leaves out: short reads, stalls and late callbacks.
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
static enum accessReply fake_access(const char* server, int port, bool ssl, const char* purpose,
    AccessRequestCallback* answer, void* userdata) {
    (void)server, (void)purpose;
    PDUI_CHECK(port == 443 && ssl);
    web.answer = answer;
    web.answer_userdata = userdata;

    return web.reply;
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

static void use_web(void) {
    struct playdate_http* http = &pdui_fake.http;
    http->requestAccess = fake_access;
    http->newConnection = fake_connection;
    http->release = fake_release;
    http->setUserdata = fake_set_userdata;
    http->getUserdata = fake_get_userdata;
    http->setResponseCallback = fake_on_data;
    http->setRequestCompleteCallback = fake_on_complete;
    http->setConnectionClosedCallback = fake_on_closed;
    http->get = fake_get;
    http->getError = fake_error;
    http->getProgress = fake_progress;
    http->getResponseStatus = fake_status;
    http->getBytesAvailable = fake_available;
    http->read = fake_read;
    http->close = fake_close;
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

    return pdui_text(a, names[s->state], NULL);
}

PDUI_TEST(async_builder_shows_the_latest_snapshot) {
    static const char* const expected[] = { "waiting", "data", "data", "error" };
    PduiSnapshot s = { 0 };
    int data = 1;
    for (int i = 0; i < 4; i++) {
        if (i == 1 || i == 2)
            pdui_snapshot_set(&s, &data);

        if (i == 3)
            pdui_snapshot_fail(&s, "broken");
        pdui_test_clear();
        pdui_pump_widget(pdui_async_builder(&arena, &s, build_state, NULL), 200, 200);
        PDUI_CHECK(drawn_at(expected[i], 0, 0));
    }
    PDUI_CHECK(s.data == &data); // still there to show next to the error
    pdui_test_clear();
    pdui_pump_widget(pdui_async_builder(&arena, NULL, build_state, NULL), 200, 200);
    PDUI_CHECK(drawn_at("waiting", 0, 0));
    PDUI_CHECK(pdui_async_builder(&arena, &s, NULL, NULL) == NULL);
}

PDUI_TEST(permissions_follow_the_answer) {
    PduiPermission p = PDUI_PERMISSION_UNKNOWN;
    pdui_fake_permission(kAccessAsk);
    pdui_request_microphone(&p, "why");
    PDUI_CHECK(p == PDUI_PERMISSION_ASKING);
    pdui_fake_answer(false);
    PDUI_CHECK(p == PDUI_PERMISSION_DENIED);
    pdui_fake_permission(kAccessAllow); // answered before
    pdui_request_network(&p, "example.com", "why");
    PDUI_CHECK(p == PDUI_PERMISSION_GRANTED);
}

PDUI_TEST(fetch_collects_a_response_in_pieces) {
    use_web();
    PduiFetch f = { 0 };
    serve("hello, world", 200, NET_OK);
    pdui_fetch(&f, "example.com", "/");
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    arrive(5);
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    web.arrived = 12; // the rest only shows up with the last callback
    complete();
    complete();
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_DATA && f.size == 12);
    PDUI_CHECK(strcmp(f.snapshot.data, "hello, world") == 0);

    serve("", 204, NET_OK); // the old data stays until the new data is here
    pdui_fetch(&f, "example.com", "/");
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    PDUI_CHECK(strcmp(f.snapshot.data, "hello, world") == 0);
    complete();
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_DATA && strcmp(f.snapshot.data, "") == 0);

    serve("abcdef", 200, NET_CONNECTION_CLOSED); // no length: closing is the end
    web.total = 0;
    pdui_fetch(&f, "example.com", "/");
    web.stalled = 1;
    arrive(6);
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_WAITING);
    web.stalled = 0;
    web.on_closed((HTTPConnection*)&web);
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_DATA && strcmp(f.snapshot.data, "abcdef") == 0);
    pdui_fetch_free(&f);
    PDUI_CHECK(f.snapshot.data == NULL && pdui_fake.allocations == 0 && web.live == 0);
}

PDUI_TEST(fetch_reports_what_went_wrong) {
    use_web();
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
        PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_ERROR);
        PDUI_CHECK(f.snapshot.error != NULL && strcmp(f.snapshot.error, cases[i].message) == 0);
    }
    pdui_fetch_free(&f);
    PDUI_CHECK(pdui_fake.allocations == 0 && web.live == 0);
}

PDUI_TEST(fetch_waits_for_permission) {
    use_web();
    PduiFetch f = { 0 };
    serve("x", 200, NET_OK);
    web.reply = kAccessAsk;
    web.open = 0;
    pdui_fetch(&f, "example.com", "/");
    PDUI_CHECK(web.open == 0 && f.snapshot.state == PDUI_ASYNC_WAITING);
    pdui_fetch_free(&f); // the player answers after the game gave up
    web.answer(true, web.answer_userdata);
    PDUI_CHECK(web.open == 0);

    pdui_fetch(&f, "example.com", "/");
    web.answer(true, web.answer_userdata);
    web.answer(true, web.answer_userdata);
    PDUI_CHECK(web.open == 1);
    pdui_fetch(&f, "example.com", "/");
    web.answer(false, web.answer_userdata);
    PDUI_CHECK(f.snapshot.state == PDUI_ASYNC_ERROR);
    PDUI_CHECK(strcmp(f.snapshot.error, "Permission denied") == 0);
    pdui_fetch_free(&f);
    PDUI_CHECK(pdui_fake.allocations == 0 && web.live == 0);
}

int main(int argc, char** argv) {
    if (argc == 3 && strcmp(argv[1], "--qr") == 0) { // a PBM, to check with a real decoder
        static PduiQrCode qr;

        if (!pdui_qr_encode(&qr, argv[2]))
            return 1;
        printf("P1\n%d %d\n", qr.size, qr.size);
        for (int i = 0; i < qr.size * qr.size; i++)
            printf("%d%c", (qr.modules[i >> 3] >> (i & 7)) & 1, (i + 1) % qr.size ? ' ' : '\n');
        return 0;
    }

    return pdui_run_tests((argc == 2) ? argv[1] : NULL);
}
