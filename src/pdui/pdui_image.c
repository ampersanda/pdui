// Image, TiledImage and NinePatch.

#include "pdui_internal.h"

static PduiSize pdui_bitmap_size(PlaydateAPI* pd, LCDBitmap* bitmap) {
    int width = 0;
    int height = 0;
    int rowbytes = 0;
    pd->graphics->getBitmapData(bitmap, &width, &height, &rowbytes, NULL, NULL);

    return (PduiSize){ (float)width, (float)height };
}

// ---------------------------------------------------------------------------
// Image
// ---------------------------------------------------------------------------

PduiWidget* pdui_image_flipped(PduiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_IMAGE, NULL);

    if (w == NULL)
        return NULL;
    w->as.image.bitmap = bitmap;
    w->as.image.flip = flip;

    return w;
}

PduiWidget* pdui_image(PduiArena* arena, LCDBitmap* bitmap) {
    return pdui_image_flipped(arena, bitmap, kBitmapUnflipped);
}

void pdui_layout_image(PduiWidget* w, PduiConstraints c) {
    PduiSize size = { 0.0f, 0.0f };

    if (pdui_pd != NULL && w->as.image.bitmap != NULL)
        size = pdui_bitmap_size(pdui_pd, w->as.image.bitmap);
    w->size = pdui_constraints_constrain(c, size);
}

void pdui_paint_image(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmap* bitmap = w->as.image.bitmap;
    LCDBitmapFlip flip = w->as.image.flip;

    if (bitmap == NULL)
        return;
    PduiSize natural = pdui_bitmap_size(pd, bitmap);
    PduiPixels r = pdui_pixels(x, y, w->size);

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

PduiWidget* pdui_tiled_image(PduiArena* arena, LCDBitmap* bitmap, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_TILED_IMAGE, child);

    if (w != NULL)
        w->as.tiled_image.bitmap = bitmap;

    return w;
}

void pdui_paint_tiled_image(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiPixels r = pdui_pixels(x, y, w->size);

    if (w->as.tiled_image.bitmap != NULL)
        pd->graphics->tileBitmap(
            w->as.tiled_image.bitmap, r.x, r.y, r.width, r.height, kBitmapUnflipped);
}

// ---------------------------------------------------------------------------
// NinePatch
// ---------------------------------------------------------------------------

PduiWidget* pdui_nine_patch(
    PduiArena* arena, LCDBitmap* bitmap, PduiEdgeInsets slice, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_NINE_PATCH, child);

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
} PduiSpan;

static void pdui_nine_patch_spans(PduiSpan out[3], float near, float far, float src, float dst) {
    out[0] = (PduiSpan){ 0.0f, near, 0.0f, near };
    out[1] = (PduiSpan){ near, src - near - far, near, dst - near - far };
    out[2] = (PduiSpan){ src - far, far, dst - far, far };
}

void pdui_paint_nine_patch(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    LCDBitmap* bitmap = w->as.nine_patch.bitmap;

    if (bitmap == NULL)
        return;
    PduiSize src = pdui_bitmap_size(pd, bitmap);
    PduiEdgeInsets in = w->as.nine_patch.slice;
    PduiSpan columns[3];
    PduiSpan rows[3];
    // Whole pixels, so the corners and the strips between them round alike.
    PduiPixels box = pdui_pixels(x, y, w->size);
    pdui_nine_patch_spans(columns, in.left, in.right, src.width, (float)box.width);
    pdui_nine_patch_spans(rows, in.top, in.bottom, src.height, (float)box.height);
    for (int i = 0; i < 9; i++) {
        PduiSpan h = columns[i % 3];
        PduiSpan v = rows[i / 3];

        if (h.src_extent <= 0.0f || v.src_extent <= 0.0f || h.dst_extent <= 0.0f
            || v.dst_extent <= 0.0f)
            continue;
        float left = (float)box.x + h.dst;
        float top = (float)box.y + v.dst;
        float sx = h.dst_extent / h.src_extent;
        float sy = v.dst_extent / v.src_extent;
        // Draw the whole bitmap, scaled for this region and clipped to it.
        PduiClip clip = pdui_push_clip(pd, (PduiRect){ left, top, h.dst_extent, v.dst_extent });

        if (sx == 1.0f && sy == 1.0f)
            pd->graphics->drawBitmap(
                bitmap, pdui_px(left - h.src), pdui_px(top - v.src), kBitmapUnflipped);
        else
            pd->graphics->drawScaledBitmap(bitmap, pdui_px(left - h.src * sx + 0.5f),
                pdui_px(top - v.src * sy + 0.5f), sx, sy);
        pdui_pop_clip(pd, clip);
    }
}
