// Widgets that only change how things are painted: CustomPaint, ClipRect,
// InvertBox, DrawMode, Stencil, Visibility, OffsetBox, Transform and
// RepaintBoundary.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// CustomPaint
// ---------------------------------------------------------------------------

PuiWidget* pui_custom_paint(PuiArena* arena, PuiCustomPaintFn fn, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_CUSTOM_PAINT, NULL);
    if (w == NULL)
        return NULL;
    w->as.custom_paint.fn = fn;
    w->as.custom_paint.userdata = userdata;
    return w;
}

void pui_layout_custom_paint(PuiWidget* w, PuiConstraints c) {
    w->size = pui_constraints_constrain(
        c, (PuiSize){ pui_fill(c.max_width, c.min_width), pui_fill(c.max_height, c.min_height) });
}

void pui_paint_custom_paint(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.custom_paint.fn == NULL)
        return;
    PuiRect bounds = { x, y, w->size.width, w->size.height };
    PuiClip clip = pui_push_clip(pd, bounds);
    w->as.custom_paint.fn(pd, bounds, w->as.custom_paint.userdata);
    pui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// ClipRect
// ---------------------------------------------------------------------------

PuiWidget* pui_clip_rect(PuiArena* arena, PuiWidget* child) {
    return pui_widget_alloc(arena, PUI_WIDGET_CLIP_RECT, child);
}

void pui_paint_clipped(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiClip clip = pui_push_clip(pd, (PuiRect){ x, y, w->size.width, w->size.height });
    pui_paint_children(w, pd, x, y);
    pui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// InvertBox
// ---------------------------------------------------------------------------

PuiWidget* pui_invert_box(PuiArena* arena, PuiWidget* child) {
    return pui_widget_alloc(arena, PUI_WIDGET_INVERT_BOX, child);
}

void pui_paint_invert_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    pui_paint_children(w, pd, x, y);
    PuiPixels r = pui_pixels(x, y, w->size);
    pd->graphics->fillRect(r.x, r.y, r.width, r.height, kColorXOR);
}

// ---------------------------------------------------------------------------
// DrawMode
// ---------------------------------------------------------------------------

PuiWidget* pui_draw_mode(PuiArena* arena, LCDBitmapDrawMode mode, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DRAW_MODE, child);
    if (w != NULL)
        w->as.draw_mode.mode = mode;
    return w;
}

void pui_paint_draw_mode(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(w->as.draw_mode.mode);
    pui_paint_children(w, pd, x, y);
    pd->graphics->setDrawMode(saved);
}

// ---------------------------------------------------------------------------
// Stencil
// ---------------------------------------------------------------------------

PuiWidget* pui_stencil(PuiArena* arena, LCDBitmap* stencil, int tile, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_STENCIL, child);
    if (w == NULL)
        return NULL;
    w->as.stencil.bitmap = stencil;
    w->as.stencil.tile = tile;
    return w;
}

void pui_paint_stencil(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->child == NULL)
        return;
    // The SDK anchors stencils to the drawing target, so the child gets a
    // target of its own.
    LCDBitmap* masked = pui_paint_to_bitmap(w->child, pd, w->as.stencil.bitmap, w->as.stencil.tile);
    if (masked == NULL) {
        pui_paint_children(w, pd, x, y);
        return;
    }
    pd->graphics->drawBitmap(masked, pui_px(x), pui_px(y), kBitmapUnflipped);
    pd->graphics->freeBitmap(masked);
}

// ---------------------------------------------------------------------------
// Visibility
// ---------------------------------------------------------------------------

PuiWidget* pui_visibility(PuiArena* arena, int visible, int maintain_size, PuiWidget* child) {
    if (visible)
        return child;
    return maintain_size ? pui_widget_alloc(arena, PUI_WIDGET_VISIBILITY, child) : NULL;
}

// ---------------------------------------------------------------------------
// OffsetBox and Transform
// ---------------------------------------------------------------------------

PuiWidget* pui_offset_box(PuiArena* arena, float dx, float dy, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_OFFSET_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.offset_box.dx = dx;
    w->as.offset_box.dy = dy;
    return w;
}

PuiWidget* pui_transform(
    PuiArena* arena, float angle, float scale_x, float scale_y, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TRANSFORM, child);
    if (w == NULL)
        return NULL;
    w->as.transform.angle = angle;
    w->as.transform.scale_x = scale_x;
    w->as.transform.scale_y = scale_y;
    return w;
}

void pui_paint_transform(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->child == NULL)
        return;
    float angle = w->as.transform.angle;
    float sx = w->as.transform.scale_x;
    float sy = w->as.transform.scale_y;
    int identity = (angle == 0.0f && sx == 1.0f && sy == 1.0f);
    // The SDK can only rotate bitmaps.
    LCDBitmap* picture = identity ? NULL : pui_paint_to_bitmap(w->child, pd, NULL, 0);
    if (picture == NULL) {
        pui_paint_children(w, pd, x, y);
        return;
    }
    pd->graphics->drawRotatedBitmap(picture, pui_px(x + w->size.width * 0.5f),
        pui_px(y + w->size.height * 0.5f), angle, 0.5f, 0.5f, sx, sy);
    pd->graphics->freeBitmap(picture);
}

// ---------------------------------------------------------------------------
// RepaintBoundary
// ---------------------------------------------------------------------------

PuiWidget* pui_repaint_boundary(
    PuiArena* arena, PuiRepaintCache* cache, int version, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_REPAINT_BOUNDARY, child);
    if (w == NULL)
        return NULL;
    w->as.repaint_boundary.cache = cache;
    w->as.repaint_boundary.version = version;
    return w;
}

void pui_repaint_cache_free(PuiRepaintCache* cache, PlaydateAPI* pd) {
    if (cache == NULL)
        return;
    if (cache->bitmap != NULL)
        pd->graphics->freeBitmap(cache->bitmap);
    *cache = (PuiRepaintCache){ 0 };
}

void pui_paint_repaint_boundary(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiRepaintCache* cache = w->as.repaint_boundary.cache;
    if (cache == NULL || w->child == NULL) {
        pui_paint_children(w, pd, x, y);
        return;
    }
    PuiPixels r = pui_pixels(0.0f, 0.0f, w->size);
    int version = w->as.repaint_boundary.version;
    if (cache->bitmap == NULL || cache->version != version || cache->width != r.width
        || cache->height != r.height) {
        pui_repaint_cache_free(cache, pd);
        *cache = (PuiRepaintCache){
            pui_paint_to_bitmap(w->child, pd, NULL, 0),
            version,
            r.width,
            r.height,
        };
    }
    if (cache->bitmap != NULL)
        pd->graphics->drawBitmap(cache->bitmap, pui_px(x), pui_px(y), kBitmapUnflipped);
    else
        pui_paint_children(w, pd, x, y);
}
