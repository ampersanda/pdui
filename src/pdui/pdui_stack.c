// Align, Center, Stack, Positioned, IndexedStack, PageView and Overlay.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// Align
// ---------------------------------------------------------------------------

PduiWidget* pdui_align(PduiArena* arena, PduiAlignment alignment, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_ALIGN, child);

    if (w != NULL)
        w->as.align.alignment = alignment;

    return w;
}

PduiWidget* pdui_center(PduiArena* arena, PduiWidget* child) {
    return pdui_align(arena, PDUI_ALIGNMENT_CENTER, child);
}

void pdui_layout_align(PduiWidget* w, PduiConstraints c) {
    PduiSize content = { 0.0f, 0.0f };

    if (w->child != NULL)
        content = pdui_layout(w->child, pdui_constraints_loose(c.max_width, c.max_height));
    w->size = pdui_constraints_constrain(c,
        (PduiSize){
            pdui_fill(c.max_width, content.width), pdui_fill(c.max_height, content.height) });

    if (w->child != NULL)
        pdui_place_aligned(w->child, w->size, w->as.align.alignment);
}

// ---------------------------------------------------------------------------
// Stack
// ---------------------------------------------------------------------------

PduiWidget* pdui_stack(
    PduiArena* arena, PduiAlignment alignment, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_STACK, children, count);

    if (w != NULL)
        w->as.stack.alignment = alignment;

    return w;
}

PduiWidget* pdui_positioned(
    PduiArena* arena, float left, float top, float right, float bottom, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_POSITIONED, child);

    if (w == NULL)
        return NULL;
    w->as.positioned.left = left;
    w->as.positioned.top = top;
    w->as.positioned.right = right;
    w->as.positioned.bottom = bottom;

    return w;
}

PduiWidget* pdui_positioned_fill(PduiArena* arena, PduiWidget* child) {
    return pdui_positioned(arena, 0.0f, 0.0f, 0.0f, 0.0f, child);
}

// One axis of a Positioned child: `near` and `far` are its distances from the
// two edges of a stack `extent` px long.
static void pdui_positioned_range(float near, float far, float extent, float* min, float* max) {
    *min = 0.0f;
    *max = extent;

    if (near >= 0.0f && far >= 0.0f)
        *min = *max = fmaxf(extent - near - far, 0.0f);
}
static float pdui_positioned_start(
    float near, float far, float extent, float size, float alignment) {
    if (near >= 0.0f)
        return near;

    if (far >= 0.0f)
        return extent - far - size;

    return (extent - size) * alignment;
}

static void pdui_layout_positioned(PduiWidget* child, PduiSize box, PduiAlignment alignment) {
    float left = child->as.positioned.left;
    float top = child->as.positioned.top;
    float right = child->as.positioned.right;
    float bottom = child->as.positioned.bottom;
    PduiConstraints c;
    pdui_positioned_range(left, right, box.width, &c.min_width, &c.max_width);
    pdui_positioned_range(top, bottom, box.height, &c.min_height, &c.max_height);
    PduiSize size = pdui_layout(child, c);
    child->rel_x = pdui_positioned_start(left, right, box.width, size.width, alignment.x);
    child->rel_y = pdui_positioned_start(top, bottom, box.height, size.height, alignment.y);
}

void pdui_layout_stack(PduiWidget* w, PduiConstraints c) {
    PduiConstraints loose = pdui_constraints_loose(c.max_width, c.max_height);
    PduiSize largest = { 0.0f, 0.0f };
    int sized = 0;
    for (int i = 0; i < w->count; i++) {
        if (w->children[i]->kind == PDUI_WIDGET_POSITIONED)
            continue;
        PduiSize size = pdui_layout(w->children[i], loose);
        largest.width = fmaxf(largest.width, size.width);
        largest.height = fmaxf(largest.height, size.height);
        sized = 1;
    }

    if (!sized)
        largest = (PduiSize){ pdui_fill(c.max_width, 0.0f), pdui_fill(c.max_height, 0.0f) };
    w->size = pdui_constraints_constrain(c, largest);
    for (int i = 0; i < w->count; i++) {
        if (w->children[i]->kind == PDUI_WIDGET_POSITIONED)
            pdui_layout_positioned(w->children[i], w->size, w->as.stack.alignment);
        else
            pdui_place_aligned(w->children[i], w->size, w->as.stack.alignment);
    }
}

// ---------------------------------------------------------------------------
// IndexedStack
// ---------------------------------------------------------------------------

PduiWidget* pdui_indexed_stack(
    PduiArena* arena, int index, PduiAlignment alignment, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_INDEXED_STACK, children, count);

    if (w == NULL)
        return NULL;
    w->as.stack.index = index;
    w->as.stack.alignment = alignment;

    return w;
}

// ---------------------------------------------------------------------------
// PageView
// ---------------------------------------------------------------------------

PduiWidget* pdui_page_view(
    PduiArena* arena, float position, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_PAGE_VIEW, children, count);

    if (w != NULL)
        w->as.page_view.position = position;

    return w;
}

void pdui_layout_page_view(PduiWidget* w, PduiConstraints c) {
    PduiSize page = { pdui_fill(c.max_width, 0.0f), pdui_fill(c.max_height, 0.0f) };
    for (int i = 0; i < w->count; i++) {
        pdui_layout(w->children[i], pdui_constraints_tight(page.width, page.height));
        w->children[i]->rel_x = ((float)i - w->as.page_view.position) * page.width;
    }
    w->size = pdui_constraints_constrain(c, page);
}

// ---------------------------------------------------------------------------
// Overlay
// ---------------------------------------------------------------------------

PduiWidget* pdui_overlay(PduiArena* arena, PduiWidget* body, PduiWidget* dialog,
    PduiAlignment alignment, LCDColor scrim, int has_scrim) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_OVERLAY, body);

    if (w == NULL)
        return NULL;
    w->as.overlay.dialog = dialog;
    w->as.overlay.alignment = alignment;
    w->as.overlay.scrim = scrim;
    w->as.overlay.has_scrim = has_scrim;

    return w;
}

void pdui_layout_overlay(PduiWidget* w, PduiConstraints c) {
    pdui_layout_child_or_min(w, c);
    w->size = pdui_constraints_constrain(c,
        (PduiSize){
            pdui_fill(c.max_width, w->size.width), pdui_fill(c.max_height, w->size.height) });
    PduiWidget* dialog = w->as.overlay.dialog;

    if (dialog != NULL) {
        pdui_layout(dialog, pdui_constraints_loose(w->size.width, w->size.height));
        pdui_place_aligned(dialog, w->size, w->as.overlay.alignment);
    }
}

void pdui_paint_overlay(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    pdui_paint_children(w, pd, x, y);
    const PduiWidget* dialog = w->as.overlay.dialog;

    if (dialog == NULL)
        return;

    if (w->as.overlay.has_scrim) {
        PduiPixels r = pdui_pixels(x, y, w->size);
        pd->graphics->fillRect(r.x, r.y, r.width, r.height, w->as.overlay.scrim);
    }
    pdui_paint(dialog, pd, x + dialog->rel_x, y + dialog->rel_y);
}
