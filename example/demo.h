// Shared by the demo pages. main.c owns the page table, the page turns and
// the dialog; each page_*.c owns its own state.

#ifndef DEMO_H
#define DEMO_H

#include "pd_api.h"
#include "pdui.h"

#define DEMO_DT 0.02f // seconds per frame, at 50 fps
#define DEMO_CRANK_TICKS 12 // selection steps per crank revolution

typedef struct {
    PlaydateAPI* pd;
    PduiArena arena; // reset every frame
    LCDFont* font;
    LCDBitmap* icon;
    LCDBitmap* panel; // nine-patch source, 5 px slices
    int frame;
    float time; // seconds
    const char* title; // "pdui 1/10 - name", for the page being built

    // Input. A page clears the presses it uses; what is left over turns the
    // page (left/right) or toggles the dialog (B).
    PDButtons current;
    PDButtons pushed;
    int steps; // down minus up, with key repeat
    float crank; // degrees since the last frame
} Demo;

// Every hook but `build` may be NULL.
typedef struct {
    const char* name; // shown in the title
    void (*init)(Demo* d);
    void (*input)(Demo* d); // only while the page is showing without a dialog
    PduiWidget* (*build)(Demo* d); // every frame while showing
    void (*after_layout)(Demo* d, PduiWidget* root); // likewise
    const int* focus; // for pdui_focus_apply, when the page uses it
} DemoPage;

extern const DemoPage page_core;
extern const DemoPage page_extras;
extern const DemoPage page_builder;
extern const DemoPage page_controls;
extern const DemoPage page_scene;
extern const DemoPage page_tabs;
extern const DemoPage page_input;
extern const DemoPage page_motion;
extern const DemoPage page_media;
extern const DemoPage page_synth;
extern const DemoPage page_system;

// Turns the page by left/right presses.
void demo_turn_page(PDButtons pushed);

// Takes the d-pad presses for demo_move_focus.
PDButtons demo_take_dpad(Demo* d);

// Moves `focus` by position on screen. Walking off the left or right edge
// turns the page.
void demo_move_focus(PduiWidget* root, int* focus, PDButtons dir);

// A short, rate-limited tick.
void demo_bump(Demo* d);

// Clamps to [0, max], with a bump when the crank pushed past either end.
float demo_clamp_scroll(Demo* d, float value, float max);

// Draws the standby screen after 30 s without input. Returns 1 when it drew the
// frame. Swallows the input that ends it.
int demo_standby(Demo* d);

#endif // DEMO_H
