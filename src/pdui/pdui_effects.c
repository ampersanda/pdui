// Widgets that only change how things are painted: CustomPaint, ClipRect,
// InvertBox, DrawMode, Stencil, Visibility, OffsetBox, Transform and
// RepaintBoundary.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// CustomPaint
// ---------------------------------------------------------------------------

PduiWidget* pdui_custom_paint(PduiArena* arena, PduiCustomPaintFn fn, void* userdata) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_CUSTOM_PAINT, NULL);

    if (w == NULL)
        return NULL;
    w->as.custom_paint.fn = fn;
    w->as.custom_paint.userdata = userdata;

    return w;
}

void pdui_layout_custom_paint(PduiWidget* w, PduiConstraints c) {
    w->size = pdui_constraints_constrain(c,
        (PduiSize){ pdui_fill(c.max_width, c.min_width), pdui_fill(c.max_height, c.min_height) });
}

void pdui_paint_custom_paint(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.custom_paint.fn == NULL)
        return;
    PduiRect bounds = { x, y, w->size.width, w->size.height };
    PduiClip clip = pdui_push_clip(pd, bounds);
    w->as.custom_paint.fn(pd, bounds, w->as.custom_paint.userdata);
    pdui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// ClipRect
// ---------------------------------------------------------------------------

PduiWidget* pdui_clip_rect(PduiArena* arena, PduiWidget* child) {
    return pdui_widget_alloc(arena, PDUI_WIDGET_CLIP_RECT, child);
}

void pdui_paint_clipped(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiClip clip = pdui_push_clip(pd, (PduiRect){ x, y, w->size.width, w->size.height });
    pdui_paint_children(w, pd, x, y);
    pdui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// InvertBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_invert_box(PduiArena* arena, PduiWidget* child) {
    return pdui_widget_alloc(arena, PDUI_WIDGET_INVERT_BOX, child);
}

void pdui_paint_invert_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    pdui_paint_children(w, pd, x, y);
    PduiPixels r = pdui_pixels(x, y, w->size);
    pd->graphics->fillRect(r.x, r.y, r.width, r.height, kColorXOR);
}

// ---------------------------------------------------------------------------
// DrawMode
// ---------------------------------------------------------------------------

PduiWidget* pdui_draw_mode(PduiArena* arena, LCDBitmapDrawMode mode, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_DRAW_MODE, child);

    if (w != NULL)
        w->as.draw_mode.mode = mode;

    return w;
}

void pdui_paint_draw_mode(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(w->as.draw_mode.mode);
    pdui_paint_children(w, pd, x, y);
    pd->graphics->setDrawMode(saved);
}

// ---------------------------------------------------------------------------
// Stencil
// ---------------------------------------------------------------------------

PduiWidget* pdui_stencil(PduiArena* arena, LCDBitmap* stencil, int tile, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_STENCIL, child);

    if (w == NULL)
        return NULL;
    w->as.stencil.bitmap = stencil;
    w->as.stencil.tile = tile;

    return w;
}

void pdui_paint_stencil(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->child == NULL)
        return;
    // The SDK anchors stencils to the drawing target, so the child gets a
    // target of its own.
    LCDBitmap* masked
        = pdui_paint_to_bitmap(w->child, pd, w->as.stencil.bitmap, w->as.stencil.tile);

    if (masked == NULL) {
        pdui_paint_children(w, pd, x, y);
        return;
    }
    pd->graphics->drawBitmap(masked, pdui_px(x), pdui_px(y), kBitmapUnflipped);
    pd->graphics->freeBitmap(masked);
}

// ---------------------------------------------------------------------------
// Visibility
// ---------------------------------------------------------------------------

PduiWidget* pdui_visibility(PduiArena* arena, int visible, int maintain_size, PduiWidget* child) {
    if (visible)
        return child;

    return maintain_size ? pdui_widget_alloc(arena, PDUI_WIDGET_VISIBILITY, child) : NULL;
}

// ---------------------------------------------------------------------------
// OffsetBox and Transform
// ---------------------------------------------------------------------------

PduiWidget* pdui_offset_box(PduiArena* arena, float dx, float dy, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_OFFSET_BOX, child);

    if (w == NULL)
        return NULL;
    w->as.offset_box.dx = dx;
    w->as.offset_box.dy = dy;

    return w;
}

PduiWidget* pdui_transform(
    PduiArena* arena, float angle, float scale_x, float scale_y, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_TRANSFORM, child);

    if (w == NULL)
        return NULL;
    w->as.transform.angle = angle;
    w->as.transform.scale_x = scale_x;
    w->as.transform.scale_y = scale_y;

    return w;
}

void pdui_paint_transform(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->child == NULL)
        return;
    float angle = w->as.transform.angle;
    float sx = w->as.transform.scale_x;
    float sy = w->as.transform.scale_y;
    int identity = (angle == 0.0f && sx == 1.0f && sy == 1.0f);
    // The SDK can only rotate bitmaps.
    LCDBitmap* picture = identity ? NULL : pdui_paint_to_bitmap(w->child, pd, NULL, 0);

    if (picture == NULL) {
        pdui_paint_children(w, pd, x, y);
        return;
    }
    pd->graphics->drawRotatedBitmap(picture, pdui_px(x + w->size.width * 0.5f),
        pdui_px(y + w->size.height * 0.5f), angle, 0.5f, 0.5f, sx, sy);
    pd->graphics->freeBitmap(picture);
}

// ---------------------------------------------------------------------------
// RepaintBoundary
// ---------------------------------------------------------------------------

PduiWidget* pdui_repaint_boundary(
    PduiArena* arena, PduiRepaintCache* cache, int version, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_REPAINT_BOUNDARY, child);

    if (w == NULL)
        return NULL;
    w->as.repaint_boundary.cache = cache;
    w->as.repaint_boundary.version = version;

    return w;
}

void pdui_repaint_cache_free(PduiRepaintCache* cache, PlaydateAPI* pd) {
    if (cache == NULL)
        return;

    if (cache->bitmap != NULL)
        pd->graphics->freeBitmap(cache->bitmap);
    *cache = (PduiRepaintCache){ 0 };
}

void pdui_paint_repaint_boundary(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiRepaintCache* cache = w->as.repaint_boundary.cache;

    if (cache == NULL || w->child == NULL) {
        pdui_paint_children(w, pd, x, y);
        return;
    }
    PduiPixels r = pdui_pixels(0.0f, 0.0f, w->size);
    int version = w->as.repaint_boundary.version;

    if (cache->bitmap == NULL || cache->version != version || cache->width != r.width
        || cache->height != r.height) {
        pdui_repaint_cache_free(cache, pd);
        *cache = (PduiRepaintCache){
            pdui_paint_to_bitmap(w->child, pd, NULL, 0),
            version,
            r.width,
            r.height,
        };
    }

    if (cache->bitmap != NULL)
        pd->graphics->drawBitmap(cache->bitmap, pdui_px(x), pdui_px(y), kBitmapUnflipped);
    else
        pdui_paint_children(w, pd, x, y);
}
