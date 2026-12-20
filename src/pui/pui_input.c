// Presses, focus, key repeat and crank steps.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Presses
// ---------------------------------------------------------------------------

int pui_dispatch_press(const PuiWidget* root, PDButtons pushed) {
    if (root == NULL || (pushed & kButtonA) == 0)
        return 0;
    if (root->kind == PUI_WIDGET_BUTTON && root->as.button.focused
        && root->as.button.on_press != NULL) {
        root->as.button.on_press(root->as.button.userdata);
        return 1;
    }
    PuiChildren children = pui_reachable_children(root);
    for (int i = 0; i < children.count; i++) {
        if (pui_dispatch_press(children.list[i], pushed))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Focus
// ---------------------------------------------------------------------------

typedef void (*PuiButtonVisit)(PuiWidget* button, PuiRect rect, int index, void* ctx);

// Widgets built during layout do not exist yet when focus is applied, so
// counting them afterwards would shift every index.
static int pui_builds_in_layout(const PuiWidget* w) {
    return w->kind == PUI_WIDGET_LAYOUT_BUILDER
        || ((w->kind == PUI_WIDGET_GRID_VIEW || w->kind == PUI_WIDGET_SECTION_VIEW)
            && w->as.scroll.arena != NULL);
}

// Visits every Button in focus order. `rect` is valid after layout. Buttons
// covered by a dialog have no place in that order and get index -1.
static void pui_visit_buttons(
    PuiWidget* w, float x, float y, int* counter, PuiButtonVisit visit, void* ctx) {
    if (w == NULL)
        return;
    if (w->kind == PUI_WIDGET_BUTTON)
        visit(w, (PuiRect){ x, y, w->size.width, w->size.height },
            (counter != NULL) ? (*counter)++ : -1, ctx);
    if (pui_builds_in_layout(w))
        return;
    if (w->kind == PUI_WIDGET_OVERLAY && w->as.overlay.dialog != NULL)
        pui_visit_buttons(w->child, x, y, NULL, visit, ctx);
    PuiChildren children = pui_reachable_children(w);
    for (int i = 0; i < children.count; i++) {
        PuiWidget* child = children.list[i];
        pui_visit_buttons(child, x + child->rel_x, y + child->rel_y, counter, visit, ctx);
    }
}

static void pui_focus_stamp(PuiWidget* button, PuiRect rect, int index, void* ctx) {
    (void)rect;
    button->as.button.focused = (index >= 0 && index == *(const int*)ctx);
}

int pui_focus_apply(PuiWidget* root, int index) {
    int count = 0;
    pui_visit_buttons(root, 0.0f, 0.0f, &count, pui_focus_stamp, &index);
    return count;
}

typedef struct {
    int from;
    int found;
    float x; // center of the button moved from
    float y;
    PDButtons dir;
    int best;
    float best_score;
} PuiFocusMove;

static void pui_focus_find(PuiWidget* button, PuiRect rect, int index, void* ctx) {
    (void)button;
    PuiFocusMove* m = (PuiFocusMove*)ctx;
    if (index < 0 || index != m->from)
        return;
    m->found = 1;
    m->x = rect.x + rect.width * 0.5f;
    m->y = rect.y + rect.height * 0.5f;
}

static void pui_focus_score(PuiWidget* button, PuiRect rect, int index, void* ctx) {
    (void)button;
    PuiFocusMove* m = (PuiFocusMove*)ctx;
    if (index < 0 || index == m->from)
        return;
    float dx = rect.x + rect.width * 0.5f - m->x;
    float dy = rect.y + rect.height * 0.5f - m->y;
    int vertical = (m->dir & (kButtonUp | kButtonDown)) != 0;
    int backward = (m->dir & kButtonUp) || (!vertical && (m->dir & kButtonLeft));
    float ahead = (vertical ? dy : dx) * (backward ? -1.0f : 1.0f);
    float aside = fabsf(vertical ? dx : dy);
    if (ahead <= 0.5f)
        return;
    // Sideways distance costs double, so a button straight ahead beats a
    // closer diagonal one.
    float score = ahead + 2.0f * aside;
    if (m->best < 0 || score < m->best_score) {
        m->best = index;
        m->best_score = score;
    }
}

int pui_focus_move(PuiWidget* root, int index, PDButtons dir) {
    if ((dir & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight)) == 0)
        return index;
    PuiFocusMove move = { .from = index, .dir = dir, .best = -1 };
    int counter = 0;
    pui_visit_buttons(root, 0.0f, 0.0f, &counter, pui_focus_find, &move);
    if (!move.found)
        return index;
    counter = 0;
    pui_visit_buttons(root, 0.0f, 0.0f, &counter, pui_focus_score, &move);
    return (move.best >= 0) ? move.best : index;
}

// ---------------------------------------------------------------------------
// Held buttons and the crank
// ---------------------------------------------------------------------------

int pui_repeat_step(PuiRepeat* r, int held) {
    const int delay = 18; // frames until repeats start
    const int speed_up = 68; // frames until they get faster
    if (!held) {
        r->frames = 0;
        return 0;
    }
    r->frames++;
    if (r->frames < delay)
        return r->frames == 1;
    return (r->frames - delay) % ((r->frames < speed_up) ? 5 : 2) == 0;
}

int pui_crank_ticks(PuiCrankTicks* state, float crank_change, int ticks_per_revolution) {
    if (ticks_per_revolution <= 0)
        return 0;
    float tick = 360.0f / (float)ticks_per_revolution;
    state->degrees += crank_change;
    int steps = (int)(state->degrees / tick);
    state->degrees -= (float)steps * tick;
    return steps;
}
