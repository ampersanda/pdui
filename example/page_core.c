// Page 1: flex, stack and a selectable list.
// Up/down and the crank move the selection, A presses the item.

#include "demo.h"

#define HEADER_ITEMS 3 // list items above the selectable ones
#define LIST_ITEMS 12

static int selected;
static int moved; // this frame
static int pressed = -1;
static PuiScrollSim scroll;
static PuiWidget* list;

static void input(Demo* d) {
    static PuiCrankTicks crank;
    int step = d->steps + pui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);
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

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    // Flex factors: 1-share Expanded, fixed 60px, loose Flexible, 2-share.
    PuiWidget* flex_row = pui_sized_box(a, PUI_UNSET, 22.0f,
        pui_row(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(pui_expanded(a, 1, pui_colored_box(a, kColorBlack, NULL)),
                pui_sized_box(a, 60.0f, PUI_UNSET, pui_colored_box(a, kColorBlack, NULL)),
                pui_flexible(a, 1,
                    pui_sized_box(a, 30.0f, PUI_UNSET, pui_colored_box(a, kColorBlack, NULL))),
                pui_expanded(a, 2, pui_colored_box(a, kColorBlack, NULL)))));

    // Stack: Positioned-fill base, centered white box, pinned corner marker.
    PuiWidget* stack_bar = pui_sized_box(a, PUI_UNSET, 28.0f,
        pui_stack(a, PUI_ALIGNMENT_CENTER,
            PUI_CHILDREN(pui_positioned_fill(a,
                             pui_decorated_box(
                                 a, (PuiDecoration){ .has_fill = 1, .fill = kColorBlack }, NULL)),
                pui_sized_box(a, 16.0f, 16.0f, pui_colored_box(a, kColorWhite, NULL)),
                pui_positioned(a, PUI_UNSET, 3.0f, 3.0f, PUI_UNSET,
                    pui_sized_box(a, 6.0f, 6.0f, pui_colored_box(a, kColorWhite, NULL))))));

    // ConstrainedBox pins the bar height; FSB fills half of it, inset by
    // Padding.
    PuiWidget* fraction_bar
        = pui_constrained_box(a, pui_constraints(0.0f, PUI_INFINITY, 10.0f, 10.0f),
            pui_colored_box(a, kColorBlack,
                pui_fractionally_sized_box(a, 0.5f, 1.0f,
                    pui_padding_all(a, 2.0f, pui_colored_box(a, kColorWhite, NULL)))));

    PuiWidget* chips[8];
    for (int i = 0; i < 8; i++)
        chips[i] = pui_sized_box(a, 40.0f, 8.0f, pui_colored_box(a, kColorBlack, NULL));

    PuiWidget* items[HEADER_ITEMS + LIST_ITEMS];
    items[0] = fraction_bar;
    items[1] = pui_wrap(a, 4.0f, 4.0f, chips, 8);
    items[2] = pui_center(a,
        pui_text(a,
            (pressed < 0) ? "press A on an item"
                          : pui_arena_printf(a, "pressed item %02d", pressed + 1),
            d->font));
    for (int i = 0; i < LIST_ITEMS; i++)
        items[HEADER_ITEMS + i] = pui_button(a, selected == i, item_pressed, (void*)(uintptr_t)i,
            pui_padding_all(
                a, 4.0f, pui_text(a, pui_arena_printf(a, "item %02d", i + 1), d->font)));

    list = pui_list_view(
        a, (PuiListViewStyle){ .spacing = 5.0f }, scroll.offset, items, HEADER_ITEMS + LIST_ITEMS);

    return pui_column(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(a, pui_arena_printf(a, "%s - core widgets", d->number), d->font),
            flex_row, stack_bar, pui_expanded(a, 1, list)));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)d;
    (void)root;
    if (list == NULL)
        return;
    if (moved)
        pui_scroll_to(&scroll,
            (selected == 0) ? 0.0f : pui_list_view_reveal_offset(list, HEADER_ITEMS + selected));
    moved = 0;
    pui_scroll_tick(&scroll, DEMO_DT, pui_list_view_max_scroll(list));
}

const DemoPage page_core = { .input = input, .build = build, .after_layout = after_layout };
