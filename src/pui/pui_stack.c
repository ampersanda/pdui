// Align, Center, Stack, Positioned, IndexedStack, PageView and Overlay.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Align
// ---------------------------------------------------------------------------

PuiWidget* pui_align(PuiArena* arena, PuiAlignment alignment, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ALIGN, child);
    if (w != NULL)
        w->as.align.alignment = alignment;
    return w;
}

PuiWidget* pui_center(PuiArena* arena, PuiWidget* child) {
    return pui_align(arena, PUI_ALIGNMENT_CENTER, child);
}

void pui_layout_align(PuiWidget* w, PuiConstraints c) {
    PuiSize content = { 0.0f, 0.0f };
    if (w->child != NULL)
        content = pui_layout(w->child, pui_constraints_loose(c.max_width, c.max_height));
    w->size = pui_constraints_constrain(c,
        (PuiSize){ pui_fill(c.max_width, content.width), pui_fill(c.max_height, content.height) });
    if (w->child != NULL)
        pui_place_aligned(w->child, w->size, w->as.align.alignment);
}

// ---------------------------------------------------------------------------
// Stack
// ---------------------------------------------------------------------------

PuiWidget* pui_stack(
    PuiArena* arena, PuiAlignment alignment, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_STACK, children, count);
    if (w != NULL)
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

// One axis of a Positioned child: `near` and `far` are its distances from the
// two edges of a stack `extent` px long.
static void pui_positioned_range(float near, float far, float extent, float* min, float* max) {
    *min = 0.0f;
    *max = extent;
    if (near >= 0.0f && far >= 0.0f)
        *min = *max = fmaxf(extent - near - far, 0.0f);
}
static float pui_positioned_start(
    float near, float far, float extent, float size, float alignment) {
    if (near >= 0.0f)
        return near;
    if (far >= 0.0f)
        return extent - far - size;
    return (extent - size) * alignment;
}

static void pui_layout_positioned(PuiWidget* child, PuiSize box, PuiAlignment alignment) {
    float left = child->as.positioned.left;
    float top = child->as.positioned.top;
    float right = child->as.positioned.right;
    float bottom = child->as.positioned.bottom;
    PuiConstraints c;
    pui_positioned_range(left, right, box.width, &c.min_width, &c.max_width);
    pui_positioned_range(top, bottom, box.height, &c.min_height, &c.max_height);
    PuiSize size = pui_layout(child, c);
    child->rel_x = pui_positioned_start(left, right, box.width, size.width, alignment.x);
    child->rel_y = pui_positioned_start(top, bottom, box.height, size.height, alignment.y);
}

void pui_layout_stack(PuiWidget* w, PuiConstraints c) {
    PuiConstraints loose = pui_constraints_loose(c.max_width, c.max_height);
    PuiSize largest = { 0.0f, 0.0f };
    int sized = 0;
    for (int i = 0; i < w->count; i++) {
        if (w->children[i]->kind == PUI_WIDGET_POSITIONED)
            continue;
        PuiSize size = pui_layout(w->children[i], loose);
        largest.width = fmaxf(largest.width, size.width);
        largest.height = fmaxf(largest.height, size.height);
        sized = 1;
    }
    if (!sized)
        largest = (PuiSize){ pui_fill(c.max_width, 0.0f), pui_fill(c.max_height, 0.0f) };
    w->size = pui_constraints_constrain(c, largest);
    for (int i = 0; i < w->count; i++) {
        if (w->children[i]->kind == PUI_WIDGET_POSITIONED)
            pui_layout_positioned(w->children[i], w->size, w->as.stack.alignment);
        else
            pui_place_aligned(w->children[i], w->size, w->as.stack.alignment);
    }
}

// ---------------------------------------------------------------------------
// IndexedStack
// ---------------------------------------------------------------------------

PuiWidget* pui_indexed_stack(
    PuiArena* arena, int index, PuiAlignment alignment, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_INDEXED_STACK, children, count);
    if (w == NULL)
        return NULL;
    w->as.indexed_stack.index = index;
    w->as.indexed_stack.alignment = alignment;
    return w;
}

void pui_layout_indexed_stack(PuiWidget* w, PuiConstraints c) {
    PuiSize largest = { 0.0f, 0.0f };
    for (int i = 0; i < w->count; i++) {
        PuiSize size = pui_layout(w->children[i], pui_constraints_loose(c.max_width, c.max_height));
        largest.width = fmaxf(largest.width, size.width);
        largest.height = fmaxf(largest.height, size.height);
    }
    w->size = pui_constraints_constrain(c, largest);
    for (int i = 0; i < w->count; i++)
        pui_place_aligned(w->children[i], w->size, w->as.indexed_stack.alignment);
}

// ---------------------------------------------------------------------------
// PageView
// ---------------------------------------------------------------------------

PuiWidget* pui_page_view(PuiArena* arena, float position, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_PAGE_VIEW, children, count);
    if (w != NULL)
        w->as.page_view.position = position;
    return w;
}

void pui_layout_page_view(PuiWidget* w, PuiConstraints c) {
    PuiSize page = { pui_fill(c.max_width, 0.0f), pui_fill(c.max_height, 0.0f) };
    for (int i = 0; i < w->count; i++) {
        pui_layout(w->children[i], pui_constraints_tight(page.width, page.height));
        w->children[i]->rel_x = ((float)i - w->as.page_view.position) * page.width;
    }
    w->size = pui_constraints_constrain(c, page);
}

// ---------------------------------------------------------------------------
// Overlay
// ---------------------------------------------------------------------------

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

void pui_layout_overlay(PuiWidget* w, PuiConstraints c) {
    pui_layout_child_or_min(w, c);
    w->size = pui_constraints_constrain(c,
        (PuiSize){ pui_fill(c.max_width, w->size.width), pui_fill(c.max_height, w->size.height) });
    PuiWidget* dialog = w->as.overlay.dialog;
    if (dialog != NULL) {
        pui_layout(dialog, pui_constraints_loose(w->size.width, w->size.height));
        pui_place_aligned(dialog, w->size, w->as.overlay.alignment);
    }
}

void pui_paint_overlay(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    pui_paint_children(w, pd, x, y);
    const PuiWidget* dialog = w->as.overlay.dialog;
    if (dialog == NULL)
        return;
    if (w->as.overlay.has_scrim) {
        PuiPixels r = pui_pixels(x, y, w->size);
        pd->graphics->fillRect(r.x, r.y, r.width, r.height, w->as.overlay.scrim);
    }
    pui_paint(dialog, pd, x + dialog->rel_x, y + dialog->rel_y);
}
