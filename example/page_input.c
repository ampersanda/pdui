// Option selectors and a text field.
// Up/down move focus, left/right and the crank change the focused option, A
// edits the name. Left/right turn the page from the name field.

#include "demo.h"

#define OPTIONS_MAX 4

static struct {
    const char* caption;
    const char* values[OPTIONS_MAX];
    int count;
    int index;
} options[] = {
    { "theme", { "light", "dark", "dither" }, 3, 0 },
    { "speed", { "slow", "normal", "fast", "turbo" }, 4, 0 },
};

enum { THEME, SPEED, NAME }; // focus order
static int focus;
static PduiTextFieldState name_field;

static void init(Demo* d) {
    (void)d;
    static char name[16] = "crank";
    pdui_text_field_init(&name_field, name, sizeof(name));
}

static void input(Demo* d) {
    if (name_field.editing) {
        pdui_text_field_handle(&name_field, d->current, d->pushed);
        d->pushed = 0;
        return;
    }

    if (d->pushed & kButtonUp)
        focus--;

    if (d->pushed & kButtonDown)
        focus++;
    focus = (focus < THEME) ? THEME : (focus > NAME) ? NAME : focus;
    static PduiCrankTicks crank;
    int steps = pdui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);

    if (focus == NAME)
        return;
    int count = options[focus].count;
    int index = pdui_option_selector_step(options[focus].index, count, d->pushed);
    options[focus].index = ((index + steps) % count + count) % count;
    d->pushed &= ~(kButtonLeft | kButtonRight);
}

static PduiWidget* build_row(PduiArena* a, const char* caption, PduiWidget* control) {
    return pdui_row(a, (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER },
        PDUI_CHILDREN(pdui_sized_box(a, 70.0f, PDUI_UNSET, pdui_text(a, caption, NULL)),
            pdui_expanded(a, 1, control)));
}

static PduiWidget* build_option(PduiArena* a, int i) {
    return build_row(a, options[i].caption,
        pdui_option_selector(a, options[i].values[options[i].index], focus == i, NULL));
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    PduiWidget* title = pdui_row(a, (PduiFlexStyle){ 0 },
        PDUI_CHILDREN(pdui_text(a, "OptionSelector + TextField", NULL), pdui_spacer(a, 1),
            pdui_text(a, d->title, NULL)));
    PduiWidget* name_row
        = build_row(a, "name", pdui_text_field(a, &name_field, "tap to type", focus == NAME, NULL));

    if (name_field.editing) {
        // The keyboard covers the rest of the form.
        return pdui_default_text_style(a, d->font,
            pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
                PDUI_CHILDREN(pdui_positioned_fill(a,
                                  pdui_column(a,
                                      (PduiFlexStyle){
                                          .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                                          .spacing = 7.0f,
                                      },
                                      PDUI_CHILDREN(title, name_row))),
                    pdui_positioned(a, 0.0f, PDUI_UNSET, 0.0f, 0.0f,
                        pdui_text_field_keyboard(a, &name_field, d->font)))));
    }

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 7.0f,
            },
            PDUI_CHILDREN(title, build_option(a, THEME), build_option(a, SPEED), name_row,
                pdui_text(a, "up/down focus   left/right change   A edit name", NULL))));
}

const DemoPage page_input = { .init = init, .input = input, .build = build };
