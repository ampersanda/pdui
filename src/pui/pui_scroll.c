// Scrollables: ListView, GridView, their builders, SectionView, the scrollbar, and the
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
// SingleChildScrollView
// ---------------------------------------------------------------------------

PuiWidget* pui_single_child_scroll_view(
    PuiArena* arena, PuiAxis axis, float offset, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SINGLE_CHILD_SCROLL_VIEW, child);
    if (w == NULL)
        return NULL;
    w->as.scroll_view.axis = axis;
    w->as.scroll_view.offset = offset;
    w->as.scroll_view.content_main = 0.0f;
    return w;
}

float pui_scroll_view_max_scroll(const PuiWidget* scroll_view) {
    if (scroll_view == NULL || scroll_view->kind != PUI_WIDGET_SINGLE_CHILD_SCROLL_VIEW)
        return 0.0f;
    float viewport = (scroll_view->as.scroll_view.axis == PUI_AXIS_VERTICAL)
        ? scroll_view->size.height
        : scroll_view->size.width;
    float max = scroll_view->as.scroll_view.content_main - viewport;
    return (max > 0.0f) ? max : 0.0f;
}

void pui_layout_scroll_view(PuiWidget* widget, PuiConstraints constraints) {
    // The child gets a tight cross axis (viewport extent) and an unbounded
    // main axis, exactly like a ListView item.
    int vertical = (widget->as.scroll_view.axis == PUI_AXIS_VERTICAL);
    float max_cross = vertical ? constraints.max_width : constraints.max_height;
    PuiConstraints cc = vertical ? (PuiConstraints){ 0.0f, max_cross, 0.0f, PUI_INFINITY }
                                 : (PuiConstraints){ 0.0f, PUI_INFINITY, 0.0f, max_cross };
    if (max_cross < PUI_INFINITY) {
        if (vertical)
            cc.min_width = max_cross;
        else
            cc.min_height = max_cross;
    }
    PuiSize cs = { 0.0f, 0.0f };
    if (widget->child != NULL) {
        cs = pui_layout(widget->child, cc);
        widget->child->rel_x = vertical ? 0.0f : -widget->as.scroll_view.offset;
        widget->child->rel_y = vertical ? -widget->as.scroll_view.offset : 0.0f;
    }
    float content = vertical ? cs.height : cs.width;
    widget->as.scroll_view.content_main = content;
    float max_main = vertical ? constraints.max_height : constraints.max_width;
    float own_main = (max_main < PUI_INFINITY) ? max_main : content;
    float own_cross = (max_cross < PUI_INFINITY) ? max_cross : (vertical ? cs.width : cs.height);
    widget->size = pui_constraints_constrain(constraints,
        vertical ? (PuiSize){ own_cross, own_main } : (PuiSize){ own_main, own_cross });
}

void pui_paint_scroll_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
    pui_draw_scrollbar(pd, widget->as.scroll_view.axis, x, y, widget->size,
        widget->as.scroll_view.offset, widget->as.scroll_view.content_main, PUI_SCROLLBAR_AUTO,
        NULL, NULL);
    pui_pop_clip(pd);
}

// ---------------------------------------------------------------------------
// GridView
// ---------------------------------------------------------------------------

// Cell geometry, shared by GridView and GridView.builder. Lanes are columns
// when scrolling vertically and rows when scrolling horizontally.
typedef struct {
    int vertical;
    int lanes;
    float cell_main; // cell extent along the scroll direction
    float cell_cross;
    float stride_main; // distance between neighboring cells
    float stride_cross;
} PuiGridGeometry;

static PuiGridGeometry pui_grid_geometry(PuiGridViewStyle st, float viewport_cross) {
    PuiGridGeometry g;
    g.vertical = (st.axis == PUI_AXIS_VERTICAL);
    g.lanes = (st.cross_count >= 1) ? st.cross_count : 1;
    float ratio = (st.aspect_ratio > 0.0f) ? st.aspect_ratio : 1.0f;
    g.cell_cross = (viewport_cross - st.cross_spacing * (float)(g.lanes - 1)) / (float)g.lanes;
    if (g.cell_cross < 0.0f)
        g.cell_cross = 0.0f;
    g.cell_main = g.vertical ? g.cell_cross / ratio : g.cell_cross * ratio;
    g.stride_main = g.cell_main + st.main_spacing;
    g.stride_cross = g.cell_cross + st.cross_spacing;
    return g;
}

static float pui_grid_content(PuiGridGeometry g, int count) {
    int lines = (count + g.lanes - 1) / g.lanes;
    return (lines > 0) ? (float)(lines - 1) * g.stride_main + g.cell_main : 0.0f;
}

static void pui_grid_place(PuiGridGeometry g, PuiWidget* item, int index, float offset) {
    pui_layout(item,
        g.vertical ? pui_constraints_tight(g.cell_cross, g.cell_main)
                   : pui_constraints_tight(g.cell_main, g.cell_cross));
    float main_pos = (float)(index / g.lanes) * g.stride_main - offset;
    float cross_pos = (float)(index % g.lanes) * g.stride_cross;
    item->rel_x = g.vertical ? cross_pos : main_pos;
    item->rel_y = g.vertical ? main_pos : cross_pos;
}

static float pui_grid_max_scroll(PuiAxis axis, PuiSize size, float content) {
    float max = content - ((axis == PUI_AXIS_VERTICAL) ? size.height : size.width);
    return (max > 0.0f) ? max : 0.0f;
}

static float pui_grid_reveal(
    PuiGridViewStyle st, PuiSize size, int count, float offset, float content, int index) {
    if (count == 0)
        return offset;
    index = (index < 0) ? 0 : (index >= count) ? count - 1 : index;
    int vertical = (st.axis == PUI_AXIS_VERTICAL);
    PuiGridGeometry g = pui_grid_geometry(st, vertical ? size.width : size.height);
    float start = (float)(index / g.lanes) * g.stride_main;
    return pui_reveal(offset, vertical ? size.height : size.width, start, start + g.cell_main,
        pui_grid_max_scroll(st.axis, size, content));
}

static PuiSize pui_grid_size(PuiGridGeometry g, PuiConstraints c, float cross, float content) {
    float max_main = g.vertical ? c.max_height : c.max_width;
    float own_main = (max_main < PUI_INFINITY) ? max_main : content;
    return pui_constraints_constrain(
        c, g.vertical ? (PuiSize){ cross, own_main } : (PuiSize){ own_main, cross });
}

static void pui_paint_grid(PlaydateAPI* pd, PuiGridViewStyle st, PuiWidget* const* items, int count,
    PuiSize size, float offset, float content, float x, float y) {
    pui_push_clip(pd, (PuiRect){ x, y, size.width, size.height });
    for (int i = 0; i < count; i++) {
        const PuiWidget* ch = items[i];
        if (ch == NULL || ch->rel_y + ch->size.height <= 0.0f || ch->rel_y >= size.height
            || ch->rel_x + ch->size.width <= 0.0f || ch->rel_x >= size.width)
            continue;
        pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
    }
    pui_draw_scrollbar(pd, st.axis, x, y, size, offset, content, st.scrollbar, st.scrollbar_draw,
        st.scrollbar_userdata);
    pui_pop_clip(pd);
}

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
    return pui_grid_max_scroll(
        grid_view->as.grid_view.style.axis, grid_view->size, grid_view->as.grid_view.content_main);
}

float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index) {
    if (grid_view == NULL || grid_view->kind != PUI_WIDGET_GRID_VIEW)
        return 0.0f;
    return pui_grid_reveal(grid_view->as.grid_view.style, grid_view->size,
        grid_view->as.grid_view.count, grid_view->as.grid_view.offset,
        grid_view->as.grid_view.content_main, index);
}

void pui_layout_grid_view(PuiWidget* widget, PuiConstraints constraints) {
    PuiGridViewStyle st = widget->as.grid_view.style;
    float cross = (st.axis == PUI_AXIS_VERTICAL) ? constraints.max_width : constraints.max_height;
    if (cross >= PUI_INFINITY)
        cross = 0.0f;
    PuiGridGeometry g = pui_grid_geometry(st, cross);
    for (int i = 0; i < widget->as.grid_view.count; i++)
        pui_grid_place(g, widget->as.grid_view.children[i], i, widget->as.grid_view.offset);
    widget->as.grid_view.content_main = pui_grid_content(g, widget->as.grid_view.count);
    widget->size = pui_grid_size(g, constraints, cross, widget->as.grid_view.content_main);
}

void pui_paint_grid_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    pui_paint_grid(pd, widget->as.grid_view.style, widget->as.grid_view.children,
        widget->as.grid_view.count, widget->size, widget->as.grid_view.offset,
        widget->as.grid_view.content_main, x, y);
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
    return pui_grid_max_scroll(
        gvb->as.grid_view_builder.style.axis, gvb->size, gvb->as.grid_view_builder.content_main);
}

float pui_grid_view_builder_reveal_offset(const PuiWidget* gvb, int index) {
    if (gvb == NULL || gvb->kind != PUI_WIDGET_GRID_VIEW_BUILDER)
        return 0.0f;
    return pui_grid_reveal(gvb->as.grid_view_builder.style, gvb->size,
        gvb->as.grid_view_builder.item_count, gvb->as.grid_view_builder.offset,
        gvb->as.grid_view_builder.content_main, index);
}

void pui_layout_grid_view_builder(PuiWidget* widget, PuiConstraints constraints) {
    PuiGridViewStyle st = widget->as.grid_view_builder.style;
    PuiArena* arena = widget->as.grid_view_builder.arena;
    int count = widget->as.grid_view_builder.item_count;
    float offset = widget->as.grid_view_builder.offset;
    float cross = (st.axis == PUI_AXIS_VERTICAL) ? constraints.max_width : constraints.max_height;
    if (cross >= PUI_INFINITY)
        cross = 0.0f;
    PuiGridGeometry g = pui_grid_geometry(st, cross);
    float content = pui_grid_content(g, count);
    widget->as.grid_view_builder.content_main = content;
    widget->size = pui_grid_size(g, constraints, cross, content);
    float viewport = g.vertical ? widget->size.height : widget->size.width;

    // Build only the lines of cells intersecting the viewport.
    int first = 0;
    int n_vis = 0;
    if (g.stride_main > 0.0f) {
        int first_line = (offset > 0.0f) ? (int)(offset / g.stride_main) : 0;
        int last_line = (int)floorf((offset + viewport) / g.stride_main);
        first = first_line * g.lanes;
        n_vis = (last_line - first_line + 1) * g.lanes;
        if (n_vis > count - first)
            n_vis = count - first;
    }
    widget->as.grid_view_builder.first_index = first;
    widget->as.grid_view_builder.visible_count = 0;
    widget->as.grid_view_builder.visible = NULL;
    if (n_vis <= 0 || widget->as.grid_view_builder.builder == NULL)
        return;
    PuiWidget** vis = (PuiWidget**)pui_arena_alloc(arena, (size_t)n_vis * sizeof(PuiWidget*));
    if (vis == NULL)
        return;
    for (int i = 0; i < n_vis; i++) {
        vis[i] = widget->as.grid_view_builder.builder(
            arena, first + i, widget->as.grid_view_builder.userdata);
        if (vis[i] != NULL)
            pui_grid_place(g, vis[i], first + i, offset);
    }
    widget->as.grid_view_builder.visible = vis;
    widget->as.grid_view_builder.visible_count = n_vis;
}

void pui_paint_grid_view_builder(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    pui_paint_grid(pd, widget->as.grid_view_builder.style, widget->as.grid_view_builder.visible,
        widget->as.grid_view_builder.visible_count, widget->size,
        widget->as.grid_view_builder.offset, widget->as.grid_view_builder.content_main, x, y);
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

// ---------------------------------------------------------------------------
// SectionView (virtualized, with headers)
// ---------------------------------------------------------------------------

PuiWidget* pui_section_view(PuiArena* arena, PuiSectionViewStyle style, const int* counts,
    int section_count, float offset, PuiItemBuilder header, PuiSectionItemBuilder item,
    void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SECTION_VIEW, NULL);
    struct PuiSectionView* v = pui_arena_alloc(arena, sizeof(struct PuiSectionView));
    if (w == NULL || v == NULL)
        return NULL;
    if (style.cross_count < 1)
        style.cross_count = 1;
    if (style.item_extent <= 0.0f)
        style.item_extent = 1.0f;
    if (style.header_extent <= 0.0f || header == NULL)
        style.header_extent = 0.0f;
    *v = (struct PuiSectionView){
        .style = style,
        .counts = counts,
        .section_count = (counts != NULL && section_count > 0) ? section_count : 0,
        .offset = offset,
        .header = header,
        .item = item,
        .userdata = userdata,
        .arena = arena,
    };
    w->as.section_view = v;
    return w;
}

// Header height plus the gap under it; 0 without headers.
static float pui_section_header_stride(const struct PuiSectionView* v) {
    return (v->style.header_extent > 0.0f) ? v->style.header_extent + v->style.main_spacing : 0.0f;
}

// Section height, including the gap after each row.
static float pui_section_height(const struct PuiSectionView* v, int section) {
    int lanes = v->style.cross_count;
    int rows = (v->counts[section] > 0) ? (v->counts[section] + lanes - 1) / lanes : 0;
    return pui_section_header_stride(v)
        + (float)rows * (v->style.item_extent + v->style.main_spacing);
}

float pui_section_view_max_scroll(const PuiWidget* section_view) {
    if (section_view == NULL || section_view->kind != PUI_WIDGET_SECTION_VIEW)
        return 0.0f;
    float max = section_view->as.section_view->content_main - section_view->size.height;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_section_view_reveal_offset(const PuiWidget* section_view, int section, int index) {
    if (section_view == NULL || section_view->kind != PUI_WIDGET_SECTION_VIEW)
        return 0.0f;
    const struct PuiSectionView* v = section_view->as.section_view;
    if (section < 0 || section >= v->section_count)
        return v->offset;
    float header = pui_section_header_stride(v);
    float start = header;
    for (int s = 0; s < section; s++)
        start += pui_section_height(v, s);
    int row = (index > 0) ? index / v->style.cross_count : 0;
    start += (float)row * (v->style.item_extent + v->style.main_spacing);
    float end = start + v->style.item_extent;
    if (v->style.pin_headers || row == 0)
        start -= header;
    return pui_reveal(v->offset, section_view->size.height, start, end,
        pui_section_view_max_scroll(section_view));
}

// Lays out a built widget and appends it to the list ending at `tail`.
// Returns the new tail.
static PuiSectionNode** pui_section_add(struct PuiSectionView* v, PuiSectionNode** tail,
    PuiWidget* widget, float x, float y, float width, float height) {
    if (widget == NULL)
        return tail;
    PuiSectionNode* node = pui_arena_alloc(v->arena, sizeof(PuiSectionNode));
    if (node == NULL)
        return tail;
    pui_layout(widget, pui_constraints_tight(width, height));
    widget->rel_x = x;
    widget->rel_y = y;
    *node = (PuiSectionNode){ .widget = widget };
    *tail = node;
    return &node->next;
}

void pui_layout_section_view(PuiWidget* widget, PuiConstraints constraints) {
    struct PuiSectionView* v = widget->as.section_view;
    int lanes = v->style.cross_count;
    float header_h = v->style.header_extent;
    float row_stride = v->style.item_extent + v->style.main_spacing;
    float content = 0.0f;
    for (int s = 0; s < v->section_count; s++)
        content += pui_section_height(v, s);
    if (content > 0.0f)
        content -= v->style.main_spacing; // no gap after the last row
    v->content_main = content;
    widget->size = pui_constraints_constrain(constraints,
        (PuiSize){ (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f,
            (constraints.max_height < PUI_INFINITY) ? constraints.max_height : content });
    float width = widget->size.width;
    float viewport = widget->size.height;
    float cell_w = (width - v->style.cross_spacing * (float)(lanes - 1)) / (float)lanes;
    if (cell_w < 0.0f)
        cell_w = 0.0f;

    v->visible = NULL;
    PuiSectionNode** tail = &v->visible;
    int pinned = -1;
    float pinned_y = 0.0f;
    float top = -v->offset; // viewport-relative
    for (int s = 0; s < v->section_count && top < viewport; s++) {
        float bottom = top + pui_section_height(v, s);
        if (bottom > 0.0f) {
            if (header_h > 0.0f) {
                if (v->style.pin_headers && top < 0.0f) {
                    // Stuck to the top until the next section pushes it out.
                    pinned = s;
                    pinned_y = bottom - v->style.main_spacing - header_h;
                    if (pinned_y > 0.0f)
                        pinned_y = 0.0f;
                } else if (top + header_h > 0.0f) {
                    tail = pui_section_add(
                        v, tail, v->header(v->arena, s, v->userdata), 0.0f, top, width, header_h);
                }
            }
            float rows_top = top + pui_section_header_stride(v);
            int first_row = (rows_top < 0.0f) ? (int)(-rows_top / row_stride) : 0;
            for (int i = first_row * lanes; i < v->counts[s] && v->item != NULL; i++) {
                float y = rows_top + (float)(i / lanes) * row_stride;
                if (y >= viewport)
                    break;
                tail = pui_section_add(v, tail, v->item(v->arena, s, i, v->userdata),
                    (float)(i % lanes) * (cell_w + v->style.cross_spacing), y, cell_w,
                    v->style.item_extent);
            }
        }
        top = bottom;
    }
    if (pinned >= 0)
        pui_section_add(
            v, tail, v->header(v->arena, pinned, v->userdata), 0.0f, pinned_y, width, header_h);
}

void pui_paint_section_view(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const struct PuiSectionView* v = widget->as.section_view;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    for (const PuiSectionNode* n = v->visible; n != NULL; n = n->next)
        pui_paint(n->widget, pd, x + n->widget->rel_x, y + n->widget->rel_y);
    pui_draw_scrollbar(pd, PUI_AXIS_VERTICAL, x, y, widget->size, v->offset, v->content_main,
        v->style.scrollbar, v->style.scrollbar_draw, v->style.scrollbar_userdata);
    pui_pop_clip(pd);
}
