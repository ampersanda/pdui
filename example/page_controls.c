// Slider, progress bar, fitted images, inversion and focus.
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

static PduiWidget* target(PduiArena* a, const char* label) {
    return pdui_button(a, 0, target_pressed, (void*)(uintptr_t)label,
        pdui_padding_all(a, 4.0f, pdui_text(a, label, NULL)));
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    static PduiAnim anim;

    if (pdui_anim_done(&anim))
        pdui_anim_start(&anim, 3.0f);
    float progress = pdui_ease_in_out_quad(pdui_anim_tick(&anim, DEMO_DT));

    PduiWidget* slider_row = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PDUI_CHILDREN(pdui_text(a, "crank", NULL), pdui_expanded(a, 1, pdui_slider(a, value, 1)),
            pdui_text(a, pdui_arena_printf(a, "%d%%", (int)(value * 100.0f + 0.5f)), NULL)));

    PduiWidget* progress_row = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PDUI_CHILDREN(
            pdui_text(a, "anim", NULL), pdui_expanded(a, 1, pdui_progress_bar(a, progress))));

    static const PduiBoxFit fit_modes[3] = { PDUI_FIT_CONTAIN, PDUI_FIT_COVER, PDUI_FIT_FILL };
    PduiWidget* fits[3];
    for (int i = 0; i < 3; i++)
        fits[i] = pdui_decorated_box(a,
            (PduiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pdui_sized_box(
                a, 44.0f, 18.0f, pdui_fitted_box(a, fit_modes[i], pdui_image(a, d->icon))));
    PduiWidget* fit_row = pdui_sized_box(a, PDUI_UNSET, 20.0f,
        pdui_row(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .spacing = 6.0f,
            },
            PDUI_CHILDREN(pdui_text(a, "fit", NULL), pdui_vertical_divider(a, 1.0f), fits[0],
                fits[1], fits[2])));

    int hot = (d->frame / 40) % 3;
    static const char* cell[3] = { "inv a", "inv b", "inv c" };
    PduiWidget* invs[3];
    for (int i = 0; i < 3; i++) {
        PduiWidget* c = pdui_padding_all(a, 3.0f, pdui_text(a, cell[i], NULL));
        invs[i] = (i == hot) ? pdui_invert_box(a, c) : c;
    }
    PduiWidget* invert_row
        = pdui_row(a, (PduiFlexStyle){ .spacing = 4.0f }, PDUI_CHILDREN(invs[0], invs[1], invs[2]));

    PduiWidget* row1 = pdui_row(a, (PduiFlexStyle){ .spacing = 8.0f },
        PDUI_CHILDREN(target(a, "alpha"), target(a, "beta"), target(a, "gamma")));
    PduiWidget* row2 = pdui_row(a, (PduiFlexStyle){ .spacing = 8.0f },
        PDUI_CHILDREN(pdui_button(a, 0, visibility_toggled, NULL,
                          pdui_padding_all(a, 4.0f, pdui_text(a, visible ? "hide" : "show", NULL))),
            target(a, "delta")));

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 3.0f,
            },
            PDUI_CHILDREN(pdui_text(a, d->title, NULL), slider_row, progress_row,
                pdui_divider(a, 1.0f), fit_row, invert_row,
                pdui_visibility(
                    a, visible, 1, pdui_text(a, "Visibility: hidden keeps this gap", NULL)),
                pdui_divider(a, 1.0f), row1, row2,
                pdui_center(a,
                    pdui_text(a,
                        (pressed == NULL) ? "d-pad moves focus"
                                          : pdui_arena_printf(a, "pressed %s", pressed),
                        NULL)))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)d;
    demo_move_focus(root, &focus, dpad);
    dpad = 0;
}

const DemoPage page_controls = { .name = "controls & focus",
    .input = input,
    .build = build,
    .after_layout = after_layout,
    .focus = &focus };
