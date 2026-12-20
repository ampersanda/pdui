// Page 4: slider, progress bar, fitted images, inversion and focus.
// The crank moves the slider, the d-pad moves focus, A presses.

#include "demo.h"

static float value = 0.5f;
static int visible = 1;
static const char* pressed;
static int focus;
static PDButtons dpad;

static void input(Demo* d) {
    value = demo_clamp_scroll(d, value + d->crank / 270.0f, 1.0f);
    dpad = demo_take_dpad(d);
}

static void target_pressed(void* userdata) {
    pressed = (const char*)userdata;
}

static void visibility_toggled(void* userdata) {
    (void)userdata;
    visible = !visible;
}

static PuiWidget* target(PuiArena* a, const char* label) {
    return pui_button(a, 0, target_pressed, (void*)(uintptr_t)label,
        pui_padding_all(a, 4.0f, pui_text(a, label, NULL)));
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    static PuiAnim anim;
    if (pui_anim_done(&anim))
        pui_anim_start(&anim, 3.0f);
    float progress = pui_ease_in_out_quad(pui_anim_tick(&anim, DEMO_DT));

    PuiWidget* slider_row = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(a, "crank", NULL), pui_expanded(a, 1, pui_slider(a, value, 1)),
            pui_text(a, pui_arena_printf(a, "%d%%", (int)(value * 100.0f + 0.5f)), NULL)));

    PuiWidget* progress_row = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(a, "anim", NULL), pui_expanded(a, 1, pui_progress_bar(a, progress))));

    static const PuiBoxFit fit_modes[3] = { PUI_FIT_CONTAIN, PUI_FIT_COVER, PUI_FIT_FILL };
    PuiWidget* fits[3];
    for (int i = 0; i < 3; i++)
        fits[i] = pui_decorated_box(a,
            (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pui_sized_box(a, 44.0f, 18.0f, pui_fitted_box(a, fit_modes[i], pui_image(a, d->icon))));
    PuiWidget* fit_row = pui_sized_box(a, PUI_UNSET, 20.0f,
        pui_row(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(pui_text(a, "fit", NULL), pui_vertical_divider(a, 1.0f), fits[0], fits[1],
                fits[2])));

    int hot = (d->frame / 40) % 3;
    static const char* cell[3] = { "inv a", "inv b", "inv c" };
    PuiWidget* invs[3];
    for (int i = 0; i < 3; i++) {
        PuiWidget* c = pui_padding_all(a, 3.0f, pui_text(a, cell[i], NULL));
        invs[i] = (i == hot) ? pui_invert_box(a, c) : c;
    }
    PuiWidget* invert_row
        = pui_row(a, (PuiFlexStyle){ .spacing = 4.0f }, PUI_CHILDREN(invs[0], invs[1], invs[2]));

    PuiWidget* row1 = pui_row(a, (PuiFlexStyle){ .spacing = 8.0f },
        PUI_CHILDREN(target(a, "alpha"), target(a, "beta"), target(a, "gamma")));
    PuiWidget* row2 = pui_row(a, (PuiFlexStyle){ .spacing = 8.0f },
        PUI_CHILDREN(pui_button(a, 0, visibility_toggled, NULL,
                         pui_padding_all(a, 4.0f, pui_text(a, visible ? "hide" : "show", NULL))),
            target(a, "delta")));

    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 3.0f,
            },
            PUI_CHILDREN(pui_text(a, pui_arena_printf(a, "%s - controls & focus", d->number), NULL),
                slider_row, progress_row, pui_divider(a, 1.0f), fit_row, invert_row,
                pui_visibility(
                    a, visible, 1, pui_text(a, "Visibility: hidden keeps this gap", NULL)),
                pui_divider(a, 1.0f), row1, row2,
                pui_center(a,
                    pui_text(a,
                        (pressed == NULL) ? "d-pad moves focus"
                                          : pui_arena_printf(a, "pressed %s", pressed),
                        NULL)))));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)d;
    demo_move_focus(root, &focus, dpad);
    dpad = 0;
}

const DemoPage page_controls
    = { .input = input, .build = build, .after_layout = after_layout, .focus = &focus };
