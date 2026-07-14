// pui demo: the widget tree is rebuilt from scratch every frame, Flutter
// style.
//
// Controls:
//   left/right  switch page (IndexedStack)
//   up/down     move list selection (page 1) — the list auto-scrolls
//   crank       scroll the list (page 1) / the grid (page 2)
//   A           press the focused button

#include <stdio.h>

#include "pd_api.h"
#include "pui.h"

#define ARENA_CAPACITY (32 * 1024)
#define LIST_ITEMS 12

static uint8_t arena_buffer[ARENA_CAPACITY];
static PuiArena arena;
static LCDFont* font;
static LCDBitmap* icon;

static int page;        // IndexedStack index
static float scroll;    // page 1 list offset
static int selected;    // page 1 list selection
static float gscroll;   // page 2 grid offset
static char status[32] = "press A on an item";
static char counter_label[32] = "A: 0 presses";
static char builder_label[32];
static int presses;

static void item_pressed(void* userdata)
{
    snprintf(status, sizeof(status), "pressed item %02d", (int)(uintptr_t)userdata + 1);
}

static void counter_pressed(void* userdata)
{
    (void)userdata;
    presses++;
    snprintf(counter_label, sizeof(counter_label), "A: %d presses", presses);
}

// LayoutBuilder callback: shows the constraints it was given.
static PuiWidget* build_constraints_label(PuiArena* a, PuiConstraints c, void* userdata)
{
    (void)userdata;
    snprintf(builder_label, sizeof(builder_label), "LayoutBuilder: max w %d",
        (int)c.max_width);
    return pui_text(a, builder_label, NULL); // NULL font -> DefaultTextStyle
}

static PuiWidget* build_page_list(PlaydateAPI* pd, PuiWidget** list_out)
{
    // Flex factors: 1-share Expanded, fixed 60px, loose Flexible, 2-share.
    PuiWidget* flex_row =
        pui_sized_box(&arena, PUI_UNSET, 22.0f,
            pui_row(&arena,
                (PuiFlexStyle){
                    .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                    .spacing = 6.0f,
                },
                PUI_CHILDREN(
                    pui_expanded(&arena, 1,
                        pui_colored_box(&arena, kColorBlack, NULL)),
                    pui_sized_box(&arena, 60.0f, PUI_UNSET,
                        pui_colored_box(&arena, kColorBlack, NULL)),
                    pui_flexible(&arena, 1,
                        pui_sized_box(&arena, 30.0f, PUI_UNSET,
                            pui_colored_box(&arena, kColorBlack, NULL))),
                    pui_expanded(&arena, 2,
                        pui_colored_box(&arena, kColorBlack, NULL)))));

    // Stack: Positioned-fill base, centered white box, pinned corner marker.
    PuiWidget* stack_bar =
        pui_sized_box(&arena, PUI_UNSET, 28.0f,
            pui_stack(&arena, PUI_ALIGNMENT_CENTER,
                PUI_CHILDREN(
                    pui_positioned_fill(&arena,
                        pui_decorated_box(&arena,
                            (PuiDecoration){ .has_fill = 1, .fill = kColorBlack },
                            NULL)),
                    pui_sized_box(&arena, 16.0f, 16.0f,
                        pui_colored_box(&arena, kColorWhite, NULL)),
                    pui_positioned(&arena, PUI_UNSET, 3.0f, 3.0f, PUI_UNSET,
                        pui_sized_box(&arena, 6.0f, 6.0f,
                            pui_colored_box(&arena, kColorWhite, NULL))))));

    // ConstrainedBox pins the bar height; FSB fills half of it, inset by
    // Padding.
    PuiWidget* fraction_bar =
        pui_constrained_box(&arena,
            pui_constraints(0.0f, PUI_INFINITY, 10.0f, 10.0f),
            pui_colored_box(&arena, kColorBlack,
                pui_fractionally_sized_box(&arena, 0.5f, 1.0f,
                    pui_padding_all(&arena, 2.0f,
                        pui_colored_box(&arena, kColorWhite, NULL)))));

    PuiWidget* chips[8];
    for (int i = 0; i < 8; i++)
        chips[i] = pui_sized_box(&arena, 40.0f, 8.0f,
            pui_colored_box(&arena, kColorBlack, NULL));

    static const char* labels[LIST_ITEMS] = {
        "item 01", "item 02", "item 03", "item 04", "item 05", "item 06",
        "item 07", "item 08", "item 09", "item 10", "item 11", "item 12",
    };
    PuiWidget* items[3 + LIST_ITEMS];
    items[0] = fraction_bar;
    items[1] = pui_wrap(&arena, 4.0f, 4.0f, chips, 8);
    items[2] = pui_center(&arena, pui_text(&arena, status, font));
    for (int i = 0; i < LIST_ITEMS; i++)
        items[3 + i] = pui_button(&arena, selected == i, item_pressed,
            (void*)(uintptr_t)i,
            pui_padding_all(&arena, 4.0f,
                pui_text(&arena, labels[i], font)));

    PuiWidget* list = pui_list_view(&arena,
        (PuiListViewStyle){ .spacing = 5.0f }, scroll, items, 3 + LIST_ITEMS);
    *list_out = list;

    (void)pd;
    return pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(
            pui_text(&arena, "pui 1/2 - core widgets", font),
            flex_row,
            stack_bar,
            pui_expanded(&arena, 1, list)));
}

static PuiWidget* build_page_extras(PuiWidget** grid_out)
{
    // GridView cells: bordered boxes with centered labels.
    static const char* cell_labels[9] = { "a", "b", "c", "d", "e", "f", "g", "h", "i" };
    PuiWidget* cells[9];
    for (int i = 0; i < 9; i++)
        cells[i] = pui_decorated_box(&arena,
            (PuiDecoration){
                .border_width = 1.0f,
                .border_color = kColorBlack,
                .corner_radius = 3.0f,
            },
            pui_center(&arena, pui_text(&arena, cell_labels[i], NULL)));

    PuiWidget* grid = pui_grid_view(&arena,
        (PuiGridViewStyle){
            .cross_count = 3,
            .main_spacing = 5.0f,
            .cross_spacing = 5.0f,
            .aspect_ratio = 2.6f,
        },
        gscroll, cells, 9);
    *grid_out = grid;

    // The whole page inherits `font` via DefaultTextStyle (all pui_text
    // below pass NULL).
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(
                pui_row(&arena,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    },
                    PUI_CHILDREN(
                        pui_image(&arena, icon),
                        pui_padding(&arena,
                            (PuiEdgeInsets){ .left = 6.0f },
                            pui_text(&arena, "pui 2/2 - extras", NULL)),
                        pui_spacer(&arena, 1),
                        pui_text(&arena, "v0.1", NULL))),
                pui_layout_builder(&arena, build_constraints_label, NULL),
                pui_aspect_ratio(&arena, 24.0f,
                    pui_decorated_box(&arena,
                        (PuiDecoration){ .has_fill = 1, .fill = kColorBlack },
                        pui_center(&arena,
                            pui_fractionally_sized_box(&arena, 0.25f, 0.5f,
                                pui_colored_box(&arena, kColorWhite, NULL))))),
                pui_center(&arena,
                    pui_button(&arena, 1, counter_pressed, NULL,
                        pui_padding_all(&arena, 4.0f,
                            pui_text(&arena, counter_label, NULL)))),
                pui_expanded(&arena, 1,
                    pui_clip_rect(&arena, grid)))));
}

static int update(void* userdata)
{
    PlaydateAPI* pd = userdata;

    PDButtons current, pushed, released;
    pd->system->getButtonState(&current, &pushed, &released);
    if (pushed & kButtonRight)
        page = 1;
    if (pushed & kButtonLeft)
        page = 0;
    int selection_moved = 0;
    if (page == 0) {
        int prev = selected;
        if (pushed & kButtonDown)
            selected++;
        if (pushed & kButtonUp)
            selected--;
        if (selected < 0)
            selected = 0;
        if (selected >= LIST_ITEMS)
            selected = LIST_ITEMS - 1;
        selection_moved = (selected != prev);
        scroll += pd->system->getCrankChange();
    } else {
        gscroll += pd->system->getCrankChange();
    }

    pd->graphics->clear(kColorWhite);
    pui_arena_reset(&arena);

    PuiWidget* list = NULL;
    PuiWidget* grid = NULL;
    PuiWidget* root =
        pui_padding_all(&arena, 8.0f,
            pui_indexed_stack(&arena, page, PUI_ALIGNMENT_TOP_LEFT,
                PUI_CHILDREN(
                    build_page_list(pd, &list),
                    build_page_extras(&grid))));

    pui_render_frame(root, pd);
    pui_dispatch_press(root, pushed);
    pd->system->drawFPS(0, 0);

    // Post-layout scroll bookkeeping for the next frame: snap to the
    // selection only when it moved, so the crank can still scroll freely.
    if (page == 0 && list != NULL) {
        if (selection_moved) {
            scroll = pui_list_view_reveal_offset(list, 3 + selected);
        } else {
            float max = pui_list_view_max_scroll(list);
            scroll = (scroll < 0.0f) ? 0.0f : (scroll > max) ? max : scroll;
        }
    }
    if (grid != NULL) {
        float max = pui_grid_view_max_scroll(grid);
        gscroll = (gscroll < 0.0f) ? 0.0f : (gscroll > max) ? max : gscroll;
    }

    return 1;
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI* pd, PDSystemEvent event, uint32_t arg)
{
    (void)arg;

    if (event == kEventInit) {
        const char* err = NULL;
        font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
        if (font == NULL)
            pd->system->error("couldn't load font: %s", err);

        icon = pd->graphics->newBitmap(16, 16, kColorBlack);
        pd->graphics->pushContext(icon);
        pd->graphics->fillEllipse(2, 2, 12, 12, 0.0f, 360.0f, kColorWhite);
        pd->graphics->popContext();

        pui_init(pd);
        pui_arena_init(&arena, arena_buffer, ARENA_CAPACITY);
        pd->system->setUpdateCallback(update, pd);
        pd->display->setRefreshRate(50.0f);
    }

    return 0;
}
