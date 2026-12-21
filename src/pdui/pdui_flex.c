// Row, Column, Flex, Expanded, Flexible, Spacer and Wrap.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// Flex
// ---------------------------------------------------------------------------

PduiWidget* pdui_flex(
    PduiArena* arena, PduiAxis axis, PduiFlexStyle style, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_FLEX, children, count);

    if (w == NULL)
        return NULL;
    w->as.flex.axis = axis;
    w->as.flex.style = style;

    return w;
}

PduiWidget* pdui_row(
    PduiArena* arena, PduiFlexStyle style, PduiWidget* const* children, int count) {
    return pdui_flex(arena, PDUI_AXIS_HORIZONTAL, style, children, count);
}

PduiWidget* pdui_column(
    PduiArena* arena, PduiFlexStyle style, PduiWidget* const* children, int count) {
    return pdui_flex(arena, PDUI_AXIS_VERTICAL, style, children, count);
}

static PduiWidget* pdui_flex_child(PduiArena* arena, int flex, int tight, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_FLEXIBLE, child);

    if (w == NULL)
        return NULL;
    w->as.flexible.flex = (flex >= 1) ? flex : 1;
    w->as.flexible.tight = tight;

    return w;
}

PduiWidget* pdui_expanded(PduiArena* arena, int flex, PduiWidget* child) {
    return pdui_flex_child(arena, flex, 1, child);
}

PduiWidget* pdui_flexible(PduiArena* arena, int flex, PduiWidget* child) {
    return pdui_flex_child(arena, flex, 0, child);
}

PduiWidget* pdui_spacer(PduiArena* arena, int flex) {
    return pdui_expanded(arena, flex, NULL);
}

// How leftover space turns into a gap before the first child and between all.
static void pdui_flex_distribute(
    PduiMainAxisAlignment alignment, float leftover, int count, float* lead, float* gap) {
    float n = (float)count;

    switch (alignment) {
    case PDUI_MAIN_AXIS_ALIGNMENT_START:
        break;
    case PDUI_MAIN_AXIS_ALIGNMENT_CENTER:
        *lead = leftover * 0.5f;
        break;
    case PDUI_MAIN_AXIS_ALIGNMENT_END:
        *lead = leftover;
        break;
    case PDUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN:
        if (count > 1)
            *gap += leftover / (n - 1.0f);
        break;
    case PDUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND:
        *lead = leftover / n * 0.5f;
        *gap += leftover / n;
        break;
    case PDUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY:
        *lead = leftover / (n + 1.0f);
        *gap += leftover / (n + 1.0f);
        break;
    }
}

static float pdui_flex_cross_offset(PduiCrossAxisAlignment alignment, float space) {
    switch (alignment) {
    case PDUI_CROSS_AXIS_ALIGNMENT_START:
    case PDUI_CROSS_AXIS_ALIGNMENT_STRETCH:
        return 0.0f;
    case PDUI_CROSS_AXIS_ALIGNMENT_CENTER:
        return space * 0.5f;
    case PDUI_CROSS_AXIS_ALIGNMENT_END:
        return space;
    }

    return 0.0f;
}

void pdui_layout_flex(PduiWidget* w, PduiConstraints c) {
    PduiAxis axis = w->as.flex.axis;
    PduiFlexStyle style = w->as.flex.style;
    c = pdui_swap_constraints(axis, c); // from here, width is the main axis
    int stretch = (style.cross_axis_alignment == PDUI_CROSS_AXIS_ALIGNMENT_STRETCH);
    PduiConstraints loose = { 0.0f, PDUI_INFINITY, stretch ? c.max_height : 0.0f, c.max_height };

    // There are shares to hand out only when the main axis is bounded.
    int bounded = (c.max_width < PDUI_INFINITY);
    PduiSize content = { 0.0f, 0.0f };
    int total_flex = 0;
    for (int i = 0; i < w->count; i++) {
        PduiWidget* child = w->children[i];

        if (bounded && child->kind == PDUI_WIDGET_FLEXIBLE) {
            total_flex += child->as.flexible.flex;
            continue;
        }
        PduiSize size
            = pdui_swap_size(axis, pdui_layout(child, pdui_swap_constraints(axis, loose)));
        content.width += size.width;
        content.height = fmaxf(content.height, size.height);
    }

    if (w->count > 1)
        content.width += style.spacing * (float)(w->count - 1);
    float share
        = (total_flex > 0) ? fmaxf(c.max_width - content.width, 0.0f) / (float)total_flex : 0.0f;
    for (int i = 0; i < w->count && total_flex > 0; i++) {
        PduiWidget* child = w->children[i];

        if (child->kind != PDUI_WIDGET_FLEXIBLE)
            continue;
        PduiConstraints fc = loose;
        fc.max_width = share * (float)child->as.flexible.flex;
        fc.min_width = child->as.flexible.tight ? fc.max_width : 0.0f;
        PduiSize size = pdui_swap_size(axis, pdui_layout(child, pdui_swap_constraints(axis, fc)));
        content.width += size.width;
        content.height = fmaxf(content.height, size.height);
    }

    PduiSize own = content;

    if (style.main_axis_size == PDUI_MAIN_AXIS_SIZE_MAX)
        own.width = pdui_fill(c.max_width, content.width);
    own = pdui_constraints_constrain(c, own);

    float pos = 0.0f;
    float gap = style.spacing;
    float leftover = fmaxf(own.width - content.width, 0.0f);
    pdui_flex_distribute(style.main_axis_alignment, leftover, w->count, &pos, &gap);
    for (int i = 0; i < w->count; i++) {
        PduiSize size = pdui_swap_size(axis, w->children[i]->size);
        pdui_place(w->children[i], axis, pos,
            pdui_flex_cross_offset(style.cross_axis_alignment, own.height - size.height));
        pos += size.width + gap;
    }
    w->size = pdui_swap_size(axis, own);
}

// ---------------------------------------------------------------------------
// Wrap
// ---------------------------------------------------------------------------

PduiWidget* pdui_wrap(
    PduiArena* arena, float spacing, float run_spacing, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_WRAP, children, count);

    if (w == NULL)
        return NULL;
    w->as.wrap.spacing = spacing;
    w->as.wrap.run_spacing = run_spacing;

    return w;
}

void pdui_layout_wrap(PduiWidget* w, PduiConstraints c) {
    PduiConstraints loose = { 0.0f, c.max_width, 0.0f, PDUI_INFINITY };
    float widest = 0.0f;
    float x = 0.0f; // end of the current run
    float top = 0.0f;
    float run_height = 0.0f;
    for (int i = 0; i < w->count; i++) {
        PduiWidget* child = w->children[i];
        PduiSize size = pdui_layout(child, loose);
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
    w->size = pdui_constraints_constrain(c, (PduiSize){ widest, top + run_height });
}
