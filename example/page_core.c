// Flex, stack and a selectable list.
// Up/down and the crank move the selection, A presses the item.

#include "demo.h"

#define HEADER_ITEMS 3 // list items above the selectable ones
#define LIST_ITEMS 12

static int selected;
static int moved; // this frame
static int pressed = -1;
static PduiScrollSim scroll;
static PduiWidget* list;

static void input(Demo* d) {
    static PduiCrankTicks crank;
    int step = d->steps + pdui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);
    int last = selected;
    selected += step;
    selected = (selected < 0) ? 0 : (selected >= LIST_ITEMS) ? LIST_ITEMS - 1 : selected;
    moved = (selected != last);
    if (step != 0)
        demo_bump(d);
}

static void item_pressed(void* userdata) {
    pressed = (int)(uintptr_t)userdata;
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    // Flex factors: 1-share Expanded, fixed 60px, loose Flexible, 2-share.
    PduiWidget* flex_row = pdui_sized_box(a, PDUI_UNSET, 22.0f,
        pdui_row(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PDUI_CHILDREN(pdui_expanded(a, 1, pdui_colored_box(a, kColorBlack, NULL)),
                pdui_sized_box(a, 60.0f, PDUI_UNSET, pdui_colored_box(a, kColorBlack, NULL)),
                pdui_flexible(a, 1,
                    pdui_sized_box(a, 30.0f, PDUI_UNSET, pdui_colored_box(a, kColorBlack, NULL))),
                pdui_expanded(a, 2, pdui_colored_box(a, kColorBlack, NULL)))));

    // Stack: Positioned-fill base, centered white box, pinned corner marker.
    PduiWidget* stack_bar = pdui_sized_box(a, PDUI_UNSET, 28.0f,
        pdui_stack(a, PDUI_ALIGNMENT_CENTER,
            PDUI_CHILDREN(pdui_positioned_fill(a,
                              pdui_decorated_box(
                                  a, (PduiDecoration){ .has_fill = 1, .fill = kColorBlack }, NULL)),
                pdui_sized_box(a, 16.0f, 16.0f, pdui_colored_box(a, kColorWhite, NULL)),
                pdui_positioned(a, PDUI_UNSET, 3.0f, 3.0f, PDUI_UNSET,
                    pdui_sized_box(a, 6.0f, 6.0f, pdui_colored_box(a, kColorWhite, NULL))))));

    // ConstrainedBox pins the bar height; FSB fills half of it, inset by
    // Padding.
    PduiWidget* fraction_bar
        = pdui_constrained_box(a, pdui_constraints(0.0f, PDUI_INFINITY, 10.0f, 10.0f),
            pdui_colored_box(a, kColorBlack,
                pdui_fractionally_sized_box(a, 0.5f, 1.0f,
                    pdui_padding_all(a, 2.0f, pdui_colored_box(a, kColorWhite, NULL)))));

    PduiWidget* chips[8];
    for (int i = 0; i < 8; i++)
        chips[i] = pdui_sized_box(a, 40.0f, 8.0f, pdui_colored_box(a, kColorBlack, NULL));

    PduiWidget* items[HEADER_ITEMS + LIST_ITEMS];
    items[0] = fraction_bar;
    items[1] = pdui_wrap(a, 4.0f, 4.0f, chips, 8);
    items[2] = pdui_center(a,
        pdui_text(a,
            (pressed < 0) ? "press A on an item"
                          : pdui_arena_printf(a, "pressed item %02d", pressed + 1),
            d->font));
    for (int i = 0; i < LIST_ITEMS; i++)
        items[HEADER_ITEMS + i] = pdui_button(a, selected == i, item_pressed, (void*)(uintptr_t)i,
            pdui_padding_all(
                a, 4.0f, pdui_text(a, pdui_arena_printf(a, "item %02d", i + 1), d->font)));

    list = pdui_list_view(
        a, (PduiListViewStyle){ .spacing = 5.0f }, scroll.offset, items, HEADER_ITEMS + LIST_ITEMS);

    return pdui_column(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 6.0f,
        },
        PDUI_CHILDREN(
            pdui_text(a, d->title, d->font), flex_row, stack_bar, pdui_expanded(a, 1, list)));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)d;
    (void)root;
    if (list == NULL)
        return;
    if (moved)
        pdui_scroll_to(&scroll,
            (selected == 0) ? 0.0f : pdui_list_view_reveal_offset(list, HEADER_ITEMS + selected));
    moved = 0;
    pdui_scroll_tick(&scroll, DEMO_DT, pdui_list_view_max_scroll(list));
}

const DemoPage page_core
    = { .name = "core widgets", .input = input, .build = build, .after_layout = after_layout };
