// Boxes that size, inset or fill: SizedBox, Padding, FractionallySizedBox,
// ConstrainedBox, AspectRatio, FittedBox, AnimatedBox, LayoutBuilder,
// ColoredBox, DitherBox, DecoratedBox and Divider.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// SizedBox and AnimatedBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_sized_box(PduiArena* arena, float width, float height, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_SIZED_BOX, child);

    if (w == NULL)
        return NULL;
    w->as.sized_box.width = width;
    w->as.sized_box.height = height;

    return w;
}

void pdui_layout_sized_box(PduiWidget* w, PduiConstraints c) {
    if (w->as.sized_box.width >= 0.0f)
        c.min_width = c.max_width = pdui_clampf(w->as.sized_box.width, c.min_width, c.max_width);

    if (w->as.sized_box.height >= 0.0f)
        c.min_height = c.max_height
            = pdui_clampf(w->as.sized_box.height, c.min_height, c.max_height);
    pdui_layout_child_or_min(w, c);
}

static float pdui_animate_extent(float current, float target, float dt) {
    if (current < 0.0f || target < 0.0f)
        return target; // PDUI_UNSET cannot be eased

    return pdui_approach(current, target, 10.0f, dt);
}

PduiWidget* pdui_animated_box(PduiArena* arena, PduiAnimatedBoxState* state, float width,
    float height, float dt, PduiWidget* child) {
    if (state == NULL)
        return pdui_sized_box(arena, width, height, child);

    if (!state->init)
        *state = (PduiAnimatedBoxState){ width, height, 1 };
    state->width = pdui_animate_extent(state->width, width, dt);
    state->height = pdui_animate_extent(state->height, height, dt);

    return pdui_sized_box(arena, state->width, state->height, child);
}

// ---------------------------------------------------------------------------
// Padding
// ---------------------------------------------------------------------------

PduiWidget* pdui_padding(PduiArena* arena, PduiEdgeInsets insets, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_PADDING, child);

    if (w != NULL)
        w->as.padding.insets = insets;

    return w;
}

PduiWidget* pdui_padding_all(PduiArena* arena, float inset, PduiWidget* child) {
    return pdui_padding(arena, pdui_edge_insets_all(inset), child);
}

void pdui_layout_with_insets(PduiWidget* w, PduiConstraints c, PduiEdgeInsets in) {
    float h = in.left + in.right;
    float v = in.top + in.bottom;
    PduiSize content = { 0.0f, 0.0f };

    if (w->child != NULL) {
        PduiConstraints inner;
        inner.max_width = fmaxf(c.max_width - h, 0.0f);
        inner.max_height = fmaxf(c.max_height - v, 0.0f);
        inner.min_width = pdui_clampf(c.min_width - h, 0.0f, inner.max_width);
        inner.min_height = pdui_clampf(c.min_height - v, 0.0f, inner.max_height);
        content = pdui_layout(w->child, inner);
        w->child->rel_x = in.left;
        w->child->rel_y = in.top;
    }
    w->size = pdui_constraints_constrain(c, (PduiSize){ content.width + h, content.height + v });
}

// ---------------------------------------------------------------------------
// FractionallySizedBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_fractionally_sized_box(
    PduiArena* arena, float width_factor, float height_factor, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_FRACTIONALLY_SIZED_BOX, child);

    if (w == NULL)
        return NULL;
    w->as.fractionally_sized_box.width_factor = width_factor;
    w->as.fractionally_sized_box.height_factor = height_factor;

    return w;
}

void pdui_layout_fractionally_sized_box(PduiWidget* w, PduiConstraints c) {
    float width_factor = w->as.fractionally_sized_box.width_factor;
    float height_factor = w->as.fractionally_sized_box.height_factor;
    PduiConstraints inner = c;

    if (width_factor >= 0.0f)
        inner.min_width = inner.max_width = c.max_width * width_factor;

    if (height_factor >= 0.0f)
        inner.min_height = inner.max_height = c.max_height * height_factor;
    pdui_layout_child_or_min(w, inner);
    w->size = pdui_constraints_constrain(c, w->size);
}

// ---------------------------------------------------------------------------
// ConstrainedBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_constrained_box(PduiArena* arena, PduiConstraints extra, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_CONSTRAINED_BOX, child);

    if (w != NULL)
        w->as.constrained_box.extra = extra;

    return w;
}

void pdui_layout_constrained_box(PduiWidget* w, PduiConstraints c) {
    PduiConstraints extra = w->as.constrained_box.extra;
    pdui_layout_child_or_min(w,
        (PduiConstraints){
            pdui_clampf(extra.min_width, c.min_width, c.max_width),
            pdui_clampf(extra.max_width, c.min_width, c.max_width),
            pdui_clampf(extra.min_height, c.min_height, c.max_height),
            pdui_clampf(extra.max_height, c.min_height, c.max_height),
        });
}

// ---------------------------------------------------------------------------
// AspectRatio
// ---------------------------------------------------------------------------

PduiWidget* pdui_aspect_ratio(PduiArena* arena, float ratio, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_ASPECT_RATIO, child);

    if (w != NULL)
        w->as.aspect_ratio.ratio = (ratio > 0.0f) ? ratio : 1.0f;

    return w;
}

void pdui_layout_aspect_ratio(PduiWidget* w, PduiConstraints c) {
    float ratio = w->as.aspect_ratio.ratio;
    PduiSize size
        = { .width = pdui_fill(c.max_width, pdui_fill(c.max_height * ratio, c.min_width)) };
    size.height = size.width / ratio;

    if (size.height > c.max_height)
        size = (PduiSize){ c.max_height * ratio, c.max_height };
    w->size = pdui_constraints_constrain(c, size);

    if (w->child != NULL)
        pdui_layout(w->child, pdui_constraints_tight(w->size.width, w->size.height));
}

// ---------------------------------------------------------------------------
// FittedBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_fitted_box(PduiArena* arena, PduiBoxFit fit, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_FITTED_BOX, child);

    if (w != NULL)
        w->as.fitted_box.fit = fit;

    return w;
}

void pdui_layout_fitted_box(PduiWidget* w, PduiConstraints c) {
    pdui_layout_child_or_min(w, pdui_constraints_loose(PDUI_INFINITY, PDUI_INFINITY));
    PduiSize natural = w->size;
    w->size = pdui_constraints_constrain(c,
        (PduiSize){
            pdui_fill(c.max_width, natural.width), pdui_fill(c.max_height, natural.height) });

    if (w->child == NULL) {
        w->size = (PduiSize){ c.min_width, c.min_height };
        return;
    }

    if (natural.width > 0.0f && natural.height > 0.0f && w->size.width > 0.0f
        && w->size.height > 0.0f) {
        float sx = w->size.width / natural.width;
        float sy = w->size.height / natural.height;

        switch (w->as.fitted_box.fit) {
        case PDUI_FIT_CONTAIN:
            sx = sy = fminf(sx, sy);
            break;
        case PDUI_FIT_COVER:
            sx = sy = fmaxf(sx, sy);
            break;
        case PDUI_FIT_FILL:
            break;
        }
        natural = (PduiSize){ natural.width * sx, natural.height * sy };
        pdui_layout(w->child, pdui_constraints_tight(natural.width, natural.height));
    }
    w->child->rel_x = (w->size.width - natural.width) * 0.5f;
    w->child->rel_y = (w->size.height - natural.height) * 0.5f;
}

// ---------------------------------------------------------------------------
// LayoutBuilder
// ---------------------------------------------------------------------------

PduiWidget* pdui_layout_builder(PduiArena* arena, PduiLayoutBuilderFn fn, void* userdata) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_LAYOUT_BUILDER, NULL);

    if (w == NULL)
        return NULL;
    w->as.layout_builder.fn = fn;
    w->as.layout_builder.userdata = userdata;
    w->as.layout_builder.arena = arena;

    return w;
}

void pdui_layout_layout_builder(PduiWidget* w, PduiConstraints c) {
    if (w->as.layout_builder.fn != NULL)
        w->child
            = w->as.layout_builder.fn(w->as.layout_builder.arena, c, w->as.layout_builder.userdata);
    pdui_layout_child_or_min(w, c);
}

// ---------------------------------------------------------------------------
// ColoredBox, DitherBox and Divider
// ---------------------------------------------------------------------------

PduiWidget* pdui_colored_box(PduiArena* arena, LCDColor color, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_COLORED_BOX, child);

    if (w != NULL)
        w->as.colored_box.color = color;

    return w;
}

void pdui_paint_colored_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiPixels r = pdui_pixels(x, y, w->size);
    pd->graphics->fillRect(r.x, r.y, r.width, r.height, w->as.colored_box.color);
}

#define PDUI_DITHER_LEVELS 16

// A 4x4 Bayer matrix, tiled to the SDK's 8x8 pattern. A set bit is white, and
// the last 8 bytes are the mask.
void pdui_dither_pattern(LCDPattern out, float level) {
    static const uint8_t bayer[4][4] = {
        { 0, 8, 2, 10 },
        { 12, 4, 14, 6 },
        { 3, 11, 1, 9 },
        { 15, 7, 13, 5 },
    };
    int black = (int)(pdui_clampf(level, 0.0f, 1.0f) * (float)PDUI_DITHER_LEVELS + 0.5f);
    for (int y = 0; y < 8; y++) {
        out[y] = 0;
        for (int x = 0; x < 8; x++) {
            if (bayer[y % 4][x % 4] >= black)
                out[y] |= (uint8_t)(0x80u >> x);
        }
        out[8 + y] = 0xFF;
    }
}

PduiWidget* pdui_dither_box(PduiArena* arena, float level, PduiWidget* child) {
    uint8_t* pattern = (uint8_t*)pdui_arena_alloc(arena, sizeof(LCDPattern));

    if (pattern == NULL)
        return NULL;
    pdui_dither_pattern(pattern, level);

    return pdui_colored_box(arena, (LCDColor)(uintptr_t)pattern, child);
}

PduiWidget* pdui_divider(PduiArena* arena, float thickness) {
    return pdui_fractionally_sized_box(arena, 1.0f, PDUI_UNSET,
        pdui_sized_box(arena, PDUI_UNSET, (thickness > 0.0f) ? thickness : 1.0f,
            pdui_colored_box(arena, kColorBlack, NULL)));
}

PduiWidget* pdui_vertical_divider(PduiArena* arena, float thickness) {
    return pdui_fractionally_sized_box(arena, PDUI_UNSET, 1.0f,
        pdui_sized_box(arena, (thickness > 0.0f) ? thickness : 1.0f, PDUI_UNSET,
            pdui_colored_box(arena, kColorBlack, NULL)));
}

// ---------------------------------------------------------------------------
// DecoratedBox
// ---------------------------------------------------------------------------

PduiWidget* pdui_decorated_box(PduiArena* arena, PduiDecoration decoration, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_DECORATED_BOX, child);

    if (w != NULL)
        w->as.decorated_box.decoration = decoration;

    return w;
}

void pdui_paint_decorated_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PduiDecoration* d = &w->as.decorated_box.decoration;
    PduiPixels r = pdui_pixels(x, y, w->size);
    int radius = (int)(d->corner_radius + 0.5f);

    if (d->has_fill && radius > 0)
        pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, radius, d->fill);
    else if (d->has_fill)
        pd->graphics->fillRect(r.x, r.y, r.width, r.height, d->fill);

    if (d->border_width > 0.0f)
        pd->graphics->drawRoundRect(
            r.x, r.y, r.width, r.height, radius, (int)(d->border_width + 0.5f), d->border_color);
}
