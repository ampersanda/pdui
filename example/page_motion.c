// One long scrolling column, with transforms and an animated box.
// The crank and up/down scroll, A resizes the box.

#include "demo.h"

#include <math.h>

static float scroll;
static float spin; // degrees
static PduiAnimatedBoxState box;
static int expanded;
static PduiWidget* view;

static void input(Demo* d) {
    spin += 1.5f;
    scroll += d->crank + (float)d->steps * 12.0f;

    if (d->pushed & kButtonA)
        expanded = !expanded;
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    float pulse = 0.8f + 0.3f * sinf((float)d->frame * 0.05f);
    PduiWidget* spin_row = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PDUI_CHILDREN(pdui_text(a, "Transform:", NULL),
            pdui_sized_box(a, 26.0f, 26.0f,
                pdui_center(a, pdui_transform(a, spin, pulse, pulse, pdui_image(a, d->icon)))),
            pdui_transform(a, -spin * 0.5f, 1.0f, 1.0f, pdui_text(a, "tilt", NULL))));

    PduiWidget* anim_panel
        = pdui_animated_box(a, &box, expanded ? 220.0f : 60.0f, expanded ? 34.0f : 14.0f, DEMO_DT,
            pdui_decorated_box(a,
                (PduiDecoration){
                    .has_fill = 1,
                    .fill = kColorBlack,
                    .corner_radius = 4.0f,
                },
                NULL));

    PduiWidget* body = pdui_padding(a, (PduiEdgeInsets){ .right = 8.0f },
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START,
                .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 7.0f,
            },
            PDUI_CHILDREN(
                pdui_paragraph(a,
                    "SingleChildScrollView: this whole column is one child on an unbounded "
                    "main axis. The crank or up/down scrolls the column.",
                    NULL),
                spin_row, pdui_text(a, "AnimatedBox (A toggles the target):", NULL), anim_panel,
                pdui_divider(a, 1.0f),
                pdui_dither_box(a, 0.25f, pdui_sized_box(a, PDUI_UNSET, 18.0f, NULL)),
                pdui_dither_box(a, 0.5f, pdui_sized_box(a, PDUI_UNSET, 18.0f, NULL)),
                pdui_dither_box(a, 0.75f, pdui_sized_box(a, PDUI_UNSET, 18.0f, NULL)),
                pdui_paragraph(a,
                    "The scrollbar is the same auto bar the ListView draws; "
                    "pdui_scroll_view_max_scroll clamps the offset after layout.",
                    NULL),
                pdui_text(a, "- end -", NULL))));

    view = pdui_single_child_scroll_view(a, PDUI_AXIS_VERTICAL, scroll, body);

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PDUI_CHILDREN(pdui_text(a, d->title, NULL), pdui_expanded(a, 1, view))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pdui_scroll_view_max_scroll(view));
}

const DemoPage page_motion
    = { .name = "scroll & motion", .input = input, .build = build, .after_layout = after_layout };
