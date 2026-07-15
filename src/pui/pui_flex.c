// Flex layout: Row, Column, Flex, Wrap, Expanded, Flexible, Spacer.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Constructors
// ---------------------------------------------------------------------------

PuiWidget* pui_flex(
    PuiArena* arena, PuiAxis axis, PuiFlexStyle style, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FLEX, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.flex.children);
    if (kept < 0)
        return NULL;
    w->as.flex.count = kept;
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

PuiWidget* pui_wrap(
    PuiArena* arena, float spacing, float run_spacing, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_WRAP, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.wrap.children);
    if (kept < 0)
        return NULL;
    w->as.wrap.count = kept;
    w->as.wrap.spacing = spacing;
    w->as.wrap.run_spacing = run_spacing;
    return w;
}

static PuiWidget* pui_flexible_make(PuiArena* arena, int flex, int tight, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FLEXIBLE, child);
    if (w == NULL)
        return NULL;
    w->as.flexible.flex = (flex >= 1) ? flex : 1;
    w->as.flexible.tight = tight;
    return w;
}

PuiWidget* pui_expanded(PuiArena* arena, int flex, PuiWidget* child) {
    return pui_flexible_make(arena, flex, 1, child);
}

PuiWidget* pui_flexible(PuiArena* arena, int flex, PuiWidget* child) {
    return pui_flexible_make(arena, flex, 0, child);
}

PuiWidget* pui_spacer(PuiArena* arena, int flex) {
    return pui_expanded(arena, flex, NULL);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pui_layout_flex(PuiWidget* widget, PuiConstraints c) {
    PuiAxis axis = widget->as.flex.axis;
    PuiFlexStyle st = widget->as.flex.style;
    PuiWidget** children = widget->as.flex.children;
    int n = widget->as.flex.count;
    int horizontal = (axis == PUI_AXIS_HORIZONTAL);

    float min_main = horizontal ? c.min_width : c.min_height;
    float max_main = horizontal ? c.max_width : c.max_height;
    float min_cross = horizontal ? c.min_height : c.min_width;
    float max_cross = horizontal ? c.max_height : c.max_width;

    // Children: unbounded main axis; loose cross axis, or tight for STRETCH.
    float child_min_cross
        = (st.cross_axis_alignment == PUI_CROSS_AXIS_ALIGNMENT_STRETCH) ? max_cross : 0.0f;
    PuiConstraints cc = horizontal
        ? (PuiConstraints){ 0.0f, PUI_INFINITY, child_min_cross, max_cross }
        : (PuiConstraints){ child_min_cross, max_cross, 0.0f, PUI_INFINITY };

    // Pass 1: layout non-flex children, tally flex factors. Flex factors
    // need a bounded main axis to divide; on an unbounded one every child is
    // treated as non-flex.
    int distribute = (max_main < PUI_INFINITY);
    float content_main = 0.0f;
    float content_cross = 0.0f;
    int total_flex = 0;
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        if (distribute && ch->kind == PUI_WIDGET_FLEXIBLE) {
            total_flex += ch->as.flexible.flex;
            continue;
        }
        PuiSize s = pui_layout(ch, cc);
        float s_main = horizontal ? s.width : s.height;
        float s_cross = horizontal ? s.height : s.width;
        content_main += s_main;
        if (s_cross > content_cross)
            content_cross = s_cross;
    }
    if (n > 1)
        content_main += st.spacing * (float)(n - 1);

    // Pass 2: split what's left of the main axis between flex children.
    if (total_flex > 0) {
        float free_main = max_main - content_main;
        if (free_main < 0.0f)
            free_main = 0.0f;
        float unit = free_main / (float)total_flex;
        for (int i = 0; i < n; i++) {
            PuiWidget* ch = children[i];
            if (ch->kind != PUI_WIDGET_FLEXIBLE)
                continue;
            float extent = unit * (float)ch->as.flexible.flex;
            PuiConstraints fc = cc;
            if (horizontal) {
                fc.max_width = extent;
                fc.min_width = ch->as.flexible.tight ? extent : 0.0f;
            } else {
                fc.max_height = extent;
                fc.min_height = ch->as.flexible.tight ? extent : 0.0f;
            }
            PuiSize s = pui_layout(ch, fc);
            float s_main = horizontal ? s.width : s.height;
            float s_cross = horizontal ? s.height : s.width;
            content_main += s_main;
            if (s_cross > content_cross)
                content_cross = s_cross;
        }
    }

    float own_main = (st.main_axis_size == PUI_MAIN_AXIS_SIZE_MAX && max_main < PUI_INFINITY)
        ? max_main
        : content_main;
    own_main = pui_clampf(own_main, min_main, max_main);
    float own_cross = pui_clampf(content_cross, min_cross, max_cross);

    // Distribute leftover main-axis space.
    float leftover = own_main - content_main;
    if (leftover < 0.0f)
        leftover = 0.0f; // children overflow; keep start-packed
    float lead = 0.0f;
    float gap = st.spacing;
    switch (st.main_axis_alignment) {
    case PUI_MAIN_AXIS_ALIGNMENT_START:
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_CENTER:
        lead = leftover * 0.5f;
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_END:
        lead = leftover;
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN:
        if (n > 1)
            gap += leftover / (float)(n - 1);
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND:
        if (n > 0) {
            float unit = leftover / (float)n;
            lead = unit * 0.5f;
            gap += unit;
        }
        break;
    case PUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY: {
        float unit = leftover / (float)(n + 1);
        lead = unit;
        gap += unit;
        break;
    }
    }

    float pos = lead;
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        float s_main = horizontal ? ch->size.width : ch->size.height;
        float s_cross = horizontal ? ch->size.height : ch->size.width;
        float cross_off = 0.0f;
        switch (st.cross_axis_alignment) {
        case PUI_CROSS_AXIS_ALIGNMENT_START:
        case PUI_CROSS_AXIS_ALIGNMENT_STRETCH:
            break;
        case PUI_CROSS_AXIS_ALIGNMENT_CENTER:
            cross_off = (own_cross - s_cross) * 0.5f;
            break;
        case PUI_CROSS_AXIS_ALIGNMENT_END:
            cross_off = own_cross - s_cross;
            break;
        }
        ch->rel_x = horizontal ? pos : cross_off;
        ch->rel_y = horizontal ? cross_off : pos;
        pos += s_main + gap;
    }

    widget->size = horizontal ? (PuiSize){ own_main, own_cross } : (PuiSize){ own_cross, own_main };
}

void pui_layout_wrap(PuiWidget* widget, PuiConstraints c) {
    PuiWidget** children = widget->as.wrap.children;
    int n = widget->as.wrap.count;
    float spacing = widget->as.wrap.spacing;
    float run_spacing = widget->as.wrap.run_spacing;
    float limit = c.max_width;

    // Items get a loose copy of the incoming width and an unbounded height.
    PuiConstraints cc = { 0.0f, limit, 0.0f, PUI_INFINITY };

    float widest_run = 0.0f;
    float run_x = 0.0f; // next item's x within the current run
    float run_height = 0.0f; // tallest item in the current run
    float top = 0.0f; // y of the current run
    int run_start = 0;

    for (int i = 0; i < n; i++) {
        PuiSize s = pui_layout(children[i], cc);
        float advance = (i > run_start) ? spacing + s.width : s.width;
        if (i > run_start && run_x + advance > limit) {
            // Close the run: y offsets were unknown until now.
            for (int j = run_start; j < i; j++)
                children[j]->rel_y = top;
            if (run_x > widest_run)
                widest_run = run_x;
            top += run_height + run_spacing;
            run_start = i;
            run_x = 0.0f;
            run_height = 0.0f;
        }
        children[i]->rel_x = (i > run_start) ? run_x + spacing : 0.0f;
        run_x = children[i]->rel_x + s.width;
        if (s.height > run_height)
            run_height = s.height;
    }
    for (int j = run_start; j < n; j++)
        children[j]->rel_y = top;
    if (run_x > widest_run)
        widest_run = run_x;
    float total_height = (n > 0) ? top + run_height : 0.0f;

    widget->size = pui_constraints_constrain(c, (PuiSize){ widest_run, total_height });
}
