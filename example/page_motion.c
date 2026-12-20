// Page 8: one long scrolling column, with transforms and an animated box.
// The crank and up/down scroll, A resizes the box.

#include "demo.h"

#include <math.h>

static float scroll;
static float spin; // degrees
static PuiAnimatedBoxState box;
static int expanded;
static PuiWidget* view;

static void input(Demo* d) {
    spin += 1.5f;
    scroll += d->crank + (float)d->steps * 12.0f;
    if (d->pushed & kButtonA)
        expanded = !expanded;
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    float pulse = 0.8f + 0.3f * sinf((float)d->frame * 0.05f);
    PuiWidget* spin_row = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_text(a, "Transform:", NULL),
            pui_sized_box(a, 26.0f, 26.0f,
                pui_center(a, pui_transform(a, spin, pulse, pulse, pui_image(a, d->icon)))),
            pui_transform(a, -spin * 0.5f, 1.0f, 1.0f, pui_text(a, "tilt", NULL))));

    PuiWidget* anim_panel
        = pui_animated_box(a, &box, expanded ? 220.0f : 60.0f, expanded ? 34.0f : 14.0f, DEMO_DT,
            pui_decorated_box(a,
                (PuiDecoration){
                    .has_fill = 1,
                    .fill = kColorBlack,
                    .corner_radius = 4.0f,
                },
                NULL));

    PuiWidget* body = pui_padding(a, (PuiEdgeInsets){ .right = 8.0f },
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
                .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 7.0f,
            },
            PUI_CHILDREN(
                pui_paragraph(a,
                    "SingleChildScrollView: this whole column is one child on an unbounded "
                    "main axis - crank or up/down scrolls it.",
                    NULL),
                spin_row, pui_text(a, "AnimatedBox (A toggles the target):", NULL), anim_panel,
                pui_divider(a, 1.0f),
                pui_dither_box(a, 0.25f, pui_sized_box(a, PUI_UNSET, 18.0f, NULL)),
                pui_dither_box(a, 0.5f, pui_sized_box(a, PUI_UNSET, 18.0f, NULL)),
                pui_dither_box(a, 0.75f, pui_sized_box(a, PUI_UNSET, 18.0f, NULL)),
                pui_paragraph(a,
                    "The scrollbar is the same auto bar the ListView draws; "
                    "pui_scroll_view_max_scroll clamps the offset after layout.",
                    NULL),
                pui_text(a, "- end -", NULL))));

    view = pui_single_child_scroll_view(a, PUI_AXIS_VERTICAL, scroll, body);
    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_text(a, pui_arena_printf(a, "%s - scroll & motion", d->number), NULL),
                pui_expanded(a, 1, view))));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pui_scroll_view_max_scroll(view));
}

const DemoPage page_motion = { .input = input, .build = build, .after_layout = after_layout };
