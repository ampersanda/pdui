// Page 7: option selectors and a text field.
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
static PuiTextFieldState name_field;

static void init(Demo* d) {
    (void)d;
    static char name[16] = "crank";
    pui_text_field_init(&name_field, name, sizeof(name));
}

static void input(Demo* d) {
    if (name_field.editing) {
        pui_text_field_handle(&name_field, d->current, d->pushed);
        d->pushed = 0;
        return;
    }
    if (d->pushed & kButtonUp)
        focus--;
    if (d->pushed & kButtonDown)
        focus++;
    focus = (focus < THEME) ? THEME : (focus > NAME) ? NAME : focus;
    static PuiCrankTicks crank;
    int steps = pui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);
    if (focus == NAME)
        return;
    int count = options[focus].count;
    int index = pui_option_selector_step(options[focus].index, count, d->pushed);
    options[focus].index = ((index + steps) % count + count) % count;
    d->pushed &= ~(kButtonLeft | kButtonRight);
}

static PuiWidget* build_row(PuiArena* a, const char* caption, PuiWidget* control) {
    return pui_row(a, (PuiFlexStyle){ .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER },
        PUI_CHILDREN(pui_sized_box(a, 70.0f, PUI_UNSET, pui_text(a, caption, NULL)),
            pui_expanded(a, 1, control)));
}

static PuiWidget* build_option(PuiArena* a, int i) {
    return build_row(a, options[i].caption,
        pui_option_selector(a, options[i].values[options[i].index], focus == i, NULL));
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    PuiWidget* title = pui_row(a, (PuiFlexStyle){ 0 },
        PUI_CHILDREN(pui_text(a, "OptionSelector + TextField", NULL), pui_spacer(a, 1),
            pui_text(a, d->number, NULL)));
    PuiWidget* name_row
        = build_row(a, "name", pui_text_field(a, &name_field, "tap to type", focus == NAME, NULL));
    if (name_field.editing) {
        // The keyboard covers the rest of the form.
        return pui_default_text_style(a, d->font,
            pui_stack(a, PUI_ALIGNMENT_TOP_LEFT,
                PUI_CHILDREN(pui_positioned_fill(a,
                                 pui_column(a,
                                     (PuiFlexStyle){
                                         .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                                         .spacing = 7.0f,
                                     },
                                     PUI_CHILDREN(title, name_row))),
                    pui_positioned(a, 0.0f, PUI_UNSET, 0.0f, 0.0f,
                        pui_text_field_keyboard(a, &name_field, d->font)))));
    }
    return pui_default_text_style(a, d->font,
        pui_column(a,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 7.0f,
            },
            PUI_CHILDREN(title, build_option(a, THEME), build_option(a, SPEED), name_row,
                pui_text(a, "up/down focus   left/right change   A edit name", NULL))));
}

const DemoPage page_input = { .init = init, .input = input, .build = build };
