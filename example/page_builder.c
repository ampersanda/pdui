// A 200-item builder list, a nine-patch, toggles, a pager and a marquee.
// Up/down walk the toggles, the crank scrolls the list.

#include "demo.h"

#define TOGGLES 3 // Buttons on this page

static int focus;
static float scroll;
static int checked;
static int radio;
static float pager_position;
static PuiWidget* list;

static void input(Demo* d) {
    focus = (focus + TOGGLES + d->steps) % TOGGLES;
    scroll += d->crank;
}

static void toggled(void* userdata) {
    (void)userdata;
    checked = !checked;
}

static void radio_selected(void* userdata) {
    radio = (int)(uintptr_t)userdata;
}

static PuiWidget* build_list_item(PuiArena* a, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    return pui_padding(a, (PuiEdgeInsets){ .left = 4.0f, .top = 1.0f },
        pui_text(a, pui_arena_printf(a, "row %03d", index + 1), d->font));
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    PuiWidget* np = pui_nine_patch(a, d->panel, pui_edge_insets_all(5.0f),
        pui_paragraph(a, "Paragraph wraps greedily across lines inside a NinePatch panel.", NULL));

    PuiWidget* controls = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_checkbox(a, checked, 0, toggled, NULL, pui_text(a, "chk", NULL)),
            pui_radio(
                a, radio == 0, 0, radio_selected, (void*)(uintptr_t)0, pui_text(a, "r1", NULL)),
            pui_radio(
                a, radio == 1, 0, radio_selected, (void*)(uintptr_t)1, pui_text(a, "r2", NULL))));

    // The pager moves on every 1.5 seconds.
    pager_position += ((float)(d->frame / 75 % 3) - pager_position) * 0.15f;
    PuiWidget* cells[3];
    for (int i = 0; i < 3; i++)
        cells[i] = pui_dither_box(a, 0.25f * (float)(i + 1), NULL);
    PuiWidget* pager
        = pui_sized_box(a, PUI_UNSET, 18.0f, pui_page_view(a, pager_position, cells, 3));

    list = pui_list_view_builder(
        a, (PuiListViewStyle){ .spacing = 2.0f }, 16.0f, 200, scroll, build_list_item, d);

    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_marquee(a,
                             pui_arena_printf(a,
                                 "%s - builder list, nine-patch, toggles, pager, marquee, dither "
                                 "- B opens the dialog",
                                 d->number),
                             NULL, (float)d->frame * 1.2f),
                np, controls, pager, pui_expanded(a, 1, list))));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pui_list_view_builder_max_scroll(list));
}

const DemoPage page_builder
    = { .input = input, .build = build, .after_layout = after_layout, .focus = &focus };
