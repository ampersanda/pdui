// Row, Column, Flex, Expanded, Flexible, Spacer and Wrap.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Flex
// ---------------------------------------------------------------------------

PuiWidget* pui_flex(
    PuiArena* arena, PuiAxis axis, PuiFlexStyle style, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_FLEX, children, count);
    if (w == NULL)
        return NULL;
    w->as.flex.axis = axis;
    w->as.flex.style = style;
    return w;
}

PuiWidget* pui_row(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count) {
    return pui_flex(arena, PUI_AXIS_HORIZONTAL, style, children, count);
}

PuiWidget* pui_column(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count) {
    return pui_flex(arena, PUI_AXIS_VERTICAL, style, children, count);
}

static PuiWidget* pui_flex_child(PuiArena* arena, int flex, int tight, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FLEXIBLE, child);
    if (w == NULL)
        return NULL;
    w->as.flexible.flex = (flex >= 1) ? flex : 1;
    w->as.flexible.tight = tight;
    return w;
}

PuiWidget* pui_expanded(PuiArena* arena, int flex, PuiWidget* child) {
    return pui_flex_child(arena, flex, 1, child);
}

PuiWidget* pui_flexible(PuiArena* arena, int flex, PuiWidget* child) {
    return pui_flex_child(arena, flex, 0, child);
}

PuiWidget* pui_spacer(PuiArena* arena, int flex) {
    return pui_expanded(arena, flex, NULL);
}

// How leftover space turns into a gap before the first child and between all.
static void pui_flex_distribute(
    PuiMainAxisAlignment alignment, float leftover, int count, float* lead, float* gap) {
    float n = (float)count;
    switch (alignment) {
    case PUI_MAIN_AXIS_ALIGNMENT_START:
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_CENTER:
        *lead = leftover * 0.5f;
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_END:
        *lead = leftover;
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN:
        if (count > 1)
            *gap += leftover / (n - 1.0f);
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND:
        *lead = leftover / n * 0.5f;
        *gap += leftover / n;
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY:
        *lead = leftover / (n + 1.0f);
        *gap += leftover / (n + 1.0f);
        break;
    }
}

static float pui_flex_cross_offset(PuiCrossAxisAlignment alignment, float space) {
    switch (alignment) {
    case PUI_CROSS_AXIS_ALIGNMENT_START:
    case PUI_CROSS_AXIS_ALIGNMENT_STRETCH:
        return 0.0f;
    case PUI_CROSS_AXIS_ALIGNMENT_CENTER:
        return space * 0.5f;
    case PUI_CROSS_AXIS_ALIGNMENT_END:
        return space;
    }
    return 0.0f;
}

void pui_layout_flex(PuiWidget* w, PuiConstraints c) {
    PuiAxis axis = w->as.flex.axis;
    PuiFlexStyle style = w->as.flex.style;
    c = pui_swap_constraints(axis, c); // from here, width is the main axis
    int stretch = (style.cross_axis_alignment == PUI_CROSS_AXIS_ALIGNMENT_STRETCH);
    PuiConstraints loose = { 0.0f, PUI_INFINITY, stretch ? c.max_height : 0.0f, c.max_height };

    // There are shares to hand out only when the main axis is bounded.
    int bounded = (c.max_width < PUI_INFINITY);
    PuiSize content = { 0.0f, 0.0f };
    int total_flex = 0;
    for (int i = 0; i < w->count; i++) {
        PuiWidget* child = w->children[i];
        if (bounded && child->kind == PUI_WIDGET_FLEXIBLE) {
            total_flex += child->as.flexible.flex;
            continue;
        }
        PuiSize size = pui_swap_size(axis, pui_layout(child, pui_swap_constraints(axis, loose)));
        content.width += size.width;
        content.height = fmaxf(content.height, size.height);
    }
    if (w->count > 1)
        content.width += style.spacing * (float)(w->count - 1);
    float share
        = (total_flex > 0) ? fmaxf(c.max_width - content.width, 0.0f) / (float)total_flex : 0.0f;
    for (int i = 0; i < w->count && total_flex > 0; i++) {
        PuiWidget* child = w->children[i];
        if (child->kind != PUI_WIDGET_FLEXIBLE)
            continue;
        PuiConstraints fc = loose;
        fc.max_width = share * (float)child->as.flexible.flex;
        fc.min_width = child->as.flexible.tight ? fc.max_width : 0.0f;
        PuiSize size = pui_swap_size(axis, pui_layout(child, pui_swap_constraints(axis, fc)));
        content.width += size.width;
        content.height = fmaxf(content.height, size.height);
    }

    PuiSize own = content;
    if (style.main_axis_size == PUI_MAIN_AXIS_SIZE_MAX)
        own.width = pui_fill(c.max_width, content.width);
    own = pui_constraints_constrain(c, own);

    float pos = 0.0f;
    float gap = style.spacing;
    float leftover = fmaxf(own.width - content.width, 0.0f);
    pui_flex_distribute(style.main_axis_alignment, leftover, w->count, &pos, &gap);
    for (int i = 0; i < w->count; i++) {
        PuiSize size = pui_swap_size(axis, w->children[i]->size);
        pui_place(w->children[i], axis, pos,
            pui_flex_cross_offset(style.cross_axis_alignment, own.height - size.height));
        pos += size.width + gap;
    }
    w->size = pui_swap_size(axis, own);
}

// ---------------------------------------------------------------------------
// Wrap
// ---------------------------------------------------------------------------

PuiWidget* pui_wrap(
    PuiArena* arena, float spacing, float run_spacing, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_WRAP, children, count);
    if (w == NULL)
        return NULL;
    w->as.wrap.spacing = spacing;
    w->as.wrap.run_spacing = run_spacing;
    return w;
}

void pui_layout_wrap(PuiWidget* w, PuiConstraints c) {
    PuiConstraints loose = { 0.0f, c.max_width, 0.0f, PUI_INFINITY };
    float widest = 0.0f;
    float x = 0.0f; // end of the current run
    float top = 0.0f;
    float run_height = 0.0f;
    for (int i = 0; i < w->count; i++) {
        PuiWidget* child = w->children[i];
        PuiSize size = pui_layout(child, loose);
        float start = (i > 0) ? x + w->as.wrap.spacing : 0.0f;
        if (i > 0 && start + size.width > c.max_width) {
            top += run_height + w->as.wrap.run_spacing;
            run_height = 0.0f;
            start = 0.0f;
        }
        child->rel_x = start;
        child->rel_y = top;
        x = start + size.width;
        widest = fmaxf(widest, x);
        run_height = fmaxf(run_height, size.height);
    }
    w->size = pui_constraints_constrain(c, (PuiSize){ widest, top + run_height });
}
