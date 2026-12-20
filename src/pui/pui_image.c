// Image, TiledImage and NinePatch.

#include "pui_internal.h"

static PuiSize pui_bitmap_size(PlaydateAPI* pd, LCDBitmap* bitmap) {
    int width = 0;
    int height = 0;
    int rowbytes = 0;
    pd->graphics->getBitmapData(bitmap, &width, &height, &rowbytes, NULL, NULL);
    return (PuiSize){ (float)width, (float)height };
}

// ---------------------------------------------------------------------------
// Image
// ---------------------------------------------------------------------------

PuiWidget* pui_image_flipped(PuiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_IMAGE, NULL);
    if (w == NULL)
        return NULL;
    w->as.image.bitmap = bitmap;
    w->as.image.flip = flip;
    return w;
}

PuiWidget* pui_image(PuiArena* arena, LCDBitmap* bitmap) {
    return pui_image_flipped(arena, bitmap, kBitmapUnflipped);
}

void pui_layout_image(PuiWidget* w, PuiConstraints c) {
    PuiSize size = { 0.0f, 0.0f };
    if (pui_pd != NULL && w->as.image.bitmap != NULL)
        size = pui_bitmap_size(pui_pd, w->as.image.bitmap);
    w->size = pui_constraints_constrain(c, size);
}

void pui_paint_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmap* bitmap = w->as.image.bitmap;
    LCDBitmapFlip flip = w->as.image.flip;
    if (bitmap == NULL)
        return;
    PuiSize natural = pui_bitmap_size(pd, bitmap);
    PuiPixels r = pui_pixels(x, y, w->size);
    if (r.width == (int)natural.width && r.height == (int)natural.height) {
        pd->graphics->drawBitmap(bitmap, r.x, r.y, flip);
        return;
    }
    if (natural.width <= 0.0f || natural.height <= 0.0f)
        return;
    // drawScaledBitmap has no flip argument; a negative scale mirrors.
    float sx = w->size.width / natural.width;
    float sy = w->size.height / natural.height;
    if (flip == kBitmapFlippedX || flip == kBitmapFlippedXY)
        sx = -sx;
    if (flip == kBitmapFlippedY || flip == kBitmapFlippedXY)
        sy = -sy;
    pd->graphics->drawScaledBitmap(bitmap, r.x, r.y, sx, sy);
}

// ---------------------------------------------------------------------------
// TiledImage
// ---------------------------------------------------------------------------

PuiWidget* pui_tiled_image(PuiArena* arena, LCDBitmap* bitmap, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TILED_IMAGE, child);
    if (w != NULL)
        w->as.tiled_image.bitmap = bitmap;
    return w;
}

void pui_paint_tiled_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiPixels r = pui_pixels(x, y, w->size);
    if (w->as.tiled_image.bitmap != NULL)
        pd->graphics->tileBitmap(
            w->as.tiled_image.bitmap, r.x, r.y, r.width, r.height, kBitmapUnflipped);
}

// ---------------------------------------------------------------------------
// NinePatch
// ---------------------------------------------------------------------------

PuiWidget* pui_nine_patch(
    PuiArena* arena, LCDBitmap* bitmap, PuiEdgeInsets slice, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_NINE_PATCH, child);
    if (w == NULL)
        return NULL;
    w->as.nine_patch.bitmap = bitmap;
    w->as.nine_patch.slice = slice;
    return w;
}

// One of the three spans along an axis, in the bitmap and on screen.
typedef struct {
    float src;
    float src_extent;
    float dst;
    float dst_extent;
} PuiSpan;

static void pui_nine_patch_spans(PuiSpan out[3], float near, float far, float src, float dst) {
    out[0] = (PuiSpan){ 0.0f, near, 0.0f, near };
    out[1] = (PuiSpan){ near, src - near - far, near, dst - near - far };
    out[2] = (PuiSpan){ src - far, far, dst - far, far };
}

void pui_paint_nine_patch(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmap* bitmap = w->as.nine_patch.bitmap;
    if (bitmap == NULL)
        return;
    PuiSize src = pui_bitmap_size(pd, bitmap);
    PuiEdgeInsets in = w->as.nine_patch.slice;
    PuiSpan columns[3];
    PuiSpan rows[3];
    pui_nine_patch_spans(columns, in.left, in.right, src.width, w->size.width);
    pui_nine_patch_spans(rows, in.top, in.bottom, src.height, w->size.height);
    for (int i = 0; i < 9; i++) {
        PuiSpan h = columns[i % 3];
        PuiSpan v = rows[i / 3];
        if (h.src_extent <= 0.0f || v.src_extent <= 0.0f || h.dst_extent <= 0.0f
            || v.dst_extent <= 0.0f)
            continue;
        float left = x + h.dst;
        float top = y + v.dst;
        float sx = h.dst_extent / h.src_extent;
        float sy = v.dst_extent / v.src_extent;
        // Draw the whole bitmap, scaled for this region and clipped to it.
        PuiClip clip = pui_push_clip(pd, (PuiRect){ left, top, h.dst_extent, v.dst_extent });
        if (sx == 1.0f && sy == 1.0f)
            pd->graphics->drawBitmap(
                bitmap, pui_px(left - h.src), pui_px(top - v.src), kBitmapUnflipped);
        else
            pd->graphics->drawScaledBitmap(
                bitmap, pui_px(left - h.src * sx + 0.5f), pui_px(top - v.src * sy + 0.5f), sx, sy);
        pui_pop_clip(pd, clip);
    }
}
