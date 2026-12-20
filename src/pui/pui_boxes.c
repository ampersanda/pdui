// Boxes that size, inset or fill: SizedBox, Padding, FractionallySizedBox,
// ConstrainedBox, AspectRatio, FittedBox, AnimatedBox, LayoutBuilder,
// ColoredBox, DitherBox, DecoratedBox and Divider.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// SizedBox and AnimatedBox
// ---------------------------------------------------------------------------

PuiWidget* pui_sized_box(PuiArena* arena, float width, float height, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.sized_box.width = width;
    w->as.sized_box.height = height;
    return w;
}

void pui_layout_sized_box(PuiWidget* w, PuiConstraints c) {
    if (w->as.sized_box.width >= 0.0f)
        c.min_width = c.max_width = pui_clampf(w->as.sized_box.width, c.min_width, c.max_width);
    if (w->as.sized_box.height >= 0.0f)
        c.min_height = c.max_height
            = pui_clampf(w->as.sized_box.height, c.min_height, c.max_height);
    pui_layout_child_or_min(w, c);
}

static float pui_animate_extent(float current, float target, float dt) {
    if (current < 0.0f || target < 0.0f)
        return target; // PUI_UNSET cannot be eased
    return pui_approach(current, target, 10.0f, dt);
}

PuiWidget* pui_animated_box(PuiArena* arena, PuiAnimatedBoxState* state, float width, float height,
    float dt, PuiWidget* child) {
    if (state == NULL)
        return pui_sized_box(arena, width, height, child);
    if (!state->init)
        *state = (PuiAnimatedBoxState){ width, height, 1 };
    state->width = pui_animate_extent(state->width, width, dt);
    state->height = pui_animate_extent(state->height, height, dt);
    return pui_sized_box(arena, state->width, state->height, child);
}

// ---------------------------------------------------------------------------
// Padding
// ---------------------------------------------------------------------------

PuiWidget* pui_padding(PuiArena* arena, PuiEdgeInsets insets, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PADDING, child);
    if (w != NULL)
        w->as.padding.insets = insets;
    return w;
}

PuiWidget* pui_padding_all(PuiArena* arena, float inset, PuiWidget* child) {
    return pui_padding(arena, pui_edge_insets_all(inset), child);
}

void pui_layout_with_insets(PuiWidget* w, PuiConstraints c, PuiEdgeInsets in) {
    float h = in.left + in.right;
    float v = in.top + in.bottom;
    PuiSize content = { 0.0f, 0.0f };
    if (w->child != NULL) {
        PuiConstraints inner;
        inner.max_width = fmaxf(c.max_width - h, 0.0f);
        inner.max_height = fmaxf(c.max_height - v, 0.0f);
        inner.min_width = pui_clampf(c.min_width - h, 0.0f, inner.max_width);
        inner.min_height = pui_clampf(c.min_height - v, 0.0f, inner.max_height);
        content = pui_layout(w->child, inner);
        w->child->rel_x = in.left;
        w->child->rel_y = in.top;
    }
    w->size = pui_constraints_constrain(c, (PuiSize){ content.width + h, content.height + v });
}

// ---------------------------------------------------------------------------
// FractionallySizedBox
// ---------------------------------------------------------------------------

PuiWidget* pui_fractionally_sized_box(
    PuiArena* arena, float width_factor, float height_factor, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FRACTIONALLY_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.fractionally_sized_box.width_factor = width_factor;
    w->as.fractionally_sized_box.height_factor = height_factor;
    return w;
}

void pui_layout_fractionally_sized_box(PuiWidget* w, PuiConstraints c) {
    float width_factor = w->as.fractionally_sized_box.width_factor;
    float height_factor = w->as.fractionally_sized_box.height_factor;
    PuiConstraints inner = c;
    if (width_factor >= 0.0f)
        inner.min_width = inner.max_width = c.max_width * width_factor;
    if (height_factor >= 0.0f)
        inner.min_height = inner.max_height = c.max_height * height_factor;
    pui_layout_child_or_min(w, inner);
    w->size = pui_constraints_constrain(c, w->size);
}

// ---------------------------------------------------------------------------
// ConstrainedBox
// ---------------------------------------------------------------------------

PuiWidget* pui_constrained_box(PuiArena* arena, PuiConstraints extra, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_CONSTRAINED_BOX, child);
    if (w != NULL)
        w->as.constrained_box.extra = extra;
    return w;
}

void pui_layout_constrained_box(PuiWidget* w, PuiConstraints c) {
    PuiConstraints extra = w->as.constrained_box.extra;
    pui_layout_child_or_min(w,
        (PuiConstraints){
            pui_clampf(extra.min_width, c.min_width, c.max_width),
            pui_clampf(extra.max_width, c.min_width, c.max_width),
            pui_clampf(extra.min_height, c.min_height, c.max_height),
            pui_clampf(extra.max_height, c.min_height, c.max_height),
        });
}

// ---------------------------------------------------------------------------
// AspectRatio
// ---------------------------------------------------------------------------

PuiWidget* pui_aspect_ratio(PuiArena* arena, float ratio, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ASPECT_RATIO, child);
    if (w != NULL)
        w->as.aspect_ratio.ratio = (ratio > 0.0f) ? ratio : 1.0f;
    return w;
}

void pui_layout_aspect_ratio(PuiWidget* w, PuiConstraints c) {
    float ratio = w->as.aspect_ratio.ratio;
    PuiSize size = { .width = pui_fill(c.max_width, pui_fill(c.max_height * ratio, c.min_width)) };
    size.height = size.width / ratio;
    if (size.height > c.max_height)
        size = (PuiSize){ c.max_height * ratio, c.max_height };
    w->size = pui_constraints_constrain(c, size);
    if (w->child != NULL)
        pui_layout(w->child, pui_constraints_tight(w->size.width, w->size.height));
}

// ---------------------------------------------------------------------------
// FittedBox
// ---------------------------------------------------------------------------

PuiWidget* pui_fitted_box(PuiArena* arena, PuiBoxFit fit, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FITTED_BOX, child);
    if (w != NULL)
        w->as.fitted_box.fit = fit;
    return w;
}

void pui_layout_fitted_box(PuiWidget* w, PuiConstraints c) {
    pui_layout_child_or_min(w, pui_constraints_loose(PUI_INFINITY, PUI_INFINITY));
    PuiSize natural = w->size;
    w->size = pui_constraints_constrain(c,
        (PuiSize){ pui_fill(c.max_width, natural.width), pui_fill(c.max_height, natural.height) });
    if (w->child == NULL) {
        w->size = (PuiSize){ c.min_width, c.min_height };
        return;
    }
    if (natural.width > 0.0f && natural.height > 0.0f && w->size.width > 0.0f
        && w->size.height > 0.0f) {
        float sx = w->size.width / natural.width;
        float sy = w->size.height / natural.height;
        switch (w->as.fitted_box.fit) {
        case PUI_FIT_CONTAIN:
            sx = sy = fminf(sx, sy);
            break;
        case PUI_FIT_COVER:
            sx = sy = fmaxf(sx, sy);
            break;
        case PUI_FIT_FILL:
            break;
        }
        natural = (PuiSize){ natural.width * sx, natural.height * sy };
        pui_layout(w->child, pui_constraints_tight(natural.width, natural.height));
    }
    w->child->rel_x = (w->size.width - natural.width) * 0.5f;
    w->child->rel_y = (w->size.height - natural.height) * 0.5f;
}

// ---------------------------------------------------------------------------
// LayoutBuilder
// ---------------------------------------------------------------------------

PuiWidget* pui_layout_builder(PuiArena* arena, PuiLayoutBuilderFn fn, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_LAYOUT_BUILDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.layout_builder.fn = fn;
    w->as.layout_builder.userdata = userdata;
    w->as.layout_builder.arena = arena;
    return w;
}

void pui_layout_layout_builder(PuiWidget* w, PuiConstraints c) {
    if (w->as.layout_builder.fn != NULL)
        w->child
            = w->as.layout_builder.fn(w->as.layout_builder.arena, c, w->as.layout_builder.userdata);
    pui_layout_child_or_min(w, c);
}

// ---------------------------------------------------------------------------
// ColoredBox, DitherBox and Divider
// ---------------------------------------------------------------------------

PuiWidget* pui_colored_box(PuiArena* arena, LCDColor color, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_COLORED_BOX, child);
    if (w != NULL)
        w->as.colored_box.color = color;
    return w;
}

void pui_paint_colored_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiPixels r = pui_pixels(x, y, w->size);
    pd->graphics->fillRect(r.x, r.y, r.width, r.height, w->as.colored_box.color);
}

#define PUI_DITHER_LEVELS 16

// A 4x4 Bayer matrix, tiled to the SDK's 8x8 pattern. A set bit is white, and
// the last 8 bytes are the mask.
static void pui_dither_pattern(LCDPattern out, int level) {
    static const uint8_t bayer[4][4] = {
        { 0, 8, 2, 10 },
        { 12, 4, 14, 6 },
        { 3, 11, 1, 9 },
        { 15, 7, 13, 5 },
    };
    for (int y = 0; y < 8; y++) {
        out[y] = 0;
        for (int x = 0; x < 8; x++) {
            if (bayer[y % 4][x % 4] >= level)
                out[y] |= (uint8_t)(0x80u >> x);
        }
        out[8 + y] = 0xFF;
    }
}

PuiWidget* pui_dither_box(PuiArena* arena, float level, PuiWidget* child) {
    uint8_t* pattern = (uint8_t*)pui_arena_alloc(arena, sizeof(LCDPattern));
    if (pattern == NULL)
        return NULL;
    pui_dither_pattern(
        pattern, (int)(pui_clampf(level, 0.0f, 1.0f) * (float)PUI_DITHER_LEVELS + 0.5f));
    return pui_colored_box(arena, (LCDColor)(uintptr_t)pattern, child);
}

PuiWidget* pui_divider(PuiArena* arena, float thickness) {
    return pui_fractionally_sized_box(arena, 1.0f, PUI_UNSET,
        pui_sized_box(arena, PUI_UNSET, (thickness > 0.0f) ? thickness : 1.0f,
            pui_colored_box(arena, kColorBlack, NULL)));
}

PuiWidget* pui_vertical_divider(PuiArena* arena, float thickness) {
    return pui_fractionally_sized_box(arena, PUI_UNSET, 1.0f,
        pui_sized_box(arena, (thickness > 0.0f) ? thickness : 1.0f, PUI_UNSET,
            pui_colored_box(arena, kColorBlack, NULL)));
}

// ---------------------------------------------------------------------------
// DecoratedBox
// ---------------------------------------------------------------------------

PuiWidget* pui_decorated_box(PuiArena* arena, PuiDecoration decoration, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DECORATED_BOX, child);
    if (w != NULL)
        w->as.decorated_box.decoration = decoration;
    return w;
}

void pui_paint_decorated_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PuiDecoration* d = &w->as.decorated_box.decoration;
    PuiPixels r = pui_pixels(x, y, w->size);
    int radius = (int)(d->corner_radius + 0.5f);
    if (d->has_fill && radius > 0)
        pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, radius, d->fill);
    else if (d->has_fill)
        pd->graphics->fillRect(r.x, r.y, r.width, r.height, d->fill);
    if (d->border_width > 0.0f)
        pd->graphics->drawRoundRect(
            r.x, r.y, r.width, r.height, radius, (int)(d->border_width + 0.5f), d->border_color);
}
