// A tab bar over a builder grid, ellipsis text, and effects.
// The d-pad moves focus, A presses, the crank scrolls the grid.

#include "demo.h"
#include "netimg.h"

#include <math.h>

static int tab;
static int focus;
static PDButtons dpad;
static float scroll;
static PduiWidget* grid; // NULL on the other tabs
static PduiAnim shake;
static NetImage image;
static LCDBitmap* snap;

static void init(Demo* d) {
    PduiArena* a = &d->arena;
    PduiWidget* card = pdui_decorated_box(a,
        (PduiDecoration){
            .has_fill = 1,
            .fill = kColorWhite,
            .border_width = 2.0f,
            .border_color = kColorBlack,
            .corner_radius = 4.0f,
        },
        pdui_center(a, pdui_text(a, "bitmap", d->font)));
    snap = pdui_render_to_bitmap(card, d->pd, 100, 36);
}

static void input(Demo* d) {
    dpad = demo_take_dpad(d);

    if (grid != NULL)
        scroll += d->crank;
}

static void tab_selected(int index, void* userdata) {
    (void)userdata;
    tab = index;
}

static void shake_pressed(void* userdata) {
    (void)userdata;
    pdui_anim_start(&shake, 0.4f);
}

static void fetch_pressed(void* userdata) {
    Demo* d = (Demo*)userdata;
    netimg_fetch(&image, d->pd, "localhost", 8383, "/netimg.p1b");
}

static PduiWidget* build_cell(PduiArena* a, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;

    return pdui_decorated_box(a,
        (PduiDecoration){
            .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = 2.0f },
        pdui_center(a, pdui_text(a, pdui_arena_printf(a, "%d", index + 1), d->font)));
}

static PduiWidget* build_grid(Demo* d) {
    PduiArena* a = &d->arena;
    grid = pdui_grid_view_builder(a,
        (PduiGridViewStyle){
            .cross_count = 4,
            .main_spacing = 4.0f,
            .cross_spacing = 4.0f,
            .aspect_ratio = 2.4f,
        },
        400, scroll, build_cell, d);

    return grid;
}

static PduiWidget* build_list(Demo* d) {
    PduiArena* a = &d->arena;
    static const char* long_str = "The quick brown fox jumps over the lazy dog";
    PduiWidget* boxed[3];
    static const float widths[3] = { 130.0f, 200.0f, PDUI_UNSET };
    for (int i = 0; i < 3; i++)
        boxed[i] = pdui_decorated_box(a,
            (PduiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pdui_sized_box(a, widths[i], PDUI_UNSET,
                pdui_padding_all(a, 2.0f, pdui_text_ellipsis(a, long_str, NULL))));

    return pdui_column(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PDUI_CHILDREN(pdui_text(a, "pdui_text_ellipsis at 130 / 200 / full:", NULL), boxed[0],
            boxed[1], boxed[2]));
}

static PduiWidget* build_network_image(PduiArena* a) {
    switch (image.state) {
    case NETIMG_IDLE:
        return pdui_text(a, "(no image fetched)", NULL);
    case NETIMG_ASKING:
        return pdui_text(a, "waiting for permission...", NULL);
    case NETIMG_LOADING:
        return pdui_text(
            a, pdui_arena_printf(a, "loading %d/%d bytes", image.read, image.total), NULL);
    case NETIMG_DONE:
        return pdui_image(a, image.bitmap);
    case NETIMG_ERROR:
        return pdui_text(
            a, pdui_arena_printf(a, "error %d (http %d)", (int)image.err, image.http_status), NULL);
    }

    return NULL;
}

static PduiWidget* build_fx(Demo* d) {
    PduiArena* a = &d->arena;
    float shake_dx = 0.0f;

    if (!pdui_anim_done(&shake)) {
        float t = pdui_anim_tick(&shake, DEMO_DT);
        shake_dx = sinf(t * 18.85f) * 8.0f * (1.0f - t); // three decaying swings
    }
    PduiWidget* shaker = pdui_offset_box(a, shake_dx, 0.0f,
        pdui_button(a, 0, shake_pressed, NULL,
            pdui_padding_all(a, 4.0f, pdui_text(a, "shake (OffsetBox)", NULL))));

    PduiWidget* fetch = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 6.0f,
        },
        PDUI_CHILDREN(pdui_button(a, 0, fetch_pressed, d,
                          pdui_padding_all(a, 4.0f, pdui_text(a, "fetch", NULL))),
            pdui_text(a, "netimg (Image.network):", NULL)));

    return pdui_column(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PDUI_CHILDREN(shaker, pdui_text(a, "pdui_render_to_bitmap (made once at init):", NULL),
            pdui_image(a, snap), fetch, build_network_image(a)));
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    static const char* tab_labels[3] = { "grid", "list", "fx" };
    grid = NULL;
    netimg_poll(&image);
    PduiWidget* content = (tab == 0) ? build_grid(d) : (tab == 1) ? build_list(d) : build_fx(d);

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PDUI_CHILDREN(pdui_row(a,
                              (PduiFlexStyle){
                                  .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                              },
                              PDUI_CHILDREN(pdui_tab_bar(a, tab_labels, 3, tab, tab_selected, NULL),
                                  pdui_spacer(a, 1), pdui_text(a, d->title, NULL))),
                pdui_expanded(a, 1, content))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    demo_move_focus(root, &focus, dpad);
    dpad = 0;

    if (grid != NULL)
        scroll = demo_clamp_scroll(d, scroll, pdui_grid_view_builder_max_scroll(grid));
}

const DemoPage page_tabs = {
    .init = init, .input = input, .build = build, .after_layout = after_layout, .focus = &focus
};
