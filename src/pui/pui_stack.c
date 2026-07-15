// Stacking & positioning: Align, Center, Stack, Positioned, IndexedStack,
// PageView, Overlay.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Constructors
// ---------------------------------------------------------------------------

PuiWidget* pui_align(PuiArena* arena, PuiAlignment alignment, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ALIGN, child);
    if (w == NULL)
        return NULL;
    w->as.align.alignment = alignment;
    return w;
}

PuiWidget* pui_center(PuiArena* arena, PuiWidget* child) {
    return pui_align(arena, PUI_ALIGNMENT_CENTER, child);
}

PuiWidget* pui_stack(
    PuiArena* arena, PuiAlignment alignment, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_STACK, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.stack.children);
    if (kept < 0)
        return NULL;
    w->as.stack.count = kept;
    w->as.stack.alignment = alignment;
    return w;
}

PuiWidget* pui_positioned(
    PuiArena* arena, float left, float top, float right, float bottom, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_POSITIONED, child);
    if (w == NULL)
        return NULL;
    w->as.positioned.left = left;
    w->as.positioned.top = top;
    w->as.positioned.right = right;
    w->as.positioned.bottom = bottom;
    return w;
}

PuiWidget* pui_positioned_fill(PuiArena* arena, PuiWidget* child) {
    return pui_positioned(arena, 0.0f, 0.0f, 0.0f, 0.0f, child);
}

PuiWidget* pui_indexed_stack(
    PuiArena* arena, int index, PuiAlignment alignment, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_INDEXED_STACK, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.indexed_stack.children);
    if (kept < 0)
        return NULL;
    w->as.indexed_stack.count = kept;
    w->as.indexed_stack.index = index;
    w->as.indexed_stack.alignment = alignment;
    return w;
}

PuiWidget* pui_page_view(PuiArena* arena, float position, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PAGE_VIEW, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.page_view.children);
    if (kept < 0)
        return NULL;
    w->as.page_view.count = kept;
    w->as.page_view.position = position;
    return w;
}

// Index of the page nearest to the current position (press/focus target).
int pui_page_view_nearest(const PuiWidget* w) {
    int idx = (int)(w->as.page_view.position + 0.5f);
    if (idx < 0)
        idx = 0;
    if (idx >= w->as.page_view.count)
        idx = w->as.page_view.count - 1;
    return idx;
}

PuiWidget* pui_overlay(PuiArena* arena, PuiWidget* body, PuiWidget* dialog, PuiAlignment alignment,
    LCDColor scrim, int has_scrim) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_OVERLAY, body);
    if (w == NULL)
        return NULL;
    w->as.overlay.dialog = dialog;
    w->as.overlay.alignment = alignment;
    w->as.overlay.scrim = scrim;
    w->as.overlay.has_scrim = has_scrim;
    return w;
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pui_layout_align(PuiWidget* widget, PuiConstraints constraints) {
    float own_w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f;
    float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : 0.0f;
    if (widget->child != NULL) {
        PuiConstraints loose = { 0.0f, constraints.max_width, 0.0f, constraints.max_height };
        PuiSize cs = pui_layout(widget->child, loose);
        // Shrink-wrap the child on unbounded axes.
        if (constraints.max_width >= PUI_INFINITY)
            own_w = cs.width;
        if (constraints.max_height >= PUI_INFINITY)
            own_h = cs.height;
        widget->size = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
        widget->child->rel_x = (widget->size.width - cs.width) * widget->as.align.alignment.x;
        widget->child->rel_y = (widget->size.height - cs.height) * widget->as.align.alignment.y;
    } else {
        widget->size = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
    }
}

void pui_layout_stack(PuiWidget* widget, PuiConstraints c) {
    PuiWidget** children = widget->as.stack.children;
    int n = widget->as.stack.count;
    PuiAlignment al = widget->as.stack.alignment;

    // Pass 1: non-positioned children get loose constraints; the biggest one
    // sets the Stack's size. All-positioned → expand to the incoming max.
    PuiConstraints loose = { 0.0f, c.max_width, 0.0f, c.max_height };
    float big_w = 0.0f;
    float big_h = 0.0f;
    int non_positioned = 0;
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        if (ch->kind == PUI_WIDGET_POSITIONED)
            continue;
        PuiSize s = pui_layout(ch, loose);
        non_positioned++;
        if (s.width > big_w)
            big_w = s.width;
        if (s.height > big_h)
            big_h = s.height;
    }
    if (non_positioned == 0) {
        big_w = (c.max_width < PUI_INFINITY) ? c.max_width : 0.0f;
        big_h = (c.max_height < PUI_INFINITY) ? c.max_height : 0.0f;
    }
    PuiSize own = pui_constraints_constrain(c, (PuiSize){ big_w, big_h });
    widget->size = own;

    // Pass 2: place everything now that the Stack's size is known.
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        if (ch->kind != PUI_WIDGET_POSITIONED) {
            ch->rel_x = (own.width - ch->size.width) * al.x;
            ch->rel_y = (own.height - ch->size.height) * al.y;
            continue;
        }
        float l = ch->as.positioned.left;
        float t = ch->as.positioned.top;
        float r = ch->as.positioned.right;
        float b = ch->as.positioned.bottom;
        PuiConstraints pc = { 0.0f, own.width, 0.0f, own.height };
        if (l >= 0.0f && r >= 0.0f) {
            float tw = own.width - l - r;
            if (tw < 0.0f)
                tw = 0.0f;
            pc.min_width = tw;
            pc.max_width = tw;
        }
        if (t >= 0.0f && b >= 0.0f) {
            float th = own.height - t - b;
            if (th < 0.0f)
                th = 0.0f;
            pc.min_height = th;
            pc.max_height = th;
        }
        PuiSize s = pui_layout(ch, pc);
        ch->rel_x = (l >= 0.0f) ? l
            : (r >= 0.0f)       ? own.width - r - s.width
                                : (own.width - s.width) * al.x;
        ch->rel_y = (t >= 0.0f) ? t
            : (b >= 0.0f)       ? own.height - b - s.height
                                : (own.height - s.height) * al.y;
    }
}

void pui_layout_indexed_stack(PuiWidget* widget, PuiConstraints constraints) {
    // Same sizing as Stack's non-positioned pass: loose children, biggest
    // wins, all placed by alignment (only `index` paints).
    PuiWidget** children = widget->as.indexed_stack.children;
    int n = widget->as.indexed_stack.count;
    PuiAlignment al = widget->as.indexed_stack.alignment;
    PuiConstraints loose = { 0.0f, constraints.max_width, 0.0f, constraints.max_height };
    float big_w = 0.0f;
    float big_h = 0.0f;
    for (int i = 0; i < n; i++) {
        PuiSize s = pui_layout(children[i], loose);
        if (s.width > big_w)
            big_w = s.width;
        if (s.height > big_h)
            big_h = s.height;
    }
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ big_w, big_h });
    for (int i = 0; i < n; i++) {
        children[i]->rel_x = (widget->size.width - children[i]->size.width) * al.x;
        children[i]->rel_y = (widget->size.height - children[i]->size.height) * al.y;
    }
}

void pui_layout_page_view(PuiWidget* widget, PuiConstraints constraints) {
    float W = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f;
    float H = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : 0.0f;
    PuiConstraints cc = pui_constraints_tight(W, H);
    for (int i = 0; i < widget->as.page_view.count; i++) {
        PuiWidget* ch = widget->as.page_view.children[i];
        pui_layout(ch, cc);
        ch->rel_x = ((float)i - widget->as.page_view.position) * W;
        ch->rel_y = 0.0f;
    }
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ W, H });
}

void pui_layout_overlay(PuiWidget* widget, PuiConstraints constraints) {
    PuiSize body_size = { constraints.min_width, constraints.min_height };
    if (widget->child != NULL) {
        body_size = pui_layout(widget->child, constraints);
        widget->child->rel_x = 0.0f;
        widget->child->rel_y = 0.0f;
    }
    float own_w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : body_size.width;
    float own_h
        = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : body_size.height;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
    PuiWidget* dialog = widget->as.overlay.dialog;
    if (dialog != NULL) {
        PuiSize ds
            = pui_layout(dialog, pui_constraints_loose(widget->size.width, widget->size.height));
        dialog->rel_x = (widget->size.width - ds.width) * widget->as.overlay.alignment.x;
        dialog->rel_y = (widget->size.height - ds.height) * widget->as.overlay.alignment.y;
    }
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

void pui_paint_stack(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    for (int i = 0; i < widget->as.stack.count; i++) {
        const PuiWidget* ch = widget->as.stack.children[i];
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
}

void pui_paint_indexed_stack(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    int idx = widget->as.indexed_stack.index;
    if (idx >= 0 && idx < widget->as.indexed_stack.count) {
        const PuiWidget* ch = widget->as.indexed_stack.children[idx];
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
}

void pui_paint_page_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    float W = widget->size.width;
    pui_push_clip(pd, (PuiRect){ x, y, W, widget->size.height });
    for (int i = 0; i < widget->as.page_view.count; i++) {
        const PuiWidget* ch = widget->as.page_view.children[i];
        if (ch->rel_x + ch->size.width <= 0.0f || ch->rel_x >= W)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_pop_clip(pd);
}

void pui_paint_overlay(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x, y);
    const PuiWidget* dialog = widget->as.overlay.dialog;
    if (dialog != NULL) {
        if (widget->as.overlay.has_scrim)
            pd->graphics->fillRect((int)x, (int)y, (int)(widget->size.width + 0.5f),
                (int)(widget->size.height + 0.5f), widget->as.overlay.scrim);
        pui_paint(dialog, pd, x + dialog->rel_x, y + dialog->rel_y);
    }
}
