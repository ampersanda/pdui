// Interaction: Button (GestureDetector analog), Checkbox, Radio, Slider,
// press dispatch, focus traversal (linear and spatial), and the d-pad
// key-repeat helper.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

PuiWidget* pui_button(
    PuiArena* arena, int focused, PuiOnPress on_press, void* userdata, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_BUTTON, child);
    if (w == NULL)
        return NULL;
    w->as.button.focused = focused;
    w->as.button.on_press = on_press;
    w->as.button.userdata = userdata;
    return w;
}

void pui_paint_button(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.button.focused)
        pd->graphics->drawRoundRect((int)x, (int)y, (int)(widget->size.width + 0.5f),
            (int)(widget->size.height + 0.5f), 3, 2, kColorBlack);
}

// ---------------------------------------------------------------------------
// Checkbox / Radio (composition over Button)
// ---------------------------------------------------------------------------

// Shared checkbox/radio glyph: 12x12 outline, 6x6 fill when on.
static PuiWidget* pui_toggle_glyph(
    PuiArena* arena, int on, float outer_radius, float inner_radius) {
    PuiWidget* fill = NULL;
    if (on)
        fill = pui_center(arena,
            pui_sized_box(arena, 6.0f, 6.0f,
                pui_decorated_box(arena,
                    (PuiDecoration){
                        .has_fill = 1, .fill = kColorBlack, .corner_radius = inner_radius },
                    NULL)));
    return pui_decorated_box(arena,
        (PuiDecoration){
            .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = outer_radius },
        pui_sized_box(arena, 12.0f, 12.0f, fill));
}

static PuiWidget* pui_toggle(PuiArena* arena, int on, int focused, PuiOnPress on_press,
    void* userdata, PuiWidget* label, float outer_radius, float inner_radius) {
    return pui_button(arena, focused, on_press, userdata,
        pui_padding_all(arena, 3.0f,
            pui_row(arena,
                (PuiFlexStyle){
                    .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
                    .spacing = 6.0f,
                },
                PUI_CHILDREN(pui_toggle_glyph(arena, on, outer_radius, inner_radius), label))));
}

PuiWidget* pui_checkbox(PuiArena* arena, int checked, int focused, PuiOnPress on_toggle,
    void* userdata, PuiWidget* label) {
    return pui_toggle(arena, checked, focused, on_toggle, userdata, label, 2.0f, 0.0f);
}

PuiWidget* pui_radio(PuiArena* arena, int selected, int focused, PuiOnPress on_select,
    void* userdata, PuiWidget* label) {
    return pui_toggle(arena, selected, focused, on_select, userdata, label, 6.0f, 3.0f);
}

// ---------------------------------------------------------------------------
// TabBar (composition over Button)
// ---------------------------------------------------------------------------

// Arena-allocated per-tab trampoline: PuiOnPress carries one pointer, the
// tab callback needs (index, userdata).
typedef struct {
    PuiOnSelect fn;
    void* userdata;
    int index;
} PuiTabThunk;

static void pui_tab_pressed(void* userdata) {
    const PuiTabThunk* t = (const PuiTabThunk*)userdata;
    if (t->fn != NULL)
        t->fn(t->index, t->userdata);
}

PuiWidget* pui_tab_bar(PuiArena* arena, const char* const* labels, int count, int active,
    PuiOnSelect on_select, void* userdata) {
    if (labels == NULL || count <= 0)
        return NULL;
    if (count > 8)
        count = 8;
    PuiWidget* tabs[8];
    for (int i = 0; i < count; i++) {
        PuiTabThunk* t = (PuiTabThunk*)pui_arena_alloc(arena, sizeof(PuiTabThunk));
        if (t == NULL)
            return NULL;
        t->fn = on_select;
        t->userdata = userdata;
        t->index = i;
        // The label sits on 3px of bottom padding; the active tab pins a 2px
        // underline (stretched to the label width) into that space.
        PuiWidget* label = pui_padding(
            arena, (PuiEdgeInsets){ .bottom = 3.0f }, pui_text(arena, labels[i], NULL));
        PuiWidget* content = label;
        if (i == active)
            content = pui_stack(arena, PUI_ALIGNMENT_TOP_LEFT,
                PUI_CHILDREN(label,
                    pui_positioned(arena, 0.0f, PUI_UNSET, 0.0f, 0.0f,
                        pui_sized_box(
                            arena, PUI_UNSET, 2.0f, pui_colored_box(arena, kColorBlack, NULL)))));
        tabs[i] = pui_button(arena, 0, pui_tab_pressed, t, pui_padding_all(arena, 3.0f, content));
    }
    return pui_row(arena,
        (PuiFlexStyle){ .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN, .spacing = 6.0f }, tabs, count);
}

// ---------------------------------------------------------------------------
// Slider
// ---------------------------------------------------------------------------

PuiWidget* pui_slider(PuiArena* arena, float value, int focused) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SLIDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.slider.value = pui_clampf(value, 0.0f, 1.0f);
    w->as.slider.focused = focused;
    return w;
}

void pui_layout_slider(PuiWidget* widget, PuiConstraints constraints) {
    float w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 120.0f;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ w, 16.0f });
}

void pui_paint_slider(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const float r = 6.0f; // thumb radius
    float w = widget->size.width;
    float cy = y + widget->size.height * 0.5f;
    if (w > 2.0f * r)
        pd->graphics->fillRect(
            (int)(x + r), (int)(cy - 1.0f), (int)(w - 2.0f * r + 0.5f), 2, kColorBlack);
    float cx = x + r + widget->as.slider.value * (w - 2.0f * r);
    int ex = (int)(cx - r);
    int ey = (int)(cy - r);
    int d = (int)(2.0f * r);
    pd->graphics->fillEllipse(ex, ey, d, d, 0.0f, 0.0f, kColorWhite);
    pd->graphics->drawEllipse(ex, ey, d, d, 2, 0.0f, 0.0f, kColorBlack);
    if (widget->as.slider.focused)
        pd->graphics->fillEllipse(
            (int)(cx - 3.0f), (int)(cy - 3.0f), 6, 6, 0.0f, 0.0f, kColorBlack);
}

// ---------------------------------------------------------------------------
// OptionSelector
// ---------------------------------------------------------------------------

PuiWidget* pui_option_selector(PuiArena* arena, const char* label, int focused, LCDFont* font) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_OPTION_SELECTOR, NULL);
    if (w == NULL)
        return NULL;
    w->as.option_selector.label = label;
    w->as.option_selector.len = (label != NULL) ? strlen(label) : 0;
    w->as.option_selector.font = font;
    w->as.option_selector.focused = focused;
    return w;
}

int pui_option_selector_step(int index, int count, PDButtons pushed) {
    if (count <= 0)
        return 0;
    if (pushed & kButtonLeft)
        index--;
    if (pushed & kButtonRight)
        index++;
    return (index % count + count) % count;
}

// Horizontal room the arrows and their gaps take out of the label space.
#define PUI_OPT_CHROME 44.0f

void pui_layout_option_selector(PuiWidget* widget, PuiConstraints constraints) {
    if (widget->as.option_selector.font == NULL)
        widget->as.option_selector.font = pui_ambient_font;
    float h = 20.0f;
    float label_w = 0.0f;
    LCDFont* font = widget->as.option_selector.font;
    if (pui_pd != NULL && font != NULL) {
        h = (float)pui_pd->graphics->getFontHeight(font) + 6.0f;
        if (widget->as.option_selector.label != NULL)
            label_w = (float)pui_pd->graphics->getTextWidth(font, widget->as.option_selector.label,
                widget->as.option_selector.len, kUTF8Encoding, 0);
    }
    float w
        = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : label_w + PUI_OPT_CHROME;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ w, h });
}

void pui_paint_option_selector(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    float w = widget->size.width;
    float h = widget->size.height;
    float cy = y + h * 0.5f;
    // Arrow heads, 7px deep, pointing outward.
    pd->graphics->fillTriangle((int)(x + 11.0f), (int)(cy - 5.0f), (int)(x + 11.0f),
        (int)(cy + 5.0f), (int)(x + 4.0f), (int)cy, kColorBlack);
    pd->graphics->fillTriangle((int)(x + w - 11.0f), (int)(cy - 5.0f), (int)(x + w - 11.0f),
        (int)(cy + 5.0f), (int)(x + w - 4.0f), (int)cy, kColorBlack);
    LCDFont* font = widget->as.option_selector.font;
    if (widget->as.option_selector.label != NULL && font != NULL) {
        pd->graphics->setFont(font);
        float tw = (float)pd->graphics->getTextWidth(font, widget->as.option_selector.label,
            widget->as.option_selector.len, kUTF8Encoding, 0);
        float th = (float)pd->graphics->getFontHeight(font);
        pd->graphics->drawText(widget->as.option_selector.label, widget->as.option_selector.len,
            kUTF8Encoding, (int)(x + (w - tw) * 0.5f), (int)(cy - th * 0.5f));
    }
    if (widget->as.option_selector.focused)
        pd->graphics->drawRoundRect(
            (int)x, (int)y, (int)(w + 0.5f), (int)(h + 0.5f), 3, 2, kColorBlack);
}

// ---------------------------------------------------------------------------
// Press dispatch
// ---------------------------------------------------------------------------

int pui_dispatch_press(const PuiWidget* root, PDButtons pushed) {
    if (root == NULL || (pushed & kButtonA) == 0)
        return 0;
    if (root->kind == PUI_WIDGET_BUTTON && root->as.button.focused
        && root->as.button.on_press != NULL) {
        root->as.button.on_press(root->as.button.userdata);
        return 1;
    }
    // Multi-child kinds carry their arrays in the union; everything else
    // recurses through `child`.
    PuiWidget* const* children = NULL;
    int n = 0;
    switch (root->kind) {
    case PUI_WIDGET_FLEX:
        children = root->as.flex.children;
        n = root->as.flex.count;
        break;
    case PUI_WIDGET_WRAP:
        children = root->as.wrap.children;
        n = root->as.wrap.count;
        break;
    case PUI_WIDGET_STACK:
        children = root->as.stack.children;
        n = root->as.stack.count;
        break;
    case PUI_WIDGET_LIST_VIEW:
        children = root->as.list_view.children;
        n = root->as.list_view.count;
        break;
    case PUI_WIDGET_GRID_VIEW:
        children = root->as.grid_view.children;
        n = root->as.grid_view.count;
        break;
    case PUI_WIDGET_INDEXED_STACK: {
        // Only the visible page receives presses.
        int idx = root->as.indexed_stack.index;
        if (idx >= 0 && idx < root->as.indexed_stack.count)
            return pui_dispatch_press(root->as.indexed_stack.children[idx], pushed);
        return 0;
    }
    case PUI_WIDGET_LIST_VIEW_BUILDER:
        for (int i = 0; i < root->as.list_view_builder.visible_count; i++) {
            if (root->as.list_view_builder.visible[i] != NULL
                && pui_dispatch_press(root->as.list_view_builder.visible[i], pushed))
                return 1;
        }
        return 0;
    case PUI_WIDGET_GRID_VIEW_BUILDER:
        for (int i = 0; i < root->as.grid_view_builder.visible_count; i++) {
            if (root->as.grid_view_builder.visible[i] != NULL
                && pui_dispatch_press(root->as.grid_view_builder.visible[i], pushed))
                return 1;
        }
        return 0;
    case PUI_WIDGET_SECTION_VIEW:
        for (const PuiSectionNode* n2 = root->as.section_view->visible; n2 != NULL; n2 = n2->next) {
            if (pui_dispatch_press(n2->widget, pushed))
                return 1;
        }
        return 0;
    case PUI_WIDGET_PAGE_VIEW:
        // Presses go to the page nearest the current position.
        if (root->as.page_view.count > 0)
            return pui_dispatch_press(
                root->as.page_view.children[pui_page_view_nearest(root)], pushed);
        return 0;
    case PUI_WIDGET_OVERLAY:
        // An open dialog captures all input.
        if (root->as.overlay.dialog != NULL)
            return pui_dispatch_press(root->as.overlay.dialog, pushed);
        return (root->child != NULL) ? pui_dispatch_press(root->child, pushed) : 0;
    case PUI_WIDGET_VISIBILITY:
        return 0; // this kind only exists while hidden — its buttons are inert
    default:
        return (root->child != NULL) ? pui_dispatch_press(root->child, pushed) : 0;
    }
    for (int i = 0; i < n; i++) {
        if (pui_dispatch_press(children[i], pushed))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Focus traversal
// ---------------------------------------------------------------------------

static void pui_focus_walk(PuiWidget* w, int target, int* counter) {
    if (w == NULL)
        return;
    switch (w->kind) {
    case PUI_WIDGET_BUTTON:
        w->as.button.focused = (*counter == target);
        (*counter)++;
        pui_focus_walk(w->child, target, counter);
        return;
    case PUI_WIDGET_FLEX:
        for (int i = 0; i < w->as.flex.count; i++)
            pui_focus_walk(w->as.flex.children[i], target, counter);
        return;
    case PUI_WIDGET_WRAP:
        for (int i = 0; i < w->as.wrap.count; i++)
            pui_focus_walk(w->as.wrap.children[i], target, counter);
        return;
    case PUI_WIDGET_STACK:
        for (int i = 0; i < w->as.stack.count; i++)
            pui_focus_walk(w->as.stack.children[i], target, counter);
        return;
    case PUI_WIDGET_LIST_VIEW:
        for (int i = 0; i < w->as.list_view.count; i++)
            pui_focus_walk(w->as.list_view.children[i], target, counter);
        return;
    case PUI_WIDGET_GRID_VIEW:
        for (int i = 0; i < w->as.grid_view.count; i++)
            pui_focus_walk(w->as.grid_view.children[i], target, counter);
        return;
    case PUI_WIDGET_INDEXED_STACK: {
        int idx = w->as.indexed_stack.index;
        if (idx >= 0 && idx < w->as.indexed_stack.count)
            pui_focus_walk(w->as.indexed_stack.children[idx], target, counter);
        return;
    }
    case PUI_WIDGET_PAGE_VIEW:
        if (w->as.page_view.count > 0)
            pui_focus_walk(w->as.page_view.children[pui_page_view_nearest(w)], target, counter);
        return;
    case PUI_WIDGET_OVERLAY:
        if (w->as.overlay.dialog != NULL) {
            int dead = 0; // clear body focus without consuming indices
            pui_focus_walk(w->child, -1, &dead);
            pui_focus_walk(w->as.overlay.dialog, target, counter);
        } else {
            pui_focus_walk(w->child, target, counter);
        }
        return;
    case PUI_WIDGET_LIST_VIEW_BUILDER:
    case PUI_WIDGET_GRID_VIEW_BUILDER:
    case PUI_WIDGET_SECTION_VIEW:
        return; // items don't exist until layout; builder sets focus itself
    case PUI_WIDGET_VISIBILITY:
        return; // hidden subtree: unreachable, consumes no indices
    default:
        pui_focus_walk(w->child, target, counter);
        return;
    }
}

int pui_focus_apply(PuiWidget* root, int index) {
    int count = 0;
    pui_focus_walk(root, index, &count);
    return count;
}

// ---------------------------------------------------------------------------
// Spatial focus navigation
//
// Walks the same reachable set as pui_focus_walk, but with layout geometry:
// origins accumulate rel_x/rel_y down the tree (valid after pui_layout), so
// each button gets an absolute rect. Two passes over the tree: find the rect
// of the currently focused index, then score every other button against it.
// ---------------------------------------------------------------------------

typedef void (*PuiButtonVisit)(const PuiWidget* btn, PuiRect rect, int index, void* ctx);

static void pui_button_walk(
    const PuiWidget* w, float ox, float oy, PuiButtonVisit visit, void* ctx, int* counter) {
    if (w == NULL)
        return;
    switch (w->kind) {
    case PUI_WIDGET_BUTTON:
        visit(w, (PuiRect){ ox, oy, w->size.width, w->size.height }, *counter, ctx);
        (*counter)++;
        if (w->child != NULL)
            pui_button_walk(
                w->child, ox + w->child->rel_x, oy + w->child->rel_y, visit, ctx, counter);
        return;
    case PUI_WIDGET_FLEX:
        for (int i = 0; i < w->as.flex.count; i++) {
            const PuiWidget* ch = w->as.flex.children[i];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_WRAP:
        for (int i = 0; i < w->as.wrap.count; i++) {
            const PuiWidget* ch = w->as.wrap.children[i];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_STACK:
        for (int i = 0; i < w->as.stack.count; i++) {
            const PuiWidget* ch = w->as.stack.children[i];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_LIST_VIEW:
        for (int i = 0; i < w->as.list_view.count; i++) {
            const PuiWidget* ch = w->as.list_view.children[i];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_GRID_VIEW:
        for (int i = 0; i < w->as.grid_view.count; i++) {
            const PuiWidget* ch = w->as.grid_view.children[i];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_INDEXED_STACK: {
        int idx = w->as.indexed_stack.index;
        if (idx >= 0 && idx < w->as.indexed_stack.count) {
            const PuiWidget* ch = w->as.indexed_stack.children[idx];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    }
    case PUI_WIDGET_PAGE_VIEW:
        if (w->as.page_view.count > 0) {
            const PuiWidget* ch = w->as.page_view.children[pui_page_view_nearest(w)];
            pui_button_walk(ch, ox + ch->rel_x, oy + ch->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_OVERLAY:
        if (w->as.overlay.dialog != NULL) {
            const PuiWidget* d = w->as.overlay.dialog;
            pui_button_walk(d, ox + d->rel_x, oy + d->rel_y, visit, ctx, counter);
        } else if (w->child != NULL) {
            pui_button_walk(
                w->child, ox + w->child->rel_x, oy + w->child->rel_y, visit, ctx, counter);
        }
        return;
    case PUI_WIDGET_LIST_VIEW_BUILDER:
    case PUI_WIDGET_GRID_VIEW_BUILDER:
    case PUI_WIDGET_SECTION_VIEW:
        return; // parity with pui_focus_walk: builder items aren't indexed
    case PUI_WIDGET_VISIBILITY:
        return;
    default:
        if (w->child != NULL)
            pui_button_walk(
                w->child, ox + w->child->rel_x, oy + w->child->rel_y, visit, ctx, counter);
        return;
    }
}

typedef struct {
    int target;
    int found;
    PuiRect rect;
} PuiFindCtx;

static void pui_focus_find_visit(const PuiWidget* btn, PuiRect rect, int index, void* ctx) {
    (void)btn;
    PuiFindCtx* f = (PuiFindCtx*)ctx;
    if (index == f->target) {
        f->rect = rect;
        f->found = 1;
    }
}

typedef struct {
    float from_x; // center of the currently focused button
    float from_y;
    int self;
    PDButtons dir;
    int best;
    float best_score;
} PuiMoveCtx;

static void pui_focus_move_visit(const PuiWidget* btn, PuiRect rect, int index, void* ctx) {
    (void)btn;
    PuiMoveCtx* m = (PuiMoveCtx*)ctx;
    if (index == m->self)
        return;
    float dx = (rect.x + rect.width * 0.5f) - m->from_x;
    float dy = (rect.y + rect.height * 0.5f) - m->from_y;
    float primary, orth;
    if (m->dir & kButtonUp) {
        primary = -dy;
        orth = fabsf(dx);
    } else if (m->dir & kButtonDown) {
        primary = dy;
        orth = fabsf(dx);
    } else if (m->dir & kButtonLeft) {
        primary = -dx;
        orth = fabsf(dy);
    } else {
        primary = dx;
        orth = fabsf(dy);
    }
    if (primary <= 0.5f)
        return; // not in that direction
    // Nearest along the pressed axis wins; off-axis drift is penalized so a
    // button straight ahead beats a closer diagonal one.
    float score = primary + 2.0f * orth;
    if (m->best < 0 || score < m->best_score) {
        m->best = index;
        m->best_score = score;
    }
}

int pui_focus_move(PuiWidget* root, int index, PDButtons dir) {
    if (root == NULL || (dir & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight)) == 0)
        return index;
    PuiFindCtx find = { .target = index, .found = 0 };
    int counter = 0;
    pui_button_walk(root, 0.0f, 0.0f, pui_focus_find_visit, &find, &counter);
    if (!find.found)
        return index;
    PuiMoveCtx move = {
        .from_x = find.rect.x + find.rect.width * 0.5f,
        .from_y = find.rect.y + find.rect.height * 0.5f,
        .self = index,
        .dir = dir,
        .best = -1,
        .best_score = 0.0f,
    };
    counter = 0;
    pui_button_walk(root, 0.0f, 0.0f, pui_focus_move_visit, &move, &counter);
    return (move.best >= 0) ? move.best : index;
}

// ---------------------------------------------------------------------------
// D-pad key repeat
// ---------------------------------------------------------------------------

int pui_repeat_step(PuiRepeat* r, int held) {
    if (!held) {
        r->frames = 0;
        return 0;
    }
    r->frames++;
    if (r->frames == 1)
        return 1; // immediate response on press
    if (r->frames < 18)
        return 0; // initial hold delay (~350ms at 50fps)
    int interval = (r->frames < 68) ? 5 : 2; // accelerate after ~1s of repeats
    return ((r->frames - 18) % interval) == 0;
}
