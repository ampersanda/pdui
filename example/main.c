// pdui demo: pages of widgets. Each page_*.c lists its own controls.
// Left/right turn the page, B opens a dialog. 30 idle seconds start the standby.

#include "demo.h"

#include <stdio.h>

static const DemoPage* const pages[] = {
    &page_core,
    &page_extras,
    &page_builder,
    &page_controls,
    &page_scene,
    &page_tabs,
    &page_input,
    &page_motion,
    &page_media,
    &page_system,
};
#define PAGES ((int)(sizeof(pages) / sizeof(pages[0])))

static Demo demo;
static char titles[PAGES][96];
static int page;
static int dialog_open;
static PDSynth* bump_synth;
static int bump_cooldown; // frames until the next bump may play

// ---------------------------------------------------------------------------
// Shared by the pages
// ---------------------------------------------------------------------------

void demo_turn_page(PDButtons pushed) {
    if ((pushed & kButtonLeft) && page > 0)
        page--;
    if ((pushed & kButtonRight) && page < PAGES - 1)
        page++;
}

PDButtons demo_take_dpad(Demo* d) {
    PDButtons dpad = d->pushed & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight);
    d->pushed &= ~dpad;
    return dpad;
}

void demo_move_focus(PduiWidget* root, int* focus, PDButtons dir) {
    int next = pdui_focus_move(root, *focus, dir);
    if (next == *focus)
        demo_turn_page(dir);
    *focus = next;
}

void demo_bump(Demo* d) {
    if (bump_cooldown > 0 || bump_synth == NULL)
        return;
    d->pd->sound->synth->playNote(bump_synth, 180.0f, 0.35f, 0.03f, 0);
    bump_cooldown = 6;
}

float demo_clamp_scroll(Demo* d, float value, float max) {
    float clamped = (value < 0.0f) ? 0.0f : (value > max) ? max : value;
    if ((value < clamped && d->crank < -0.5f) || (value > clamped && d->crank > 0.5f))
        demo_bump(d);
    return clamped;
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

static void dialog_ok(void* userdata) {
    (void)userdata;
    dialog_open = 0;
}

static PduiWidget* build_dialog(Demo* d) {
    PduiArena* a = &d->arena;
    if (!dialog_open)
        return NULL;
    return pdui_sized_box(a, 240.0f, PDUI_UNSET,
        pdui_nine_patch(a, d->panel, pdui_edge_insets_all(5.0f),
            pdui_padding_all(a, 6.0f,
                pdui_column(a,
                    (PduiFlexStyle){
                        .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START,
                        .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                        .spacing = 6.0f,
                    },
                    PDUI_CHILDREN(
                        pdui_paragraph(
                            a, "Overlay dialog: captures focus and presses while open.", d->font),
                        pdui_button(a, 0, dialog_ok, NULL,
                            pdui_padding_all(a, 4.0f, pdui_text(a, "OK", d->font))))))));
}

static void read_input(Demo* d) {
    static PduiRepeat up;
    static PduiRepeat down;
    d->pd->system->getButtonState(&d->current, &d->pushed, NULL);
    // A tap released between two polls only shows up in `pushed`.
    PDButtons held = d->current | d->pushed;
    d->steps = pdui_repeat_step(&down, (held & kButtonDown) != 0)
        - pdui_repeat_step(&up, (held & kButtonUp) != 0);
    d->crank = d->pd->system->getCrankChange();
}

static int update(void* userdata) {
    Demo* d = (Demo*)userdata;
    d->frame++;
    d->time = (float)d->frame * DEMO_DT;
    if (bump_cooldown > 0)
        bump_cooldown--;

    read_input(d);
    if (demo_standby(d))
        return 1;
    if (!dialog_open && pages[page]->input != NULL)
        pages[page]->input(d);
    if (d->pushed & kButtonB)
        dialog_open = !dialog_open;
    if (!dialog_open)
        demo_turn_page(d->pushed);

    d->pd->graphics->clear(kColorWhite);
    pdui_arena_reset(&d->arena);
    d->title = titles[page];
    static LCDPattern scrim = {
        // a checkerboard, then its mask
        0xAA,
        0x55,
        0xAA,
        0x55,
        0xAA,
        0x55,
        0xAA,
        0x55,
        0xFF,
        0xFF,
        0xFF,
        0xFF,
        0xFF,
        0xFF,
        0xFF,
        0xFF,
    };
    const DemoPage* shown = pages[page];
    PduiWidget* body = pdui_padding_all(&d->arena, 8.0f, shown->build(d));
    PduiWidget* root = pdui_overlay(
        &d->arena, body, build_dialog(d), PDUI_ALIGNMENT_CENTER, (LCDColor)(uintptr_t)scrim, 1);

    if (dialog_open)
        pdui_focus_apply(root, 0);
    else if (shown->focus != NULL)
        pdui_focus_apply(root, *shown->focus);

    pdui_render_frame(root, d->pd);
    pdui_dispatch_press(root, d->pushed);
    if (shown->after_layout != NULL)
        shown->after_layout(d, root);
    d->pd->system->drawFPS(0, 0);
    return 1;
}

// ---------------------------------------------------------------------------
// Startup
// ---------------------------------------------------------------------------

static void init(PlaydateAPI* pd) {
    static uint8_t arena_buffer[96 * 1024];
    Demo* d = &demo;
    d->pd = pd;
    pdui_init(pd);
    pdui_arena_init(&d->arena, arena_buffer, sizeof(arena_buffer));

    const char* err = NULL;
    d->font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
    if (d->font == NULL)
        pd->system->error("couldn't load font: %s", err);

    d->icon = pd->graphics->newBitmap(16, 16, kColorBlack);
    pd->graphics->pushContext(d->icon);
    pd->graphics->fillEllipse(2, 2, 12, 12, 0.0f, 360.0f, kColorWhite);
    pd->graphics->popContext();

    d->panel = pd->graphics->newBitmap(16, 16, kColorWhite);
    pd->graphics->pushContext(d->panel);
    pd->graphics->drawRoundRect(0, 0, 16, 16, 4, 2, kColorBlack);
    pd->graphics->popContext();

    bump_synth = pd->sound->synth->newSynth();
    pd->sound->synth->setWaveform(bump_synth, kWaveformSquare);

    for (int i = 0; i < PAGES; i++) {
        const char* name = pages[i]->name;
        snprintf(titles[i], sizeof(titles[i]), "pdui %d/%d%s%s", i + 1, PAGES, name ? " - " : "",
            name ? name : "");
        if (pages[i]->init != NULL)
            pages[i]->init(d);
    }
    pd->system->setUpdateCallback(update, d);
    pd->display->setRefreshRate(1.0f / DEMO_DT);
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI* pd, PDSystemEvent event, uint32_t arg) {
    (void)arg;
    if (event == kEventInit)
        init(pd);
    return 0;
}
