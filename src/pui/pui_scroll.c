// Scrollables: ListView, GridView, ListView.builder, the scrollbar, and the
// scroll-physics simulation.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Scroll physics
// ---------------------------------------------------------------------------

void pui_scroll_by(PuiScrollSim* sim, float delta) {
    sim->offset += delta;
    sim->velocity = 0.0f;
    sim->has_target = 0;
}

void pui_scroll_fling(PuiScrollSim* sim, float velocity) {
    sim->velocity = velocity;
    sim->has_target = 0;
}

void pui_scroll_to(PuiScrollSim* sim, float target) {
    sim->target = target;
    sim->has_target = 1;
    sim->velocity = 0.0f;
}

int pui_scroll_settled(const PuiScrollSim* sim) {
    return !sim->has_target && sim->velocity == 0.0f;
}

float pui_scroll_tick(PuiScrollSim* sim, float dt, float max_scroll) {
    if (dt < 0.0f)
        dt = 0.0f;
    if (max_scroll < 0.0f)
        max_scroll = 0.0f;
    if (sim->has_target) {
        // Exponential ease toward the (clamped) target; frame-rate
        // independent via the expf factor.
        float target = pui_clampf(sim->target, 0.0f, max_scroll);
        sim->offset += (target - sim->offset) * (1.0f - expf(-12.0f * dt));
        if (fabsf(target - sim->offset) < 0.5f) {
            sim->offset = target;
            sim->has_target = 0;
        }
    } else if (sim->velocity != 0.0f) {
        sim->offset += sim->velocity * dt;
        sim->velocity *= expf(-4.0f * dt);
        if (fabsf(sim->velocity) < 2.0f)
            sim->velocity = 0.0f;
    }
    if (sim->offset < 0.0f) {
        sim->offset = 0.0f;
        sim->velocity = 0.0f;
    } else if (sim->offset > max_scroll) {
        sim->offset = max_scroll;
        sim->velocity = 0.0f;
    }
    return sim->offset;
}

// ---------------------------------------------------------------------------
// Scrollbar
// ---------------------------------------------------------------------------

// Built-in bar: 4px gutter at the trailing edge, 1px frame, 2px thumb.
static void pui_scrollbar_builtin(PlaydateAPI* pd, PuiRect track, PuiRect thumb, void* userdata) {
    (void)userdata;
    pd->graphics->fillRect((int)track.x, (int)track.y, (int)(track.width + 0.5f),
        (int)(track.height + 0.5f), kColorWhite);
    pd->graphics->drawRect((int)track.x, (int)track.y, (int)(track.width + 0.5f),
        (int)(track.height + 0.5f), kColorBlack);
    pd->graphics->fillRect((int)(thumb.x + 1.0f), (int)(thumb.y + 1.0f),
        (int)(thumb.width - 2.0f + 0.5f), (int)(thumb.height - 2.0f + 0.5f), kColorBlack);
}

void pui_draw_scrollbar(PlaydateAPI* pd, PuiAxis axis, float x, float y, PuiSize size, float offset,
    float content, PuiScrollbarMode mode, PuiScrollbarDraw draw, void* userdata) {
    if (mode == PUI_SCROLLBAR_HIDDEN)
        return;
    float viewport = (axis == PUI_AXIS_VERTICAL) ? size.height : size.width;
    if (content <= viewport || content <= 0.0f)
        return; // nothing to scroll
    float track_len = viewport;
    float thumb_len = viewport / content * track_len;
    if (thumb_len < 8.0f)
        thumb_len = 8.0f;
    float max_scroll = content - viewport;
    float frac = (max_scroll > 0.0f) ? offset / max_scroll : 0.0f;
    frac = pui_clampf(frac, 0.0f, 1.0f);
    float thumb_pos = frac * (track_len - thumb_len);
    PuiRect track, thumb;
    if (axis == PUI_AXIS_VERTICAL) {
        track = (PuiRect){ x + size.width - 4.0f, y, 4.0f, viewport };
        thumb = (PuiRect){ track.x, y + thumb_pos, 4.0f, thumb_len };
    } else {
        track = (PuiRect){ x, y + size.height - 4.0f, viewport, 4.0f };
        thumb = (PuiRect){ x + thumb_pos, track.y, thumb_len, 4.0f };
    }
    if (draw == NULL)
        draw = pui_scrollbar_builtin;
    draw(pd, track, thumb, userdata);
}

// Smallest offset change that reveals [item_start, item_end) in `viewport`.
float pui_reveal(float offset, float viewport, float item_start, float item_end, float max_scroll) {
    if (item_start < offset)
        offset = item_start;
    else if (item_end > offset + viewport)
        offset = item_end - viewport;
    return pui_clampf(offset, 0.0f, max_scroll);
}

// ---------------------------------------------------------------------------
// ListView
// ---------------------------------------------------------------------------

PuiWidget* pui_list_view(
    PuiArena* arena, PuiListViewStyle style, float offset, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_LIST_VIEW, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.list_view.children);
    if (kept < 0)
        return NULL;
    w->as.list_view.count = kept;
    w->as.list_view.style = style;
    w->as.list_view.offset = offset;
    w->as.list_view.content_main = 0.0f;
    return w;
}

float pui_list_view_max_scroll(const PuiWidget* list_view) {
    if (list_view == NULL || list_view->kind != PUI_WIDGET_LIST_VIEW)
        return 0.0f;
    float viewport = (list_view->as.list_view.style.axis == PUI_AXIS_VERTICAL)
        ? list_view->size.height
        : list_view->size.width;
    float max = list_view->as.list_view.content_main - viewport;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_list_view_reveal_offset(const PuiWidget* list_view, int index) {
    if (list_view == NULL || list_view->kind != PUI_WIDGET_LIST_VIEW)
        return 0.0f;
    int n = list_view->as.list_view.count;
    if (n == 0)
        return list_view->as.list_view.offset;
    if (index < 0)
        index = 0;
    if (index >= n)
        index = n - 1;
    const PuiWidget* ch = list_view->as.list_view.children[index];
    int vertical = (list_view->as.list_view.style.axis == PUI_AXIS_VERTICAL);
    float offset = list_view->as.list_view.offset;
    float start = (vertical ? ch->rel_y : ch->rel_x) + offset;
    float extent = vertical ? ch->size.height : ch->size.width;
    float viewport = vertical ? list_view->size.height : list_view->size.width;
    return pui_reveal(offset, viewport, start, start + extent, pui_list_view_max_scroll(list_view));
}

void pui_layout_list_view(PuiWidget* widget, PuiConstraints constraints) {
    // Items: tight cross axis (viewport extent), unbounded main axis.
    PuiWidget** children = widget->as.list_view.children;
    int n = widget->as.list_view.count;
    float spacing = widget->as.list_view.style.spacing;
    int vertical = (widget->as.list_view.style.axis == PUI_AXIS_VERTICAL);
    float max_cross = vertical ? constraints.max_width : constraints.max_height;
    PuiConstraints cc = vertical ? (PuiConstraints){ 0.0f, max_cross, 0.0f, PUI_INFINITY }
                                 : (PuiConstraints){ 0.0f, PUI_INFINITY, 0.0f, max_cross };
    if (max_cross < PUI_INFINITY) {
        if (vertical)
            cc.min_width = max_cross;
        else
            cc.min_height = max_cross;
    }
    float pos = 0.0f;
    float widest_cross = 0.0f;
    for (int i = 0; i < n; i++) {
        PuiSize s = pui_layout(children[i], cc);
        float s_main = vertical ? s.height : s.width;
        float s_cross = vertical ? s.width : s.height;
        if (vertical) {
            children[i]->rel_x = 0.0f;
            children[i]->rel_y = pos - widget->as.list_view.offset;
        } else {
            children[i]->rel_x = pos - widget->as.list_view.offset;
            children[i]->rel_y = 0.0f;
        }
        pos += s_main + spacing;
        if (s_cross > widest_cross)
            widest_cross = s_cross;
    }
    float content = (n > 0) ? pos - spacing : 0.0f;
    widget->as.list_view.content_main = content;
    float max_main = vertical ? constraints.max_height : constraints.max_width;
    float own_main = (max_main < PUI_INFINITY) ? max_main : content;
    float own_cross = (max_cross < PUI_INFINITY) ? max_cross : widest_cross;
    widget->size = pui_constraints_constrain(constraints,
        vertical ? (PuiSize){ own_cross, own_main } : (PuiSize){ own_main, own_cross });
}

void pui_paint_list_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    // Clip to the viewport, cull items entirely outside it, then draw the
    // scrollbar on top.
    int vertical = (widget->as.list_view.style.axis == PUI_AXIS_VERTICAL);
    float main_extent = vertical ? widget->size.height : widget->size.width;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    for (int i = 0; i < widget->as.list_view.count; i++) {
        const PuiWidget* ch = widget->as.list_view.children[i];
        float start = vertical ? ch->rel_y : ch->rel_x;
        float extent = vertical ? ch->size.height : ch->size.width;
        if (start + extent <= 0.0f || start >= main_extent)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_draw_scrollbar(pd, widget->as.list_view.style.axis, x, y, widget->size,
        widget->as.list_view.offset, widget->as.list_view.content_main,
        widget->as.list_view.style.scrollbar, widget->as.list_view.style.scrollbar_draw,
        widget->as.list_view.style.scrollbar_userdata);
    pui_pop_clip(pd);
}

// ---------------------------------------------------------------------------
// GridView
// ---------------------------------------------------------------------------

PuiWidget* pui_grid_view(
    PuiArena* arena, PuiGridViewStyle style, float offset, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_GRID_VIEW, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.grid_view.children);
    if (kept < 0)
        return NULL;
    w->as.grid_view.count = kept;
    w->as.grid_view.style = style;
    w->as.grid_view.offset = offset;
    w->as.grid_view.content_main = 0.0f;
    return w;
}

float pui_grid_view_max_scroll(const PuiWidget* grid_view) {
    if (grid_view == NULL || grid_view->kind != PUI_WIDGET_GRID_VIEW)
        return 0.0f;
    float max = grid_view->as.grid_view.content_main - grid_view->size.height;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index) {
    if (grid_view == NULL || grid_view->kind != PUI_WIDGET_GRID_VIEW)
        return 0.0f;
    int n = grid_view->as.grid_view.count;
    if (n == 0)
        return grid_view->as.grid_view.offset;
    if (index < 0)
        index = 0;
    if (index >= n)
        index = n - 1;
    const PuiWidget* ch = grid_view->as.grid_view.children[index];
    float offset = grid_view->as.grid_view.offset;
    float start = ch->rel_y + offset;
    return pui_reveal(offset, grid_view->size.height, start, start + ch->size.height,
        pui_grid_view_max_scroll(grid_view));
}

void pui_layout_grid_view(PuiWidget* widget, PuiConstraints constraints) {
    PuiWidget** children = widget->as.grid_view.children;
    int n = widget->as.grid_view.count;
    PuiGridViewStyle st = widget->as.grid_view.style;
    int cols = (st.cross_count >= 1) ? st.cross_count : 1;
    float ratio = (st.aspect_ratio > 0.0f) ? st.aspect_ratio : 1.0f;
    float vw = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f;
    float cell_w = (vw - st.cross_spacing * (float)(cols - 1)) / (float)cols;
    if (cell_w < 0.0f)
        cell_w = 0.0f;
    float cell_h = cell_w / ratio;
    PuiConstraints cc = pui_constraints_tight(cell_w, cell_h);
    for (int i = 0; i < n; i++) {
        pui_layout(children[i], cc);
        int col = i % cols;
        int row = i / cols;
        children[i]->rel_x = (float)col * (cell_w + st.cross_spacing);
        children[i]->rel_y = (float)row * (cell_h + st.main_spacing) - widget->as.grid_view.offset;
    }
    int rows = (n + cols - 1) / cols;
    float content = (rows > 0) ? (float)rows * cell_h + (float)(rows - 1) * st.main_spacing : 0.0f;
    widget->as.grid_view.content_main = content;
    float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : content;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ vw, own_h });
}

void pui_paint_grid_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    float h = widget->size.height;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, h });
    for (int i = 0; i < widget->as.grid_view.count; i++) {
        const PuiWidget* ch = widget->as.grid_view.children[i];
        if (ch->rel_y + ch->size.height <= 0.0f || ch->rel_y >= h)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_draw_scrollbar(pd, PUI_AXIS_VERTICAL, x, y, widget->size, widget->as.grid_view.offset,
        widget->as.grid_view.content_main, widget->as.grid_view.style.scrollbar,
        widget->as.grid_view.style.scrollbar_draw, widget->as.grid_view.style.scrollbar_userdata);
    pui_pop_clip(pd);
}

// ---------------------------------------------------------------------------
// ListView.builder (virtualized)
// ---------------------------------------------------------------------------

PuiWidget* pui_list_view_builder(PuiArena* arena, PuiListViewStyle style, float item_extent,
    int item_count, float offset, PuiItemBuilder builder, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_LIST_VIEW_BUILDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.list_view_builder.builder = builder;
    w->as.list_view_builder.userdata = userdata;
    w->as.list_view_builder.arena = arena;
    w->as.list_view_builder.style = style;
    w->as.list_view_builder.item_extent = (item_extent > 0.0f) ? item_extent : 1.0f;
    w->as.list_view_builder.item_count = (item_count > 0) ? item_count : 0;
    w->as.list_view_builder.offset = offset;
    w->as.list_view_builder.content_main = 0.0f;
    w->as.list_view_builder.visible = NULL;
    w->as.list_view_builder.visible_count = 0;
    w->as.list_view_builder.first_index = 0;
    return w;
}

float pui_list_view_builder_max_scroll(const PuiWidget* lvb) {
    if (lvb == NULL || lvb->kind != PUI_WIDGET_LIST_VIEW_BUILDER)
        return 0.0f;
    float viewport = (lvb->as.list_view_builder.style.axis == PUI_AXIS_VERTICAL) ? lvb->size.height
                                                                                 : lvb->size.width;
    float max = lvb->as.list_view_builder.content_main - viewport;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_list_view_builder_reveal_offset(const PuiWidget* lvb, int index) {
    if (lvb == NULL || lvb->kind != PUI_WIDGET_LIST_VIEW_BUILDER)
        return 0.0f;
    int n = lvb->as.list_view_builder.item_count;
    if (n == 0)
        return lvb->as.list_view_builder.offset;
    if (index < 0)
        index = 0;
    if (index >= n)
        index = n - 1;
    float stride = lvb->as.list_view_builder.item_extent + lvb->as.list_view_builder.style.spacing;
    float start = (float)index * stride;
    float viewport = (lvb->as.list_view_builder.style.axis == PUI_AXIS_VERTICAL) ? lvb->size.height
                                                                                 : lvb->size.width;
    return pui_reveal(lvb->as.list_view_builder.offset, viewport, start,
        start + lvb->as.list_view_builder.item_extent, pui_list_view_builder_max_scroll(lvb));
}

void pui_layout_list_view_builder(PuiWidget* widget, PuiConstraints constraints) {
    int vertical = (widget->as.list_view_builder.style.axis == PUI_AXIS_VERTICAL);
    float extent = widget->as.list_view_builder.item_extent;
    float spacing = widget->as.list_view_builder.style.spacing;
    float stride = extent + spacing;
    int count = widget->as.list_view_builder.item_count;
    float offset = widget->as.list_view_builder.offset;

    float content = (count > 0) ? (float)count * extent + (float)(count - 1) * spacing : 0.0f;
    widget->as.list_view_builder.content_main = content;

    float max_main = vertical ? constraints.max_height : constraints.max_width;
    float max_cross = vertical ? constraints.max_width : constraints.max_height;
    float own_main = (max_main < PUI_INFINITY) ? max_main : content;
    float own_cross = (max_cross < PUI_INFINITY) ? max_cross : 0.0f;
    widget->size = pui_constraints_constrain(constraints,
        vertical ? (PuiSize){ own_cross, own_main } : (PuiSize){ own_main, own_cross });
    float viewport = vertical ? widget->size.height : widget->size.width;

    // Build only the items intersecting the viewport.
    int first = (stride > 0.0f) ? (int)(offset / stride) : 0;
    if (first < 0)
        first = 0;
    int last = (stride > 0.0f) ? (int)((offset + viewport) / stride) : -1;
    if (last >= count)
        last = count - 1;
    int n_vis = (count > 0 && last >= first) ? last - first + 1 : 0;
    widget->as.list_view_builder.first_index = first;
    widget->as.list_view_builder.visible_count = 0;
    widget->as.list_view_builder.visible = NULL;
    if (n_vis > 0 && widget->as.list_view_builder.builder != NULL) {
        PuiWidget** vis = (PuiWidget**)pui_arena_alloc(
            widget->as.list_view_builder.arena, (size_t)n_vis * sizeof(PuiWidget*));
        if (vis != NULL) {
            float cross = vertical ? widget->size.width : widget->size.height;
            PuiConstraints cc = vertical ? pui_constraints_tight(cross, extent)
                                         : pui_constraints_tight(extent, cross);
            for (int i = 0; i < n_vis; i++) {
                PuiWidget* item
                    = widget->as.list_view_builder.builder(widget->as.list_view_builder.arena,
                        first + i, widget->as.list_view_builder.userdata);
                vis[i] = item;
                if (item == NULL)
                    continue;
                pui_layout(item, cc);
                float main_pos = (float)(first + i) * stride - offset;
                item->rel_x = vertical ? 0.0f : main_pos;
                item->rel_y = vertical ? main_pos : 0.0f;
            }
            widget->as.list_view_builder.visible = vis;
            widget->as.list_view_builder.visible_count = n_vis;
        }
    }
}

// ---------------------------------------------------------------------------
// GridView.builder (virtualized)
// ---------------------------------------------------------------------------

PuiWidget* pui_grid_view_builder(PuiArena* arena, PuiGridViewStyle style, int item_count,
    float offset, PuiItemBuilder builder, void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_GRID_VIEW_BUILDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.grid_view_builder.builder = builder;
    w->as.grid_view_builder.userdata = userdata;
    w->as.grid_view_builder.arena = arena;
    w->as.grid_view_builder.style = style;
    w->as.grid_view_builder.item_count = (item_count > 0) ? item_count : 0;
    w->as.grid_view_builder.offset = offset;
    w->as.grid_view_builder.content_main = 0.0f;
    w->as.grid_view_builder.visible = NULL;
    w->as.grid_view_builder.visible_count = 0;
    w->as.grid_view_builder.first_index = 0;
    return w;
}

float pui_grid_view_builder_max_scroll(const PuiWidget* gvb) {
    if (gvb == NULL || gvb->kind != PUI_WIDGET_GRID_VIEW_BUILDER)
        return 0.0f;
    float max = gvb->as.grid_view_builder.content_main - gvb->size.height;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_grid_view_builder_reveal_offset(const PuiWidget* gvb, int index) {
    if (gvb == NULL || gvb->kind != PUI_WIDGET_GRID_VIEW_BUILDER)
        return 0.0f;
    int n = gvb->as.grid_view_builder.item_count;
    if (n == 0)
        return gvb->as.grid_view_builder.offset;
    if (index < 0)
        index = 0;
    if (index >= n)
        index = n - 1;
    PuiGridViewStyle st = gvb->as.grid_view_builder.style;
    int cols = (st.cross_count >= 1) ? st.cross_count : 1;
    float ratio = (st.aspect_ratio > 0.0f) ? st.aspect_ratio : 1.0f;
    float cell_w = (gvb->size.width - st.cross_spacing * (float)(cols - 1)) / (float)cols;
    if (cell_w < 0.0f)
        cell_w = 0.0f;
    float cell_h = cell_w / ratio;
    float start = (float)(index / cols) * (cell_h + st.main_spacing);
    return pui_reveal(gvb->as.grid_view_builder.offset, gvb->size.height, start, start + cell_h,
        pui_grid_view_builder_max_scroll(gvb));
}

void pui_layout_grid_view_builder(PuiWidget* widget, PuiConstraints constraints) {
    PuiGridViewStyle st = widget->as.grid_view_builder.style;
    int cols = (st.cross_count >= 1) ? st.cross_count : 1;
    float ratio = (st.aspect_ratio > 0.0f) ? st.aspect_ratio : 1.0f;
    int count = widget->as.grid_view_builder.item_count;
    float offset = widget->as.grid_view_builder.offset;

    float vw = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f;
    float cell_w = (vw - st.cross_spacing * (float)(cols - 1)) / (float)cols;
    if (cell_w < 0.0f)
        cell_w = 0.0f;
    float cell_h = cell_w / ratio;
    float stride = cell_h + st.main_spacing;

    int rows = (count + cols - 1) / cols;
    float content = (rows > 0) ? (float)rows * cell_h + (float)(rows - 1) * st.main_spacing : 0.0f;
    widget->as.grid_view_builder.content_main = content;
    float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : content;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ vw, own_h });

    // Build only the rows intersecting the viewport.
    int first_row = (stride > 0.0f) ? (int)(offset / stride) : 0;
    if (first_row < 0)
        first_row = 0;
    int last_row = (stride > 0.0f) ? (int)((offset + widget->size.height) / stride) : -1;
    if (last_row >= rows)
        last_row = rows - 1;
    int first = first_row * cols;
    int n_vis = (count > 0 && last_row >= first_row) ? (last_row - first_row + 1) * cols : 0;
    if (first + n_vis > count)
        n_vis = count - first;
    widget->as.grid_view_builder.first_index = first;
    widget->as.grid_view_builder.visible_count = 0;
    widget->as.grid_view_builder.visible = NULL;
    if (n_vis > 0 && widget->as.grid_view_builder.builder != NULL) {
        PuiWidget** vis = (PuiWidget**)pui_arena_alloc(
            widget->as.grid_view_builder.arena, (size_t)n_vis * sizeof(PuiWidget*));
        if (vis != NULL) {
            PuiConstraints cc = pui_constraints_tight(cell_w, cell_h);
            for (int i = 0; i < n_vis; i++) {
                PuiWidget* item
                    = widget->as.grid_view_builder.builder(widget->as.grid_view_builder.arena,
                        first + i, widget->as.grid_view_builder.userdata);
                vis[i] = item;
                if (item == NULL)
                    continue;
                pui_layout(item, cc);
                int col = (first + i) % cols;
                int row = (first + i) / cols;
                item->rel_x = (float)col * (cell_w + st.cross_spacing);
                item->rel_y = (float)row * stride - offset;
            }
            widget->as.grid_view_builder.visible = vis;
            widget->as.grid_view_builder.visible_count = n_vis;
        }
    }
}

void pui_paint_grid_view_builder(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    float h = widget->size.height;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, h });
    for (int i = 0; i < widget->as.grid_view_builder.visible_count; i++) {
        const PuiWidget* ch = widget->as.grid_view_builder.visible[i];
        if (ch == NULL)
            continue;
        if (ch->rel_y + ch->size.height <= 0.0f || ch->rel_y >= h)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_draw_scrollbar(pd, PUI_AXIS_VERTICAL, x, y, widget->size,
        widget->as.grid_view_builder.offset, widget->as.grid_view_builder.content_main,
        widget->as.grid_view_builder.style.scrollbar,
        widget->as.grid_view_builder.style.scrollbar_draw,
        widget->as.grid_view_builder.style.scrollbar_userdata);
    pui_pop_clip(pd);
}

void pui_paint_list_view_builder(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    int vertical = (widget->as.list_view_builder.style.axis == PUI_AXIS_VERTICAL);
    float main_extent = vertical ? widget->size.height : widget->size.width;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    for (int i = 0; i < widget->as.list_view_builder.visible_count; i++) {
        const PuiWidget* ch = widget->as.list_view_builder.visible[i];
        if (ch == NULL)
            continue;
        float start = vertical ? ch->rel_y : ch->rel_x;
        float extent = vertical ? ch->size.height : ch->size.width;
        if (start + extent <= 0.0f || start >= main_extent)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_draw_scrollbar(pd, widget->as.list_view_builder.style.axis, x, y, widget->size,
        widget->as.list_view_builder.offset, widget->as.list_view_builder.content_main,
        widget->as.list_view_builder.style.scrollbar,
        widget->as.list_view_builder.style.scrollbar_draw,
        widget->as.list_view_builder.style.scrollbar_userdata);
    pui_pop_clip(pd);
}
