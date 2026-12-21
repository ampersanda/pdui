// A standby screen: the logo bounces around like the one on a DVD player, and
// changes style at every wall. Any button or the crank wakes the demo.

#include "demo.h"

#include <math.h>

#define IDLE_FRAMES (int)(30.0f / DEMO_DT)
#define LOGO_WIDTH 112.0f
#define LOGO_HEIGHT 48.0f
#define CRANK_JITTER 1.0f // degrees per frame the sensor may drift at rest

static int idle; // frames since the last input

// Folds an ever-growing distance into back-and-forth travel over [0, range].
static float bounce(float distance, float range) {
    return range - fabsf(fmodf(distance, 2.0f * range) - range);
}

static PduiWidget* build_logo(PduiArena* a, LCDFont* font, int outlined) {
    PduiWidget* name = pdui_center(a,
        pdui_draw_mode(
            a, outlined ? kDrawModeFillWhite : kDrawModeFillBlack, pdui_text(a, "pdui", font)));
    return pdui_sized_box(a, LOGO_WIDTH, LOGO_HEIGHT,
        pdui_decorated_box(a,
            (PduiDecoration){
                .has_fill = !outlined,
                .fill = kColorWhite,
                .border_width = 3.0f,
                .border_color = kColorWhite,
                .corner_radius = 14.0f,
            },
            name));
}

int demo_standby(Demo* d) {
    int was_showing = idle >= IDLE_FRAMES;
    int active = (d->current | d->pushed) != 0 || fabsf(d->crank) > CRANK_JITTER;
    idle = active ? 0 : idle + 1;
    if (idle < IDLE_FRAMES) {
        if (was_showing) { // the input that wakes the demo does nothing else
            d->pushed = 0;
            d->steps = 0;
            d->crank = 0.0f;
        }
        return 0;
    }

    static LCDFont* font;
    if (font == NULL)
        font = d->pd->graphics->loadFont("/System/Fonts/Roobert-24-Medium.pft", NULL);

    float seconds = (float)(idle - IDLE_FRAMES) * DEMO_DT;
    float range_x = LCD_COLUMNS - LOGO_WIDTH;
    float range_y = LCD_ROWS - LOGO_HEIGHT;
    float x = 40.0f + seconds * 70.0f;
    float y = 20.0f + seconds * 53.0f;
    int walls = (int)(x / range_x) + (int)(y / range_y); // hit so far

    PduiArena* a = &d->arena;
    pdui_arena_reset(a);
    d->pd->graphics->clear(kColorBlack);
    pdui_render_frame(pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
                          PDUI_CHILDREN(pdui_positioned(a, bounce(x, range_x), bounce(y, range_y),
                              PDUI_UNSET, PDUI_UNSET, build_logo(a, font, walls % 2)))),
        d->pd);
    return 1;
}
