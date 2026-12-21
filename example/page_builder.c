// A 200-item builder list, a nine-patch, toggles, a pager and a marquee.
// Up/down walk the toggles, the crank scrolls the list.

#include "demo.h"

#define TOGGLES 3 // Buttons on this page

static int focus;
static float scroll;
static int checked;
static int radio;
static float pager_position;
static PduiWidget* list;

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

static PduiWidget* build_list_item(PduiArena* a, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;

    return pdui_padding(a, (PduiEdgeInsets){ .left = 4.0f, .top = 1.0f },
        pdui_text(a, pdui_arena_printf(a, "row %03d", index + 1), d->font));
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    PduiWidget* np = pdui_nine_patch(a, d->panel, pdui_edge_insets_all(5.0f),
        pdui_paragraph(a, "Paragraph wraps greedily across lines inside a NinePatch panel.", NULL));

    PduiWidget* controls = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PDUI_CHILDREN(pdui_checkbox(a, checked, 0, toggled, NULL, pdui_text(a, "chk", NULL)),
            pdui_radio(
                a, radio == 0, 0, radio_selected, (void*)(uintptr_t)0, pdui_text(a, "r1", NULL)),
            pdui_radio(
                a, radio == 1, 0, radio_selected, (void*)(uintptr_t)1, pdui_text(a, "r2", NULL))));

    // The pager moves on every 1.5 seconds.
    pager_position += ((float)(d->frame / 75 % 3) - pager_position) * 0.15f;
    PduiWidget* cells[3];
    for (int i = 0; i < 3; i++)
        cells[i] = pdui_dither_box(a, 0.25f * (float)(i + 1), NULL);
    PduiWidget* pager
        = pdui_sized_box(a, PDUI_UNSET, 18.0f, pdui_page_view(a, pager_position, cells, 3));

    list = pdui_list_view_builder(
        a, (PduiListViewStyle){ .spacing = 2.0f }, 16.0f, 200, scroll, build_list_item, d);

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PDUI_CHILDREN(pdui_marquee(a, d->title, NULL, (float)d->frame * 1.2f), np, controls,
                pager, pdui_expanded(a, 1, list))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pdui_list_view_builder_max_scroll(list));
}

const DemoPage page_builder
    = { .name = "builder list, nine-patch, toggles, pager, marquee, dither - B opens the dialog",
          .input = input,
          .build = build,
          .after_layout = after_layout,
          .focus = &focus };
