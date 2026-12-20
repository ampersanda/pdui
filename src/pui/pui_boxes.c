// Single-child boxes and decorators: SizedBox, ColoredBox, Padding,
// FractionallySizedBox, ConstrainedBox, DecoratedBox, Image,
// DefaultTextStyle, LayoutBuilder, ClipRect, AspectRatio, NinePatch,
// DitherBox, RepaintBoundary, InvertBox, Visibility, FittedBox, Divider,
// ProgressBar, Transform, AnimatedBox, DrawMode, Stencil, TiledImage.

#include "pui_internal.h"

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
    if (cache == NULL || cache->bitmap == NULL)
        return;
    pd->graphics->freeBitmap(cache->bitmap);
    cache->bitmap = NULL;
    cache->width = 0;
    cache->height = 0;
}

void pui_paint_repaint_boundary(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    PuiRepaintCache* cache = widget->as.repaint_boundary.cache;
    const PuiWidget* child = widget->child;
    int w = (int)(widget->size.width + 0.5f);
    int h = (int)(widget->size.height + 0.5f);

    // No cache, empty size, or no child: just paint through, uncached.
    if (cache == NULL || w <= 0 || h <= 0) {
        if (child != NULL)
            pui_paint(child, pd, x + child->rel_x, y + child->rel_y);
        return;
    }

    int size_changed = (cache->width != w || cache->height != h);
    if (size_changed && cache->bitmap != NULL) {
        pd->graphics->freeBitmap(cache->bitmap);
        cache->bitmap = NULL;
    }
    if (cache->bitmap == NULL) {
        cache->bitmap = pd->graphics->newBitmap(w, h, kColorClear);
        cache->width = w;
        cache->height = h;
        size_changed = 1; // force a render into the fresh bitmap
    }
    if (cache->bitmap == NULL) {
        // Allocation failed: fall back to painting through, uncached.
        if (child != NULL)
            pui_paint(child, pd, x + child->rel_x, y + child->rel_y);
        return;
    }

    // Re-render only when the caller bumped the version or the size changed.
    if (size_changed || cache->version != widget->as.repaint_boundary.version) {
        int saved = pui_clip_stash(); // child clips are bitmap-local while here
        pd->graphics->pushContext(cache->bitmap);
        pd->graphics->clear(kColorClear);
        if (child != NULL)
            pui_paint(child, pd, 0.0f, 0.0f);
        pd->graphics->popContext();
        pui_clip_unstash(saved);
        cache->version = widget->as.repaint_boundary.version;
    }

    pd->graphics->drawBitmap(cache->bitmap, (int)x, (int)y, kBitmapUnflipped);
}

// ---------------------------------------------------------------------------
// Constructors
// ---------------------------------------------------------------------------

PuiWidget* pui_sized_box(PuiArena* arena, float width, float height, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.sized_box.width = width;
    w->as.sized_box.height = height;
    return w;
}

PuiWidget* pui_colored_box(PuiArena* arena, LCDColor color, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_COLORED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.colored_box.color = color;
    return w;
}

PuiWidget* pui_padding(PuiArena* arena, PuiEdgeInsets insets, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PADDING, child);
    if (w == NULL)
        return NULL;
    w->as.padding.insets = insets;
    return w;
}

PuiWidget* pui_padding_all(PuiArena* arena, float inset, PuiWidget* child) {
    return pui_padding(arena, pui_edge_insets_all(inset), child);
}

PuiWidget* pui_fractionally_sized_box(
    PuiArena* arena, float width_factor, float height_factor, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FRACTIONALLY_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.fractionally_sized_box.width_factor = width_factor;
    w->as.fractionally_sized_box.height_factor = height_factor;
    return w;
}

PuiWidget* pui_constrained_box(PuiArena* arena, PuiConstraints extra, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_CONSTRAINED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.constrained_box.extra = extra;
    return w;
}

PuiWidget* pui_decorated_box(PuiArena* arena, PuiDecoration decoration, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DECORATED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.decorated_box.decoration = decoration;
    return w;
}

PuiWidget* pui_image(PuiArena* arena, LCDBitmap* bitmap) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_IMAGE, NULL);
    if (w == NULL)
        return NULL;
    w->as.image.bitmap = bitmap;
    w->as.image.flip = kBitmapUnflipped;
    return w;
}

PuiWidget* pui_image_flipped(PuiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip) {
    PuiWidget* w = pui_image(arena, bitmap);
    if (w != NULL)
        w->as.image.flip = flip;
    return w;
}

PuiWidget* pui_tiled_image(PuiArena* arena, LCDBitmap* bitmap, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TILED_IMAGE, child);
    if (w != NULL)
        w->as.tiled_image.bitmap = bitmap;
    return w;
}

PuiWidget* pui_draw_mode(PuiArena* arena, LCDBitmapDrawMode mode, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DRAW_MODE, child);
    if (w != NULL)
        w->as.draw_mode.mode = mode;
    return w;
}

PuiWidget* pui_stencil(PuiArena* arena, LCDBitmap* stencil, int tile, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_STENCIL, child);
    if (w == NULL)
        return NULL;
    w->as.stencil.bitmap = stencil;
    w->as.stencil.tile = tile;
    return w;
}

PuiWidget* pui_default_text_style(PuiArena* arena, LCDFont* font, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DEFAULT_TEXT_STYLE, child);
    if (w == NULL)
        return NULL;
    w->as.default_text_style.font = font;
    return w;
}

PuiWidget* pui_layout_builder(PuiArena* arena, PuiLayoutBuilderFn fn, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_LAYOUT_BUILDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.layout_builder.fn = fn;
    w->as.layout_builder.userdata = userdata;
    w->as.layout_builder.arena = arena;
    return w;
}

PuiWidget* pui_clip_rect(PuiArena* arena, PuiWidget* child) {
    return pui_widget_alloc(arena, PUI_WIDGET_CLIP_RECT, child);
}

PuiWidget* pui_aspect_ratio(PuiArena* arena, float ratio, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ASPECT_RATIO, child);
    if (w == NULL)
        return NULL;
    w->as.aspect_ratio.ratio = (ratio > 0.0f) ? ratio : 1.0f;
    return w;
}

PuiWidget* pui_nine_patch(
    PuiArena* arena, LCDBitmap* bitmap, PuiEdgeInsets slice, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_NINE_PATCH, child);
    if (w == NULL)
        return NULL;
    w->as.nine_patch.bitmap = bitmap;
    w->as.nine_patch.slice = slice;
    return w;
}

PuiWidget* pui_invert_box(PuiArena* arena, PuiWidget* child) {
    return pui_widget_alloc(arena, PUI_WIDGET_INVERT_BOX, child);
}

PuiWidget* pui_visibility(PuiArena* arena, int visible, int maintain_size, PuiWidget* child) {
    if (visible)
        return child;
    if (!maintain_size)
        return NULL; // dropped by multi-child constructors; safe as a child
    return pui_widget_alloc(arena, PUI_WIDGET_VISIBILITY, child);
}

PuiWidget* pui_fitted_box(PuiArena* arena, PuiBoxFit fit, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FITTED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.fitted_box.fit = fit;
    return w;
}

PuiWidget* pui_divider(PuiArena* arena, float thickness) {
    if (thickness <= 0.0f)
        thickness = 1.0f;
    return pui_fractionally_sized_box(arena, 1.0f, PUI_UNSET,
        pui_sized_box(arena, PUI_UNSET, thickness, pui_colored_box(arena, kColorBlack, NULL)));
}

PuiWidget* pui_vertical_divider(PuiArena* arena, float thickness) {
    if (thickness <= 0.0f)
        thickness = 1.0f;
    return pui_fractionally_sized_box(arena, PUI_UNSET, 1.0f,
        pui_sized_box(arena, thickness, PUI_UNSET, pui_colored_box(arena, kColorBlack, NULL)));
}

PuiWidget* pui_progress_bar(PuiArena* arena, float value) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PROGRESS_BAR, NULL);
    if (w == NULL)
        return NULL;
    w->as.progress_bar.value = pui_clampf(value, 0.0f, 1.0f);
    return w;
}

PuiWidget* pui_custom_paint(PuiArena* arena, PuiCustomPaintFn fn, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_CUSTOM_PAINT, NULL);
    if (w == NULL)
        return NULL;
    w->as.custom_paint.fn = fn;
    w->as.custom_paint.userdata = userdata;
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

PuiWidget* pui_animated_box(PuiArena* arena, PuiAnimatedBoxState* state, float width, float height,
    float dt, PuiWidget* child) {
    if (state == NULL)
        return pui_sized_box(arena, width, height, child);
    if (!state->init) {
        state->width = width;
        state->height = height;
        state->init = 1;
    }
    // Frame-rate-independent exponential ease toward the target, snapping
    // when within half a pixel (same shape as pui_scroll_to).
    float k = 1.0f - expf(-10.0f * ((dt > 0.0f) ? dt : 0.0f));
    if (width >= 0.0f && state->width >= 0.0f) {
        state->width += (width - state->width) * k;
        if (fabsf(width - state->width) < 0.5f)
            state->width = width;
    } else {
        state->width = width;
    }
    if (height >= 0.0f && state->height >= 0.0f) {
        state->height += (height - state->height) * k;
        if (fabsf(height - state->height) < 0.5f)
            state->height = height;
    } else {
        state->height = height;
    }
    return pui_sized_box(arena, state->width, state->height, child);
}

PuiWidget* pui_offset_box(PuiArena* arena, float dx, float dy, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_OFFSET_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.offset_box.dx = dx;
    w->as.offset_box.dy = dy;
    return w;
}

// 4x4 Bayer ordered-dither patterns, 17 darkness levels (0 = white,
// 16 = black), tiled to the 8x8 LCDPattern with an opaque mask.
static LCDPattern pui_dither_patterns[17];
static int pui_dither_built;

static void pui_build_dither_patterns(void) {
    static const uint8_t bayer[4][4] = {
        { 0, 8, 2, 10 },
        { 12, 4, 14, 6 },
        { 3, 11, 1, 9 },
        { 15, 7, 13, 5 },
    };
    for (int level = 0; level <= 16; level++) {
        for (int y = 0; y < 8; y++) {
            uint8_t row = 0;
            for (int x = 0; x < 8; x++) {
                if (bayer[y % 4][x % 4] >= level)
                    row |= (uint8_t)(0x80u >> x); // 1 bit = white
            }
            pui_dither_patterns[level][y] = row;
            pui_dither_patterns[level][8 + y] = 0xFF; // opaque mask
        }
    }
    pui_dither_built = 1;
}

PuiWidget* pui_dither_box(PuiArena* arena, float level, PuiWidget* child) {
    if (!pui_dither_built)
        pui_build_dither_patterns();
    int idx = (int)(pui_clampf(level, 0.0f, 1.0f) * 16.0f + 0.5f);
    return pui_colored_box(arena, (LCDColor)(uintptr_t)pui_dither_patterns[idx], child);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pui_layout_sized_box(PuiWidget* widget, PuiConstraints constraints) {
    // Tighten the requested axes, clamped by the incoming constraints
    // (a parent can always override a child's wish, as in Flutter).
    PuiConstraints inner = constraints;
    float want_w = widget->as.sized_box.width;
    float want_h = widget->as.sized_box.height;
    if (want_w >= 0.0f) {
        float w = pui_clampf(want_w, constraints.min_width, constraints.max_width);
        inner.min_width = w;
        inner.max_width = w;
    }
    if (want_h >= 0.0f) {
        float h = pui_clampf(want_h, constraints.min_height, constraints.max_height);
        inner.min_height = h;
        inner.max_height = h;
    }
    pui_layout_child_or_min(widget, inner);
}

// Padding and NinePatch both deflate by fixed insets and offset the child.
void pui_layout_with_insets(PuiWidget* widget, PuiConstraints constraints, PuiEdgeInsets in) {
    float h = in.left + in.right;
    float v = in.top + in.bottom;
    if (widget->child != NULL) {
        PuiConstraints inner;
        inner.max_width = constraints.max_width - h;
        if (inner.max_width < 0.0f)
            inner.max_width = 0.0f;
        inner.max_height = constraints.max_height - v;
        if (inner.max_height < 0.0f)
            inner.max_height = 0.0f;
        inner.min_width = pui_clampf(constraints.min_width - h, 0.0f, inner.max_width);
        inner.min_height = pui_clampf(constraints.min_height - v, 0.0f, inner.max_height);
        PuiSize cs = pui_layout(widget->child, inner);
        widget->child->rel_x = in.left;
        widget->child->rel_y = in.top;
        widget->size
            = pui_constraints_constrain(constraints, (PuiSize){ cs.width + h, cs.height + v });
    } else {
        widget->size = pui_constraints_constrain(constraints, (PuiSize){ h, v });
    }
}

void pui_layout_padding(PuiWidget* widget, PuiConstraints constraints) {
    pui_layout_with_insets(widget, constraints, widget->as.padding.insets);
}

void pui_layout_nine_patch(PuiWidget* widget, PuiConstraints constraints) {
    pui_layout_with_insets(widget, constraints, widget->as.nine_patch.slice);
}

void pui_layout_fractionally_sized_box(PuiWidget* widget, PuiConstraints constraints) {
    float wf = widget->as.fractionally_sized_box.width_factor;
    float hf = widget->as.fractionally_sized_box.height_factor;
    if (widget->child != NULL) {
        // Each set factor becomes a tight constraint of factor * available
        // extent; an unset axis passes through.
        PuiConstraints inner = constraints;
        if (wf >= 0.0f) {
            float w = constraints.max_width * wf;
            inner.min_width = w;
            inner.max_width = w;
        }
        if (hf >= 0.0f) {
            float h = constraints.max_height * hf;
            inner.min_height = h;
            inner.max_height = h;
        }
        PuiSize child_size = pui_layout(widget->child, inner);
        widget->size = pui_constraints_constrain(constraints, child_size);
    } else {
        PuiSize s = {
            wf >= 0.0f ? constraints.max_width * wf : constraints.min_width,
            hf >= 0.0f ? constraints.max_height * hf : constraints.min_height,
        };
        widget->size = pui_constraints_constrain(constraints, s);
    }
}

void pui_layout_constrained_box(PuiWidget* widget, PuiConstraints constraints) {
    // Flutter's enforce: clamp the extra constraints into the incoming
    // range, so the parent always wins a conflict.
    PuiConstraints ex = widget->as.constrained_box.extra;
    PuiConstraints inner = {
        pui_clampf(ex.min_width, constraints.min_width, constraints.max_width),
        pui_clampf(ex.max_width, constraints.min_width, constraints.max_width),
        pui_clampf(ex.min_height, constraints.min_height, constraints.max_height),
        pui_clampf(ex.max_height, constraints.min_height, constraints.max_height),
    };
    pui_layout_child_or_min(widget, inner);
}

void pui_layout_image(PuiWidget* widget, PuiConstraints constraints) {
    PuiSize s = { 0.0f, 0.0f };
    if (pui_pd != NULL && widget->as.image.bitmap != NULL) {
        int bw = 0, bh = 0, rowbytes = 0;
        pui_pd->graphics->getBitmapData(widget->as.image.bitmap, &bw, &bh, &rowbytes, NULL, NULL);
        s.width = (float)bw;
        s.height = (float)bh;
    }
    widget->size = pui_constraints_constrain(constraints, s);
}

void pui_layout_default_text_style(PuiWidget* widget, PuiConstraints constraints) {
    LCDFont* saved = pui_ambient_font;
    pui_ambient_font = widget->as.default_text_style.font;
    pui_layout_child_or_min(widget, constraints);
    pui_ambient_font = saved;
}

void pui_layout_run_layout_builder(PuiWidget* widget, PuiConstraints constraints) {
    widget->child = (widget->as.layout_builder.fn != NULL)
        ? widget->as.layout_builder.fn(
              widget->as.layout_builder.arena, constraints, widget->as.layout_builder.userdata)
        : NULL;
    pui_layout_child_or_min(widget, constraints);
}

void pui_layout_fitted_box(PuiWidget* widget, PuiConstraints constraints) {
    if (widget->child == NULL) {
        widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        return;
    }
    // Measure the child unconstrained, then re-lay it out at the fitted size.
    PuiSize natural
        = pui_layout(widget->child, (PuiConstraints){ 0.0f, PUI_INFINITY, 0.0f, PUI_INFINITY });
    float own_w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : natural.width;
    float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : natural.height;
    PuiSize own = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
    float tw = natural.width;
    float th = natural.height;
    if (natural.width > 0.0f && natural.height > 0.0f && own.width > 0.0f && own.height > 0.0f) {
        float sx = own.width / natural.width;
        float sy = own.height / natural.height;
        switch (widget->as.fitted_box.fit) {
        case PUI_FIT_CONTAIN: {
            float s = (sx < sy) ? sx : sy;
            tw = natural.width * s;
            th = natural.height * s;
            break;
        }
        case PUI_FIT_COVER: {
            float s = (sx > sy) ? sx : sy;
            tw = natural.width * s;
            th = natural.height * s;
            break;
        }
        case PUI_FIT_FILL:
            tw = own.width;
            th = own.height;
            break;
        }
        pui_layout(widget->child, pui_constraints_tight(tw, th));
    }
    widget->child->rel_x = (own.width - tw) * 0.5f;
    widget->child->rel_y = (own.height - th) * 0.5f;
    widget->size = own;
}

void pui_layout_progress_bar(PuiWidget* widget, PuiConstraints constraints) {
    float w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 120.0f;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ w, 8.0f });
}

void pui_layout_custom_paint(PuiWidget* widget, PuiConstraints constraints) {
    // Fill the incoming max where bounded (like Align); unbounded axes get
    // the min — size it explicitly with SizedBox/Expanded.
    PuiSize s = {
        (constraints.max_width < PUI_INFINITY) ? constraints.max_width : constraints.min_width,
        (constraints.max_height < PUI_INFINITY) ? constraints.max_height : constraints.min_height,
    };
    widget->size = pui_constraints_constrain(constraints, s);
}

void pui_layout_aspect_ratio(PuiWidget* widget, PuiConstraints constraints) {
    float r = widget->as.aspect_ratio.ratio;
    float w
        = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : constraints.min_width;
    float h = w / r;
    if (h > constraints.max_height) {
        h = constraints.max_height;
        w = h * r;
    }
    PuiSize s = pui_constraints_constrain(constraints, (PuiSize){ w, h });
    if (widget->child != NULL)
        pui_layout(widget->child, pui_constraints_tight(s.width, s.height));
    widget->size = s;
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

void pui_paint_colored_box(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    pd->graphics->fillRect((int)x, (int)y, (int)(widget->size.width + 0.5f),
        (int)(widget->size.height + 0.5f), widget->as.colored_box.color);
}

void pui_paint_decorated_box(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const PuiDecoration* dec = &widget->as.decorated_box.decoration;
    int ix = (int)x;
    int iy = (int)y;
    int iw = (int)(widget->size.width + 0.5f);
    int ih = (int)(widget->size.height + 0.5f);
    int radius = (int)(dec->corner_radius + 0.5f);
    if (dec->has_fill) {
        if (radius > 0)
            pd->graphics->fillRoundRect(ix, iy, iw, ih, radius, dec->fill);
        else
            pd->graphics->fillRect(ix, iy, iw, ih, dec->fill);
    }
    if (dec->border_width > 0.0f)
        pd->graphics->drawRoundRect(
            ix, iy, iw, ih, radius, (int)(dec->border_width + 0.5f), dec->border_color);
}

void pui_paint_image(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.image.bitmap == NULL)
        return;
    int bw = 0, bh = 0, rowbytes = 0;
    pd->graphics->getBitmapData(widget->as.image.bitmap, &bw, &bh, &rowbytes, NULL, NULL);
    if ((int)(widget->size.width + 0.5f) == bw && (int)(widget->size.height + 0.5f) == bh)
        pd->graphics->drawBitmap(widget->as.image.bitmap, (int)x, (int)y, widget->as.image.flip);
    else if (bw > 0 && bh > 0) {
        // drawScaledBitmap has no flip argument; a negative scale mirrors.
        LCDBitmapFlip flip = widget->as.image.flip;
        float sx = widget->size.width / (float)bw;
        float sy = widget->size.height / (float)bh;
        if (flip == kBitmapFlippedX || flip == kBitmapFlippedXY)
            sx = -sx;
        if (flip == kBitmapFlippedY || flip == kBitmapFlippedXY)
            sy = -sy;
        pd->graphics->drawScaledBitmap(widget->as.image.bitmap, (int)x, (int)y, sx, sy);
    }
}

void pui_paint_tiled_image(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.tiled_image.bitmap != NULL)
        pd->graphics->tileBitmap(widget->as.tiled_image.bitmap, (int)x, (int)y,
            (int)(widget->size.width + 0.5f), (int)(widget->size.height + 0.5f), kBitmapUnflipped);
}

void pui_paint_draw_mode(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->child == NULL)
        return;
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(widget->as.draw_mode.mode);
    pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
    pd->graphics->setDrawMode(saved);
}

// Renders `child` into a fresh transparent bitmap, through `stencil` when
// given. Returns NULL when empty or out of memory; the caller frees it.
static LCDBitmap* pui_render_child(
    const PuiWidget* child, PlaydateAPI* pd, LCDBitmap* stencil, int tile) {
    int bw = (int)(child->size.width + 0.5f);
    int bh = (int)(child->size.height + 0.5f);
    if (bw <= 0 || bh <= 0)
        return NULL;
    LCDBitmap* tmp = pd->graphics->newBitmap(bw, bh, kColorClear);
    if (tmp == NULL)
        return NULL;
    int saved = pui_clip_stash(); // child clips are bitmap-local while here
    pd->graphics->pushContext(tmp);
    if (stencil != NULL)
        pd->graphics->setStencilImage(stencil, tile);
    pui_paint(child, pd, 0.0f, 0.0f);
    if (stencil != NULL)
        pd->graphics->setStencilImage(NULL, 0);
    pd->graphics->popContext();
    pui_clip_unstash(saved);
    return tmp;
}

void pui_paint_stencil(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const PuiWidget* child = widget->child;
    if (child == NULL)
        return;
    x += child->rel_x;
    y += child->rel_y;
    // Stencils are anchored to the drawing target, not the widget, so the
    // child goes through a bitmap whose origin is the child's own.
    LCDBitmap* tmp
        = pui_render_child(child, pd, widget->as.stencil.bitmap, widget->as.stencil.tile);
    if (tmp == NULL) {
        pui_paint(child, pd, x, y); // unmasked fallback
        return;
    }
    pd->graphics->drawBitmap(tmp, (int)x, (int)y, kBitmapUnflipped);
    pd->graphics->freeBitmap(tmp);
}

void pui_paint_invert_box(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
    pd->graphics->fillRect((int)x, (int)y, (int)(widget->size.width + 0.5f),
        (int)(widget->size.height + 0.5f), kColorXOR);
}

void pui_paint_fitted_box(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    // COVER overflows the box; clip so the overflow never leaks.
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
    pui_pop_clip(pd);
}

void pui_paint_progress_bar(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    int ix = (int)x;
    int iy = (int)y;
    int iw = (int)(widget->size.width + 0.5f);
    int ih = (int)(widget->size.height + 0.5f);
    pd->graphics->drawRoundRect(ix, iy, iw, ih, 3, 1, kColorBlack);
    int fill = (int)((float)(iw - 4) * widget->as.progress_bar.value + 0.5f);
    if (fill > 0 && ih > 4)
        pd->graphics->fillRoundRect(ix + 2, iy + 2, fill, ih - 4, 2, kColorBlack);
}

void pui_paint_offset_box(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->as.offset_box.dx + widget->child->rel_x,
            y + widget->as.offset_box.dy + widget->child->rel_y);
}

void pui_paint_transform(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const PuiWidget* child = widget->child;
    if (child == NULL)
        return;
    float angle = widget->as.transform.angle;
    float sx = widget->as.transform.scale_x;
    float sy = widget->as.transform.scale_y;
    if (angle == 0.0f && sx == 1.0f && sy == 1.0f) {
        pui_paint(child, pd, x + child->rel_x, y + child->rel_y);
        return;
    }
    // Playdate can only rotate bitmaps, so the child is rendered into a
    // temporary one every frame — the cost of a non-identity transform.
    LCDBitmap* tmp = pui_render_child(child, pd, NULL, 0);
    if (tmp == NULL) {
        pui_paint(child, pd, x + child->rel_x, y + child->rel_y); // untransformed fallback
        return;
    }
    float cx = x + child->rel_x + child->size.width * 0.5f;
    float cy = y + child->rel_y + child->size.height * 0.5f;
    pd->graphics->drawRotatedBitmap(tmp, (int)cx, (int)cy, angle, 0.5f, 0.5f, sx, sy);
    pd->graphics->freeBitmap(tmp);
}

void pui_paint_custom_paint(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.custom_paint.fn == NULL)
        return;
    PuiRect bounds = { x, y, widget->size.width, widget->size.height };
    pui_push_clip(pd, bounds);
    widget->as.custom_paint.fn(pd, bounds, widget->as.custom_paint.userdata);
    pui_pop_clip(pd);
}

void pui_paint_clip_rect(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
    pui_pop_clip(pd);
}

void pui_paint_nine_patch(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    LCDBitmap* bmp = widget->as.nine_patch.bitmap;
    if (bmp == NULL)
        return;
    int bw = 0, bh = 0, rowbytes = 0;
    pd->graphics->getBitmapData(bmp, &bw, &bh, &rowbytes, NULL, NULL);
    PuiEdgeInsets in = widget->as.nine_patch.slice;
    float W = widget->size.width;
    float H = widget->size.height;
    float scw = (float)bw - in.left - in.right; // source center width
    float sch = (float)bh - in.top - in.bottom; // source center height
    float dcw = W - in.left - in.right; // dest center width
    float dch = H - in.top - in.bottom;
    // src x/y/w/h -> dest x/y/w/h, one blit per region.
    const float R[9][8] = {
        { 0, 0, in.left, in.top, 0, 0, in.left, in.top },
        { in.left, 0, scw, in.top, in.left, 0, dcw, in.top },
        { (float)bw - in.right, 0, in.right, in.top, W - in.right, 0, in.right, in.top },
        { 0, in.top, in.left, sch, 0, in.top, in.left, dch },
        { in.left, in.top, scw, sch, in.left, in.top, dcw, dch },
        { (float)bw - in.right, in.top, in.right, sch, W - in.right, in.top, in.right, dch },
        { 0, (float)bh - in.bottom, in.left, in.bottom, 0, H - in.bottom, in.left, in.bottom },
        { in.left, (float)bh - in.bottom, scw, in.bottom, in.left, H - in.bottom, dcw, in.bottom },
        { (float)bw - in.right, (float)bh - in.bottom, in.right, in.bottom, W - in.right,
            H - in.bottom, in.right, in.bottom },
    };
    for (int r = 0; r < 9; r++) {
        float sxr = R[r][0], syr = R[r][1], sw = R[r][2], sh = R[r][3];
        float dx = x + R[r][4], dy = y + R[r][5], dw = R[r][6], dh = R[r][7];
        if (sw <= 0.0f || sh <= 0.0f || dw <= 0.0f || dh <= 0.0f)
            continue;
        pui_push_clip(pd, (PuiRect){ dx, dy, dw, dh });
        float sx_scale = dw / sw;
        float sy_scale = dh / sh;
        if (sx_scale == 1.0f && sy_scale == 1.0f)
            pd->graphics->drawBitmap(bmp, (int)(dx - sxr), (int)(dy - syr), kBitmapUnflipped);
        else
            pd->graphics->drawScaledBitmap(bmp, (int)(dx - sxr * sx_scale + 0.5f),
                (int)(dy - syr * sy_scale + 0.5f), sx_scale, sy_scale);
        pui_pop_clip(pd);
    }
}
