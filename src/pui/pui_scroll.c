// ListView, GridView, their builders, SectionView, SingleChildScrollView, and
// scroll physics.

#include "pui_internal.h"

// ---------------------------------------------------------------------------
// Shared by every scrollable
// ---------------------------------------------------------------------------

static const PuiScroll* pui_scroll_of(const PuiWidget* w) {
    if (w == NULL)
        return NULL;
    int scrolls = w->kind == PUI_WIDGET_LIST_VIEW || w->kind == PUI_WIDGET_GRID_VIEW
        || w->kind == PUI_WIDGET_SECTION_VIEW;
    return scrolls ? &w->as.scroll : NULL;
}

static float pui_viewport(const PuiWidget* w) {
    return pui_swap_size(w->as.scroll.axis, w->size).width;
}

static float pui_max_scroll(const PuiWidget* w) {
    const PuiScroll* s = pui_scroll_of(w);
    return (s != NULL) ? fmaxf(s->content - pui_viewport(w), 0.0f) : 0.0f;
}

// Smallest offset change that shows [start, end).
static float pui_reveal(const PuiWidget* w, float start, float end) {
    float offset = w->as.scroll.offset;
    if (start < offset)
        offset = start;
    else if (end > offset + pui_viewport(w))
        offset = end - pui_viewport(w);
    return pui_clampf(offset, 0.0f, pui_max_scroll(w));
}

// Fills bounded axes; unbounded ones shrink to `content` and `cross`.
static PuiSize pui_scroll_size(PuiAxis axis, PuiConstraints c, float content, float cross) {
    c = pui_swap_constraints(axis, c);
    PuiSize size = { pui_fill(c.max_width, content), pui_fill(c.max_height, cross) };
    return pui_swap_size(axis, pui_constraints_constrain(c, size));
}

static float pui_scroll_cross(PuiAxis axis, PuiConstraints c) {
    return pui_swap_size(axis, pui_scroll_size(axis, c, 0.0f, 0.0f)).height;
}

static void pui_scrollbar_builtin(PlaydateAPI* pd, PuiRect track, PuiRect thumb, void* userdata) {
    (void)userdata;
    PuiPixels t = pui_pixels(track.x, track.y, (PuiSize){ track.width, track.height });
    PuiPixels b = pui_pixels(
        thumb.x + 1.0f, thumb.y + 1.0f, (PuiSize){ thumb.width - 2.0f, thumb.height - 2.0f });
    pd->graphics->fillRect(t.x, t.y, t.width, t.height, kColorWhite);
    pd->graphics->drawRect(t.x, t.y, t.width, t.height, kColorBlack);
    pd->graphics->fillRect(b.x, b.y, b.width, b.height, kColorBlack);
}

static void pui_paint_scrollbar(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const float thickness = 4.0f;
    const PuiScroll* s = &w->as.scroll;
    float viewport = pui_viewport(w);
    float max_scroll = pui_max_scroll(w);
    if (s->scrollbar == PUI_SCROLLBAR_HIDDEN || max_scroll <= 0.0f)
        return;
    float length = fmaxf(viewport / s->content * viewport, 8.0f);
    float start = pui_clampf(s->offset / max_scroll, 0.0f, 1.0f) * (viewport - length);
    PuiRect track, thumb;
    if (s->axis == PUI_AXIS_VERTICAL) {
        track = (PuiRect){ x + w->size.width - thickness, y, thickness, viewport };
        thumb = (PuiRect){ track.x, y + start, thickness, length };
    } else {
        track = (PuiRect){ x, y + w->size.height - thickness, viewport, thickness };
        thumb = (PuiRect){ x + start, track.y, length, thickness };
    }
    PuiScrollbarDraw draw = (s->scrollbar_draw != NULL) ? s->scrollbar_draw : pui_scrollbar_builtin;
    draw(pd, track, thumb, s->scrollbar_userdata);
}

static void pui_paint_visible(const PuiWidget* w, PlaydateAPI* pd, PuiAxis axis, float x, float y) {
    float viewport = pui_swap_size(axis, w->size).width;
    for (int i = 0; i < w->count; i++) {
        const PuiWidget* child = w->children[i];
        float start = (axis == PUI_AXIS_VERTICAL) ? child->rel_y : child->rel_x;
        float end = start + pui_swap_size(axis, child->size).width;
        if (end > 0.0f && start < viewport)
            pui_paint(child, pd, x + child->rel_x, y + child->rel_y);
    }
}

void pui_paint_viewport(const PuiWidget* w, PlaydateAPI* pd, PuiAxis axis, float x, float y) {
    PuiClip clip = pui_push_clip(pd, (PuiRect){ x, y, w->size.width, w->size.height });
    pui_paint_visible(w, pd, axis, x, y);
    pui_pop_clip(pd, clip);
}

void pui_paint_scrollable(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiClip clip = pui_push_clip(pd, (PuiRect){ x, y, w->size.width, w->size.height });
    pui_paint_visible(w, pd, w->as.scroll.axis, x, y);
    pui_paint_scrollbar(w, pd, x, y);
    pui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// ListView and SingleChildScrollView: items of any size
// ---------------------------------------------------------------------------

PuiWidget* pui_list_view(
    PuiArena* arena, PuiListViewStyle style, float offset, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_LIST_VIEW, children, count);
    if (w == NULL)
        return NULL;
    w->as.scroll = (PuiScroll){
        .axis = style.axis,
        .offset = floorf(offset + 0.5f),
        .scrollbar = style.scrollbar,
        .scrollbar_draw = style.scrollbar_draw,
        .scrollbar_userdata = style.scrollbar_userdata,
        .main_spacing = style.spacing,
        .item_count = w->count,
    };
    return w;
}

PuiWidget* pui_single_child_scroll_view(
    PuiArena* arena, PuiAxis axis, float offset, PuiWidget* child) {
    return pui_list_view(arena, (PuiListViewStyle){ .axis = axis }, offset, &child, 1);
}

void pui_layout_list_view(PuiWidget* w, PuiConstraints c) {
    PuiScroll* s = &w->as.scroll;
    float max_cross = pui_swap_constraints(s->axis, c).max_height;
    PuiConstraints item = pui_swap_constraints(
        s->axis, (PuiConstraints){ 0.0f, PUI_INFINITY, pui_fill(max_cross, 0.0f), max_cross });
    float pos = 0.0f;
    float widest = 0.0f;
    for (int i = 0; i < w->count; i++) {
        PuiSize size = pui_swap_size(s->axis, pui_layout(w->children[i], item));
        pui_place(w->children[i], s->axis, pos - s->offset, 0.0f);
        pos += size.width + s->main_spacing;
        widest = fmaxf(widest, size.height);
    }
    s->content = (w->count > 0) ? pos - s->main_spacing : 0.0f;
    w->size = pui_scroll_size(s->axis, c, s->content, widest);
}

// ---------------------------------------------------------------------------
// GridView, and both builders: equal cells
// ---------------------------------------------------------------------------

// A line is one row of cells when scrolling vertically, one column otherwise.
typedef struct {
    PuiAxis axis;
    int lanes; // cells per line
    float main; // cell size
    float cross;
    float stride_main; // cell size plus gap
    float stride_cross;
} PuiCells;

static PuiCells pui_cells(const PuiScroll* s, float viewport_cross) {
    PuiCells g = { .axis = s->axis, .lanes = (s->lanes > 1) ? s->lanes : 1 };
    float ratio = (s->aspect_ratio > 0.0f) ? s->aspect_ratio : 1.0f;
    g.cross
        = fmaxf((viewport_cross - s->cross_spacing * (float)(g.lanes - 1)) / (float)g.lanes, 0.0f);
    if (s->item_extent > 0.0f)
        g.main = s->item_extent;
    else
        g.main = (s->axis == PUI_AXIS_VERTICAL) ? g.cross / ratio : g.cross * ratio;
    g.stride_main = g.main + s->main_spacing;
    g.stride_cross = g.cross + s->cross_spacing;
    return g;
}

static int pui_cell_lines(PuiCells g, int count) {
    return (count > 0) ? (count + g.lanes - 1) / g.lanes : 0;
}

// Places the index-th cell of a block of cells that starts at `origin`.
static void pui_place_cell(PuiCells g, PuiWidget* item, int index, float origin) {
    PuiSize size = pui_swap_size(g.axis, (PuiSize){ g.main, g.cross });
    pui_layout(item, pui_constraints_tight(size.width, size.height));
    int line = index / g.lanes;
    pui_place(item, g.axis, origin + (float)line * g.stride_main,
        (float)(index % g.lanes) * g.stride_cross);
}

PuiWidget* pui_grid_view(
    PuiArena* arena, PuiGridViewStyle style, float offset, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc_multi(arena, PUI_WIDGET_GRID_VIEW, children, count);
    if (w == NULL)
        return NULL;
    w->as.scroll = (PuiScroll){
        .axis = style.axis,
        .offset = floorf(offset + 0.5f),
        .scrollbar = style.scrollbar,
        .scrollbar_draw = style.scrollbar_draw,
        .scrollbar_userdata = style.scrollbar_userdata,
        .lanes = style.cross_count,
        .aspect_ratio = style.aspect_ratio,
        .main_spacing = style.main_spacing,
        .cross_spacing = style.cross_spacing,
        .item_count = w->count,
    };
    return w;
}

PuiWidget* pui_grid_view_builder(PuiArena* arena, PuiGridViewStyle style, int item_count,
    float offset, PuiItemBuilder builder, void* userdata) {
    PuiWidget* w = pui_grid_view(arena, style, offset, NULL, 0);
    if (w == NULL)
        return NULL;
    w->as.scroll.item_count = item_count;
    w->as.scroll.arena = arena;
    w->as.scroll.builder = builder;
    w->as.scroll.userdata = userdata;
    return w;
}

PuiWidget* pui_list_view_builder(PuiArena* arena, PuiListViewStyle style, float item_extent,
    int item_count, float offset, PuiItemBuilder builder, void* userdata) {
    PuiWidget* w = pui_grid_view_builder(arena,
        (PuiGridViewStyle){
            .axis = style.axis,
            .main_spacing = style.spacing,
            .scrollbar = style.scrollbar,
            .scrollbar_draw = style.scrollbar_draw,
            .scrollbar_userdata = style.scrollbar_userdata,
        },
        item_count, offset, builder, userdata);
    if (w != NULL)
        w->as.scroll.item_extent = (item_extent > 0.0f) ? item_extent : 1.0f;
    return w;
}

static void pui_build_visible_cells(PuiWidget* w, PuiCells g) {
    const PuiScroll* s = &w->as.scroll;
    w->count = 0;
    if (s->builder == NULL || g.stride_main <= 0.0f)
        return;
    int first_line = (s->offset > 0.0f) ? (int)(s->offset / g.stride_main) : 0;
    int last_line = (int)floorf((s->offset + pui_viewport(w)) / g.stride_main);
    int first = first_line * g.lanes;
    int end = (last_line + 1) * g.lanes;
    if (end > s->item_count)
        end = s->item_count;
    if (end <= first)
        return;
    w->children
        = (PuiWidget**)pui_arena_alloc(s->arena, (size_t)(end - first) * sizeof(PuiWidget*));
    if (w->children == NULL)
        return;
    for (int i = first; i < end; i++) {
        PuiWidget* item = s->builder(s->arena, i, s->userdata);
        if (item == NULL)
            continue;
        pui_place_cell(g, item, i, -s->offset);
        w->children[w->count++] = item;
    }
}

void pui_layout_grid_view(PuiWidget* w, PuiConstraints c) {
    PuiScroll* s = &w->as.scroll;
    PuiCells g = pui_cells(s, pui_scroll_cross(s->axis, c));
    int lines = pui_cell_lines(g, s->item_count);
    s->content = (lines > 0) ? (float)(lines - 1) * g.stride_main + g.main : 0.0f;
    w->size = pui_scroll_size(s->axis, c, s->content, 0.0f);
    if (s->arena != NULL) {
        pui_build_visible_cells(w, g);
        return;
    }
    for (int i = 0; i < w->count; i++)
        pui_place_cell(g, w->children[i], i, -s->offset);
}

// ---------------------------------------------------------------------------
// SectionView: cells in sections, with headers
// ---------------------------------------------------------------------------

PuiWidget* pui_section_view(PuiArena* arena, PuiSectionViewStyle style, const int* counts,
    int section_count, float offset, PuiItemBuilder header, PuiSectionItemBuilder item,
    void* userdata) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SECTION_VIEW, NULL);
    PuiSections* sections = (PuiSections*)pui_arena_alloc(arena, sizeof(PuiSections));
    if (w == NULL || sections == NULL)
        return NULL;
    *sections = (PuiSections){
        .counts = counts,
        .count = (counts != NULL) ? section_count : 0,
        .header_extent = (header != NULL) ? fmaxf(style.header_extent, 0.0f) : 0.0f,
        .pin_headers = style.pin_headers,
        .item = item,
    };
    w->as.scroll = (PuiScroll){
        .axis = PUI_AXIS_VERTICAL,
        .offset = floorf(offset + 0.5f),
        .scrollbar = style.scrollbar,
        .scrollbar_draw = style.scrollbar_draw,
        .scrollbar_userdata = style.scrollbar_userdata,
        .lanes = style.cross_count,
        .item_extent = (style.item_extent > 0.0f) ? style.item_extent : 1.0f,
        .main_spacing = style.main_spacing,
        .cross_spacing = style.cross_spacing,
        .arena = arena,
        .builder = header,
        .userdata = userdata,
        .sections = sections,
    };
    return w;
}

// Both of these include the gap that follows.
static float pui_header_stride(const PuiScroll* s) {
    float extent = s->sections->header_extent;
    return (extent > 0.0f) ? extent + s->main_spacing : 0.0f;
}
static float pui_section_stride(const PuiScroll* s, PuiCells g, int section) {
    return pui_header_stride(s)
        + (float)pui_cell_lines(g, s->sections->counts[section]) * g.stride_main;
}

static PuiWidget* pui_build_header(const PuiWidget* w, int section, float y) {
    const PuiScroll* s = &w->as.scroll;
    PuiWidget* header = s->builder(s->arena, section, s->userdata);
    if (header != NULL) {
        pui_layout(header, pui_constraints_tight(w->size.width, s->sections->header_extent));
        pui_place(header, PUI_AXIS_VERTICAL, y, 0.0f);
    }
    return header;
}

// Builds the visible headers and items into `out` and returns how many there
// are. With a NULL `out` it only returns the most there can be.
static int pui_build_sections(const PuiWidget* w, PuiCells g, PuiWidget** out) {
    const PuiScroll* s = &w->as.scroll;
    const PuiSections* sections = s->sections;
    float viewport = w->size.height;
    int n = 0;
    int pinned = -1;
    float pinned_y = 0.0f;
    float top = -s->offset;
    for (int i = 0; i < sections->count && top < viewport; i++) {
        float bottom = top + pui_section_stride(s, g, i);
        float items_top = top + pui_header_stride(s);
        if (bottom <= 0.0f) {
            top = bottom;
            continue;
        }
        if (sections->header_extent > 0.0f) {
            if (sections->pin_headers && top < 0.0f) {
                // Stuck to the top until the next section pushes it out.
                pinned = i;
                pinned_y = fminf(bottom - s->main_spacing - sections->header_extent, 0.0f);
            } else if (top + sections->header_extent > 0.0f) {
                PuiWidget* header = (out != NULL) ? pui_build_header(w, i, top) : NULL;
                if (out == NULL)
                    n++;
                else if (header != NULL)
                    out[n++] = header;
            }
        }
        int first_line = (items_top < 0.0f) ? (int)(-items_top / g.stride_main) : 0;
        PuiSectionItemBuilder build = sections->item;
        for (int j = first_line * g.lanes; build != NULL && j < sections->counts[i]; j++) {
            int line = j / g.lanes;
            if (items_top + (float)line * g.stride_main >= viewport)
                break;
            PuiWidget* item = (out != NULL) ? build(s->arena, i, j, s->userdata) : NULL;
            if (out == NULL) {
                n++;
            } else if (item != NULL) {
                pui_place_cell(g, item, j, items_top);
                out[n++] = item;
            }
        }
        top = bottom;
    }
    if (pinned >= 0) { // last, so it paints over the items
        PuiWidget* header = (out != NULL) ? pui_build_header(w, pinned, pinned_y) : NULL;
        if (out == NULL)
            n++;
        else if (header != NULL)
            out[n++] = header;
    }
    return n;
}

void pui_layout_section_view(PuiWidget* w, PuiConstraints c) {
    PuiScroll* s = &w->as.scroll;
    PuiCells g = pui_cells(s, pui_scroll_cross(s->axis, c));
    float content = 0.0f;
    for (int i = 0; i < s->sections->count; i++)
        content += pui_section_stride(s, g, i);
    s->content = (content > 0.0f) ? content - s->main_spacing : 0.0f;
    w->size = pui_scroll_size(s->axis, c, s->content, 0.0f);

    int most = pui_build_sections(w, g, NULL);
    w->children = (PuiWidget**)pui_arena_alloc(s->arena, (size_t)most * sizeof(PuiWidget*));
    w->count = (w->children != NULL) ? pui_build_sections(w, g, w->children) : 0;
}

float pui_section_view_reveal_offset(const PuiWidget* section_view, int section, int index) {
    const PuiScroll* s = pui_scroll_of(section_view);
    if (s == NULL || s->sections == NULL)
        return 0.0f;
    if (section < 0 || section >= s->sections->count)
        return s->offset;
    PuiCells g = pui_cells(s, section_view->size.width);
    float start = pui_header_stride(s);
    for (int i = 0; i < section; i++)
        start += pui_section_stride(s, g, i);
    int line = (index > 0) ? index / g.lanes : 0;
    start += (float)line * g.stride_main;
    float end = start + g.main;
    if (s->sections->pin_headers || line == 0)
        start -= pui_header_stride(s);
    return pui_reveal(section_view, start, end);
}

// ---------------------------------------------------------------------------
// Offsets
// ---------------------------------------------------------------------------

static float pui_reveal_item(const PuiWidget* w, int index) {
    const PuiScroll* s = pui_scroll_of(w);
    if (s == NULL)
        return 0.0f;
    int count = s->item_count;
    if (count <= 0)
        return s->offset;
    index = (index < 0) ? 0 : (index >= count) ? count - 1 : index;
    if (w->kind == PUI_WIDGET_LIST_VIEW) {
        const PuiWidget* child = w->children[index];
        float start = s->offset + ((s->axis == PUI_AXIS_VERTICAL) ? child->rel_y : child->rel_x);
        return pui_reveal(w, start, start + pui_swap_size(s->axis, child->size).width);
    }
    PuiCells g = pui_cells(s, pui_swap_size(s->axis, w->size).height);
    int line = index / g.lanes;
    float start = (float)line * g.stride_main;
    return pui_reveal(w, start, start + g.main);
}

float pui_list_view_max_scroll(const PuiWidget* list_view) {
    return pui_max_scroll(list_view);
}
float pui_list_view_builder_max_scroll(const PuiWidget* lvb) {
    return pui_max_scroll(lvb);
}
float pui_grid_view_max_scroll(const PuiWidget* grid_view) {
    return pui_max_scroll(grid_view);
}
float pui_grid_view_builder_max_scroll(const PuiWidget* gvb) {
    return pui_max_scroll(gvb);
}
float pui_section_view_max_scroll(const PuiWidget* section_view) {
    return pui_max_scroll(section_view);
}
float pui_scroll_view_max_scroll(const PuiWidget* scroll_view) {
    return pui_max_scroll(scroll_view);
}

float pui_list_view_reveal_offset(const PuiWidget* list_view, int index) {
    return pui_reveal_item(list_view, index);
}
float pui_list_view_builder_reveal_offset(const PuiWidget* lvb, int index) {
    return pui_reveal_item(lvb, index);
}
float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index) {
    return pui_reveal_item(grid_view, index);
}
float pui_grid_view_builder_reveal_offset(const PuiWidget* gvb, int index) {
    return pui_reveal_item(gvb, index);
}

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
    dt = fmaxf(dt, 0.0f);
    max_scroll = fmaxf(max_scroll, 0.0f);
    if (sim->has_target) {
        float target = pui_clampf(sim->target, 0.0f, max_scroll);
        sim->offset = pui_approach(sim->offset, target, 12.0f, dt);
        sim->has_target = (sim->offset != target);
    } else if (sim->velocity != 0.0f) {
        sim->offset += sim->velocity * dt;
        sim->velocity *= expf(-4.0f * dt);
        if (fabsf(sim->velocity) < 2.0f)
            sim->velocity = 0.0f;
    }
    float clamped = pui_clampf(sim->offset, 0.0f, max_scroll);
    if (clamped != sim->offset) {
        sim->offset = clamped;
        sim->velocity = 0.0f;
    }
    return sim->offset;
}
