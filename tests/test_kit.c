// Tests the test kit, and shows how a game uses it.

#include "pdui_test.h"

#include <string.h>

// --- a page like the ones in a game -------------------------------------------

typedef struct {
    int dialog_open;
    int saved;
    int cleared;
    float volume;
    PduiFetch news;
} Page;

static void save(void* userdata) {
    Page* page = userdata;
    page->saved++;
    page->dialog_open = 0;
}

static void clear(void* userdata) {
    ((Page*)userdata)->cleared++;
}

static PduiWidget* build_news(PduiArena* a, const PduiSnapshot* news, void* userdata) {
    (void)userdata;

    switch (news->state) {
    case PDUI_ASYNC_WAITING:
        return pdui_text(a, "Loading", NULL);
    case PDUI_ASYNC_ERROR:
        return pdui_text(a, news->error, NULL);
    case PDUI_ASYNC_DATA:
        break;
    }

    return pdui_text(a, news->data, NULL);
}

static PduiWidget* build_page(PduiArena* a, void* userdata) {
    Page* page = userdata;
    page->volume
        = pdui_clampf(page->volume + pdui_fake.api.system->getCrankChange() / 360.0f, 0.0f, 1.0f);
    PduiWidget* body = pdui_column(a, (PduiFlexStyle){ .spacing = 4.0f },
        PDUI_CHILDREN(pdui_button(a, 0, save, page, pdui_text(a, "Save", NULL)),
            pdui_button(a, 0, clear, page, pdui_text(a, "Clear", NULL)),
            pdui_slider(a, page->volume, 0),
            pdui_async_builder(a, &page->news.snapshot, build_news, NULL)));
    PduiWidget* dialog = page->dialog_open
        ? pdui_column(a, (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN },
              PDUI_CHILDREN(pdui_text(a, "Save changes?", NULL),
                  pdui_button(a, 0, save, page, pdui_text(a, "OK", NULL))))
        : NULL;

    return pdui_overlay(a, body, dialog, PDUI_ALIGNMENT_CENTER, kColorBlack, 0);
}

PDUI_TEST(ok_closes_the_dialog) {
    Page page = { .dialog_open = 1 };
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_text("Save changes?"), PDUI_FINDS_ONE);

    pdui_press(kButtonA);
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_text("Save changes?"), PDUI_FINDS_NOTHING);
    PDUI_CHECK(page.saved == 1);
}

PDUI_TEST(the_d_pad_moves_focus_between_frames_and_within_one) {
    Page page = { 0 };
    pdui_pump(build_page, &page);
    pdui_press(kButtonDown);
    pdui_press(kButtonA);
    PDUI_CHECK(page.cleared == 1 && page.saved == 0);

    pdui_pump(build_page, &page);
    pdui_press(kButtonA);
    pdui_press(kButtonUp);
    pdui_pump(build_page, &page);
    pdui_press(kButtonA);
    PDUI_CHECK(page.cleared == 2 && page.saved == 1);
}

PDUI_TEST(a_tap_presses_and_leaves_the_focus_there) {
    Page page = { 0 };
    pdui_pump(build_page, &page);
    pdui_tap(pdui_find_text("Clear"));
    PDUI_CHECK(page.cleared == 1);

    pdui_pump(build_page, &page);
    pdui_press(kButtonA);
    PDUI_CHECK(page.cleared == 2);
}

PDUI_TEST(finders_report_where_and_how_many) {
    Page page = { 0 };
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_kind(PDUI_WIDGET_BUTTON), 2);
    pdui_expect(pdui_find_kind(PDUI_WIDGET_SLIDER), PDUI_FINDS_ONE);
    pdui_expect(pdui_find_text("Sav"), PDUI_FINDS_NOTHING);
    pdui_expect(pdui_find_text_containing("a"), PDUI_FINDS_SOME); // Save, Clear, Loading
    pdui_expect(pdui_find_text_containing("a"), 3);

    PduiRect clear_text = pdui_find_text("Clear").rect; // 5 characters of 8 x 10 px
    PDUI_CHECK(clear_text.width == 40.0f && clear_text.height == 10.0f);
    PDUI_CHECK(clear_text.y > pdui_find_text("Save").rect.y);
}

PDUI_TEST(finders_skip_what_is_hidden) {
    PduiArena* a = &pdui_test_arena;
    pdui_pump_widget(
        pdui_column(a, (PduiFlexStyle){ 0 },
            PDUI_CHILDREN(pdui_visibility(a, 0, 1, pdui_text(a, "hidden", NULL)),
                pdui_indexed_stack(a, 1, PDUI_ALIGNMENT_TOP_LEFT,
                    PDUI_CHILDREN(pdui_text(a, "first", NULL), pdui_text(a, "second", NULL))),
                pdui_offset_box(a, 7.0f, 0.0f, pdui_text(a, "moved", NULL)))),
        400.0f, 240.0f);
    pdui_expect(pdui_find_text("hidden"), PDUI_FINDS_NOTHING);
    pdui_expect(pdui_find_text("first"), PDUI_FINDS_NOTHING);
    pdui_expect(pdui_find_text("second"), PDUI_FINDS_ONE);
    PDUI_CHECK(pdui_find_text("moved").rect.x == 7.0f);
}

PDUI_TEST(the_crank_turns_for_one_frame) {
    Page page = { 0 };
    pdui_turn_crank(90.0f);
    pdui_pump(build_page, &page);
    pdui_pump(build_page, &page);
    PDUI_CHECK(page.volume == 0.25f && !pdui_fake.crank_docked);
}

PDUI_TEST(a_fetch_waits_then_shows_the_response) {
    Page page = { 0 };
    pdui_fake_response(200, "It rains");
    pdui_fetch(&page.news, "example.com", "/news");
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_text("Loading"), PDUI_FINDS_ONE);
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_text("It rains"), PDUI_FINDS_ONE);

    pdui_fake_response(0, ""); // the old text is freed once the new request ends
    pdui_fetch(&page.news, "example.com", "/news");
    pdui_pump_for(build_page, &page, 0.1f);
    pdui_expect(pdui_find_text("No Wi-Fi"), PDUI_FINDS_ONE);
    pdui_fetch_free(&page.news);
    PDUI_CHECK(pdui_fake.allocations == 0);
}

PDUI_TEST(a_fetch_waits_for_the_player) {
    Page page = { 0 };
    pdui_fake_response(200, "It rains");
    pdui_fake_permission(kAccessAsk);
    pdui_fetch(&page.news, "example.com", "/news");
    pdui_pump_for(build_page, &page, 1.0f);
    pdui_expect(pdui_find_text("Loading"), PDUI_FINDS_ONE);

    pdui_fake_answer(false);
    pdui_pump(build_page, &page);
    pdui_expect(pdui_find_text("Permission denied"), PDUI_FINDS_ONE);
    pdui_fetch_free(&page.news);
}

static PduiWidget* build_own_focus(PduiArena* a, void* userdata) {
    int* pressed = userdata;

    return pdui_row(a, (PduiFlexStyle){ 0 },
        PDUI_CHILDREN(pdui_button(a, 0, NULL, NULL, pdui_text(a, "a", NULL)),
            pdui_button(a, 1, clear, pressed, pdui_text(a, "b", NULL))));
}

PDUI_TEST(a_tree_with_its_own_focus_keeps_that_focus) {
    Page page = { 0 };
    pdui_pump(build_own_focus, &page);
    pdui_press(kButtonA);
    PDUI_CHECK(page.cleared == 1);
}

PDUI_TEST(time_moves_20_ms_per_frame) {
    Page page = { 0 };
    pdui_pump_for(build_page, &page, 2.0f);
    PDUI_CHECK(pdui_fake.api.system->getCurrentTimeMilliseconds() == 2000);
    PDUI_CHECK(pdui_fake.sound_time == 2 * 44100);
}

// --- every widget -------------------------------------------------------------

PDUI_TEST(every_catalog_entry_runs_on_the_fake) {
    eventHandler(&pdui_fake.api, kEventInit, 0); // in example/catalog.c
    for (int entry = 0; entry < 100; entry++) {
        for (int frame = 0; frame < 30; frame++) {
            pdui_fake_begin_frame();
            pdui_fake.pushed = (frame == 0 && entry > 0) ? kButtonRight : (PDButtons)0;
            pdui_fake.update(pdui_fake.update_userdata);
            pdui_fake_end_frame();
        }
    }
}
