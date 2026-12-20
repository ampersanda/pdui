// Page 2: images, builders, caching and an eager grid.
// The crank scrolls the grid, A counts presses.

#include "demo.h"

static float scroll;
static int presses;
static PuiRepaintCache cache;
static PuiWidget* grid;

static void input(Demo* d) {
    scroll += d->crank;
}

static void counter_pressed(void* userdata) {
    (void)userdata;
    presses++;
}

static PuiWidget* build_constraints_label(PuiArena* a, PuiConstraints c, void* userdata) {
    (void)userdata;
    return pui_text(a, pui_arena_printf(a, "LayoutBuilder: max w %d", (int)c.max_width), NULL);
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    static const char* cell_labels[9] = { "a", "b", "c", "d", "e", "f", "g", "h", "i" };
    PuiWidget* cells[9];
    for (int i = 0; i < 9; i++)
        cells[i] = pui_decorated_box(a,
            (PuiDecoration){
                .border_width = 1.0f,
                .border_color = kColorBlack,
                .corner_radius = 3.0f,
            },
            pui_center(a, pui_text(a, cell_labels[i], NULL)));

    grid = pui_grid_view(a,
        (PuiGridViewStyle){
            .cross_count = 3,
            .main_spacing = 5.0f,
            .cross_spacing = 5.0f,
            .aspect_ratio = 2.6f,
        },
        scroll, cells, 9);

    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(
                pui_row(a,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    },
                    PUI_CHILDREN(pui_image(a, d->icon),
                        pui_padding(a, (PuiEdgeInsets){ .left = 6.0f },
                            pui_text(a, pui_arena_printf(a, "%s - extras", d->number), NULL)),
                        pui_spacer(a, 1), pui_text(a, "v0.1", NULL))),
                pui_layout_builder(a, build_constraints_label, NULL),
                // The label changes every frame but is only repainted once a second.
                pui_repaint_boundary(a, &cache, d->frame / 50,
                    pui_decorated_box(a,
                        (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
                        pui_padding_all(a, 3.0f,
                            pui_text(a,
                                pui_arena_printf(a, "RepaintBoundary cached t=%d", d->frame),
                                NULL)))),
                pui_aspect_ratio(a, 24.0f,
                    pui_decorated_box(a, (PuiDecoration){ .has_fill = 1, .fill = kColorBlack },
                        pui_center(a,
                            pui_fractionally_sized_box(
                                a, 0.25f, 0.5f, pui_colored_box(a, kColorWhite, NULL))))),
                pui_center(a,
                    pui_button(a, 1, counter_pressed, NULL,
                        pui_padding_all(a, 4.0f,
                            pui_text(a, pui_arena_printf(a, "A: %d presses", presses), NULL)))),
                pui_expanded(a, 1, pui_clip_rect(a, grid)))));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pui_grid_view_max_scroll(grid));
}

const DemoPage page_extras = { .input = input, .build = build, .after_layout = after_layout };
