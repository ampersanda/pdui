// Page 6: a tab bar over a builder grid, ellipsis text, and effects.
// The d-pad moves focus, A presses, the crank scrolls the grid.

#include "demo.h"
#include "netimg.h"

#include <math.h>

static int tab;
static int focus;
static PDButtons dpad;
static float scroll;
static PuiWidget* grid; // NULL on the other tabs
static PuiAnim shake;
static NetImage image;
static LCDBitmap* snap;

static void init(Demo* d) {
    PuiArena* a = &d->arena;
    PuiWidget* card = pui_decorated_box(a,
        (PuiDecoration){
            .has_fill = 1,
            .fill = kColorWhite,
            .border_width = 2.0f,
            .border_color = kColorBlack,
            .corner_radius = 4.0f,
        },
        pui_center(a, pui_text(a, "bitmap", d->font)));
    snap = pui_render_to_bitmap(card, d->pd, 100, 36);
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
    pui_anim_start(&shake, 0.4f);
}

static void fetch_pressed(void* userdata) {
    Demo* d = (Demo*)userdata;
    netimg_fetch(&image, d->pd, "localhost", 8383, "/netimg.p1b");
}

static PuiWidget* build_cell(PuiArena* a, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    return pui_decorated_box(a,
        (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = 2.0f },
        pui_center(a, pui_text(a, pui_arena_printf(a, "%d", index + 1), d->font)));
}

static PuiWidget* build_grid(Demo* d) {
    PuiArena* a = &d->arena;
    grid = pui_grid_view_builder(a,
        (PuiGridViewStyle){
            .cross_count = 4,
            .main_spacing = 4.0f,
            .cross_spacing = 4.0f,
            .aspect_ratio = 2.4f,
        },
        400, scroll, build_cell, d);
    return grid;
}

static PuiWidget* build_list(Demo* d) {
    PuiArena* a = &d->arena;
    static const char* long_str = "The quick brown fox jumps over the lazy dog";
    PuiWidget* boxed[3];
    static const float widths[3] = { 130.0f, 200.0f, PUI_UNSET };
    for (int i = 0; i < 3; i++)
        boxed[i] = pui_decorated_box(a,
            (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pui_sized_box(a, widths[i], PUI_UNSET,
                pui_padding_all(a, 2.0f, pui_text_ellipsis(a, long_str, NULL))));
    return pui_column(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(pui_text(a, "pui_text_ellipsis at 130 / 200 / full:", NULL), boxed[0],
            boxed[1], boxed[2]));
}

static PuiWidget* build_network_image(PuiArena* a) {
    switch (image.state) {
    case NETIMG_IDLE:
        return pui_text(a, "(no image fetched)", NULL);
    case NETIMG_ASKING:
        return pui_text(a, "waiting for permission...", NULL);
    case NETIMG_LOADING:
        return pui_text(
            a, pui_arena_printf(a, "loading %d/%d bytes", image.read, image.total), NULL);
    case NETIMG_DONE:
        return pui_image(a, image.bitmap);
    case NETIMG_ERROR:
        return pui_text(
            a, pui_arena_printf(a, "error %d (http %d)", (int)image.err, image.http_status), NULL);
    }
    return NULL;
}

static PuiWidget* build_fx(Demo* d) {
    PuiArena* a = &d->arena;
    float shake_dx = 0.0f;
    if (!pui_anim_done(&shake)) {
        float t = pui_anim_tick(&shake, DEMO_DT);
        shake_dx = sinf(t * 18.85f) * 8.0f * (1.0f - t); // three decaying swings
    }
    PuiWidget* shaker = pui_offset_box(a, shake_dx, 0.0f,
        pui_button(a, 0, shake_pressed, NULL,
            pui_padding_all(a, 4.0f, pui_text(a, "shake (OffsetBox)", NULL))));

    PuiWidget* fetch = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_button(a, 0, fetch_pressed, d,
                         pui_padding_all(a, 4.0f, pui_text(a, "fetch", NULL))),
            pui_text(a, "netimg (Image.network):", NULL)));

    return pui_column(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(shaker, pui_text(a, "pui_render_to_bitmap (made once at init):", NULL),
            pui_image(a, snap), fetch, build_network_image(a)));
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    static const char* tab_labels[3] = { "grid", "list", "fx" };
    grid = NULL;
    netimg_poll(&image);
    PuiWidget* content = (tab == 0) ? build_grid(d) : (tab == 1) ? build_list(d) : build_fx(d);
    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_row(a,
                             (PuiFlexStyle){
                                 .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                             },
                             PUI_CHILDREN(pui_tab_bar(a, tab_labels, 3, tab, tab_selected, NULL),
                                 pui_spacer(a, 1), pui_text(a, d->number, NULL))),
                pui_expanded(a, 1, content))));
}

static void after_layout(Demo* d, PuiWidget* root) {
    demo_move_focus(root, &focus, dpad);
    dpad = 0;
    if (grid != NULL)
        scroll = demo_clamp_scroll(d, scroll, pui_grid_view_builder_max_scroll(grid));
}

const DemoPage page_tabs = {
    .init = init, .input = input, .build = build, .after_layout = after_layout, .focus = &focus
};
