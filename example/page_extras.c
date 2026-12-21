// Images, builders, caching and an eager grid.
// The crank scrolls the grid, A counts presses.

#include "demo.h"

static float scroll;
static int presses;
static PduiRepaintCache cache;
static PduiWidget* grid;

static void input(Demo* d) {
    scroll += d->crank;
}

static void counter_pressed(void* userdata) {
    (void)userdata;
    presses++;
}

static PduiWidget* build_constraints_label(PduiArena* a, PduiConstraints c, void* userdata) {
    (void)userdata;

    return pdui_text(a, pdui_arena_printf(a, "LayoutBuilder: max w %d", (int)c.max_width), NULL);
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    static const char* cell_labels[9] = { "a", "b", "c", "d", "e", "f", "g", "h", "i" };
    PduiWidget* cells[9];
    for (int i = 0; i < 9; i++)
        cells[i] = pdui_decorated_box(a,
            (PduiDecoration){
                .border_width = 1.0f,
                .border_color = kColorBlack,
                .corner_radius = 3.0f,
            },
            pdui_center(a, pdui_text(a, cell_labels[i], NULL)));

    grid = pdui_grid_view(a,
        (PduiGridViewStyle){
            .cross_count = 3,
            .main_spacing = 5.0f,
            .cross_spacing = 5.0f,
            .aspect_ratio = 2.6f,
        },
        scroll, cells, 9);

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PDUI_CHILDREN(pdui_row(a,
                              (PduiFlexStyle){
                                  .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                              },
                              PDUI_CHILDREN(pdui_image(a, d->icon),
                                  pdui_padding(a, (PduiEdgeInsets){ .left = 6.0f },
                                      pdui_text(a, d->title, NULL)))),
                pdui_layout_builder(a, build_constraints_label, NULL),
                // The label changes every frame but is only repainted once a second.
                pdui_repaint_boundary(a, &cache, d->frame / 50,
                    pdui_decorated_box(a,
                        (PduiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
                        pdui_padding_all(a, 3.0f,
                            pdui_text(a,
                                pdui_arena_printf(a, "RepaintBoundary cached t=%d", d->frame),
                                NULL)))),
                pdui_aspect_ratio(a, 24.0f,
                    pdui_decorated_box(a, (PduiDecoration){ .has_fill = 1, .fill = kColorBlack },
                        pdui_center(a,
                            pdui_fractionally_sized_box(
                                a, 0.25f, 0.5f, pdui_colored_box(a, kColorWhite, NULL))))),
                pdui_center(a,
                    pdui_button(a, 1, counter_pressed, NULL,
                        pdui_padding_all(a, 4.0f,
                            pdui_text(a, pdui_arena_printf(a, "A: %d presses", presses), NULL)))),
                pdui_expanded(a, 1, pdui_clip_rect(a, grid)))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pdui_grid_view_max_scroll(grid));
}

const DemoPage page_extras
    = { .name = "extras", .input = input, .build = build, .after_layout = after_layout };
