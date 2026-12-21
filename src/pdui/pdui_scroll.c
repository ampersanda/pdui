// ListView, GridView, their builders, SectionView, SingleChildScrollView, and
// scroll physics.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// Shared by every scrollable
// ---------------------------------------------------------------------------

static const PduiScroll* pdui_scroll_of(const PduiWidget* w) {
    if (w == NULL)
        return NULL;
    int scrolls = w->kind == PDUI_WIDGET_LIST_VIEW || w->kind == PDUI_WIDGET_GRID_VIEW
        || w->kind == PDUI_WIDGET_SECTION_VIEW;

    return scrolls ? &w->as.scroll : NULL;
}

static float pdui_viewport(const PduiWidget* w) {
    return pdui_swap_size(w->as.scroll.axis, w->size).width;
}

static float pdui_max_scroll(const PduiWidget* w) {
    const PduiScroll* s = pdui_scroll_of(w);

    return (s != NULL) ? fmaxf(s->content - pdui_viewport(w), 0.0f) : 0.0f;
}

// Smallest offset change that shows [start, end).
static float pdui_reveal(const PduiWidget* w, float start, float end) {
    float offset = w->as.scroll.offset;

    if (start < offset)
        offset = start;
    else if (end > offset + pdui_viewport(w))
        offset = end - pdui_viewport(w);

    return pdui_clampf(offset, 0.0f, pdui_max_scroll(w));
}

// Fills bounded axes; unbounded ones shrink to `content` and `cross`.
static PduiSize pdui_scroll_size(PduiAxis axis, PduiConstraints c, float content, float cross) {
    c = pdui_swap_constraints(axis, c);
    PduiSize size = { pdui_fill(c.max_width, content), pdui_fill(c.max_height, cross) };

    return pdui_swap_size(axis, pdui_constraints_constrain(c, size));
}

static float pdui_scroll_cross(PduiAxis axis, PduiConstraints c) {
    return pdui_swap_size(axis, pdui_scroll_size(axis, c, 0.0f, 0.0f)).height;
}

static void pdui_scrollbar_builtin(
    PlaydateAPI* pd, PduiRect track, PduiRect thumb, void* userdata) {
    (void)userdata;
    PduiPixels t = pdui_pixels(track.x, track.y, (PduiSize){ track.width, track.height });
    PduiPixels b = pdui_pixels(
        thumb.x + 1.0f, thumb.y + 1.0f, (PduiSize){ thumb.width - 2.0f, thumb.height - 2.0f });
    pd->graphics->fillRect(t.x, t.y, t.width, t.height, kColorWhite);
    pd->graphics->drawRect(t.x, t.y, t.width, t.height, kColorBlack);
    pd->graphics->fillRect(b.x, b.y, b.width, b.height, kColorBlack);
}

static void pdui_paint_scrollbar(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const float thickness = 4.0f;
    const PduiScroll* s = &w->as.scroll;
    float viewport = pdui_viewport(w);
    float max_scroll = pdui_max_scroll(w);

    if (s->scrollbar == PDUI_SCROLLBAR_HIDDEN || max_scroll <= 0.0f)
        return;
    float length = fmaxf(viewport / s->content * viewport, 8.0f);
    float start = pdui_clampf(s->offset / max_scroll, 0.0f, 1.0f) * (viewport - length);
    PduiRect track, thumb;

    if (s->axis == PDUI_AXIS_VERTICAL) {
        track = (PduiRect){ x + w->size.width - thickness, y, thickness, viewport };
        thumb = (PduiRect){ track.x, y + start, thickness, length };
    } else {
        track = (PduiRect){ x, y + w->size.height - thickness, viewport, thickness };
        thumb = (PduiRect){ x + start, track.y, length, thickness };
    }
    PduiScrollbarDraw draw
        = (s->scrollbar_draw != NULL) ? s->scrollbar_draw : pdui_scrollbar_builtin;
    draw(pd, track, thumb, s->scrollbar_userdata);
}

static void pdui_paint_visible(
    const PduiWidget* w, PlaydateAPI* pd, PduiAxis axis, float x, float y) {
    float viewport = pdui_swap_size(axis, w->size).width;
    for (int i = 0; i < w->count; i++) {
        const PduiWidget* child = w->children[i];
        float start = (axis == PDUI_AXIS_VERTICAL) ? child->rel_y : child->rel_x;
        float end = start + pdui_swap_size(axis, child->size).width;

        if (end > 0.0f && start < viewport)
            pdui_paint(child, pd, x + child->rel_x, y + child->rel_y);
    }
}

void pdui_paint_viewport(const PduiWidget* w, PlaydateAPI* pd, PduiAxis axis, float x, float y) {
    PduiClip clip = pdui_push_clip(pd, (PduiRect){ x, y, w->size.width, w->size.height });
    pdui_paint_visible(w, pd, axis, x, y);
    pdui_pop_clip(pd, clip);
}

void pdui_paint_scrollable(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiClip clip = pdui_push_clip(pd, (PduiRect){ x, y, w->size.width, w->size.height });
    pdui_paint_visible(w, pd, w->as.scroll.axis, x, y);
    pdui_paint_scrollbar(w, pd, x, y);
    pdui_pop_clip(pd, clip);
}

// ---------------------------------------------------------------------------
// ListView and SingleChildScrollView: items of any size
// ---------------------------------------------------------------------------

PduiWidget* pdui_list_view(PduiArena* arena, PduiListViewStyle style, float offset,
    PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_LIST_VIEW, children, count);

    if (w == NULL)
        return NULL;
    w->as.scroll = (PduiScroll){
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

PduiWidget* pdui_single_child_scroll_view(
    PduiArena* arena, PduiAxis axis, float offset, PduiWidget* child) {
    return pdui_list_view(arena, (PduiListViewStyle){ .axis = axis }, offset, &child, 1);
}

void pdui_layout_list_view(PduiWidget* w, PduiConstraints c) {
    PduiScroll* s = &w->as.scroll;
    float max_cross = pdui_swap_constraints(s->axis, c).max_height;
    PduiConstraints item = pdui_swap_constraints(
        s->axis, (PduiConstraints){ 0.0f, PDUI_INFINITY, pdui_fill(max_cross, 0.0f), max_cross });
    float pos = 0.0f;
    float widest = 0.0f;
    for (int i = 0; i < w->count; i++) {
        PduiSize size = pdui_swap_size(s->axis, pdui_layout(w->children[i], item));
        pdui_place(w->children[i], s->axis, pos - s->offset, 0.0f);
        pos += size.width + s->main_spacing;
        widest = fmaxf(widest, size.height);
    }
    s->content = (w->count > 0) ? pos - s->main_spacing : 0.0f;
    w->size = pdui_scroll_size(s->axis, c, s->content, widest);
}

// ---------------------------------------------------------------------------
// GridView, and both builders: equal cells
// ---------------------------------------------------------------------------

// A line is one row of cells when scrolling vertically, one column otherwise.
typedef struct {
    PduiAxis axis;
    int lanes; // cells per line
    float main; // cell size
    float cross;
    float stride_main; // cell size plus gap
    float stride_cross;
} PduiCells;

static PduiCells pdui_cells(const PduiScroll* s, float viewport_cross) {
    PduiCells g = { .axis = s->axis, .lanes = (s->lanes > 1) ? s->lanes : 1 };
    float ratio = (s->aspect_ratio > 0.0f) ? s->aspect_ratio : 1.0f;
    g.cross
        = fmaxf((viewport_cross - s->cross_spacing * (float)(g.lanes - 1)) / (float)g.lanes, 0.0f);

    if (s->item_extent > 0.0f)
        g.main = s->item_extent;
    else
        g.main = (s->axis == PDUI_AXIS_VERTICAL) ? g.cross / ratio : g.cross * ratio;
    g.stride_main = g.main + s->main_spacing;
    g.stride_cross = g.cross + s->cross_spacing;

    return g;
}

static int pdui_cell_lines(PduiCells g, int count) {
    return (count > 0) ? (count + g.lanes - 1) / g.lanes : 0;
}

// Places the index-th cell of a block of cells that starts at `origin`.
static void pdui_place_cell(PduiCells g, PduiWidget* item, int index, float origin) {
    PduiSize size = pdui_swap_size(g.axis, (PduiSize){ g.main, g.cross });
    pdui_layout(item, pdui_constraints_tight(size.width, size.height));
    int line = index / g.lanes;
    pdui_place(item, g.axis, origin + (float)line * g.stride_main,
        (float)(index % g.lanes) * g.stride_cross);
}

PduiWidget* pdui_grid_view(PduiArena* arena, PduiGridViewStyle style, float offset,
    PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc_multi(arena, PDUI_WIDGET_GRID_VIEW, children, count);

    if (w == NULL)
        return NULL;
    w->as.scroll = (PduiScroll){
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

PduiWidget* pdui_grid_view_builder(PduiArena* arena, PduiGridViewStyle style, int item_count,
    float offset, PduiItemBuilder builder, void* userdata) {
    PduiWidget* w = pdui_grid_view(arena, style, offset, NULL, 0);

    if (w == NULL)
        return NULL;
    w->as.scroll.item_count = item_count;
    w->as.scroll.arena = arena;
    w->as.scroll.builder = builder;
    w->as.scroll.userdata = userdata;

    return w;
}

PduiWidget* pdui_list_view_builder(PduiArena* arena, PduiListViewStyle style, float item_extent,
    int item_count, float offset, PduiItemBuilder builder, void* userdata) {
    PduiWidget* w = pdui_grid_view_builder(arena,
        (PduiGridViewStyle){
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

static void pdui_build_visible_cells(PduiWidget* w, PduiCells g) {
    const PduiScroll* s = &w->as.scroll;
    w->count = 0;

    if (s->builder == NULL || g.stride_main <= 0.0f)
        return;
    int first_line = (s->offset > 0.0f) ? (int)(s->offset / g.stride_main) : 0;
    int last_line = (int)floorf((s->offset + pdui_viewport(w)) / g.stride_main);
    int first = first_line * g.lanes;
    int end = (last_line + 1) * g.lanes;

    if (end > s->item_count)
        end = s->item_count;

    if (end <= first)
        return;
    w->children
        = (PduiWidget**)pdui_arena_alloc(s->arena, (size_t)(end - first) * sizeof(PduiWidget*));

    if (w->children == NULL)
        return;
    for (int i = first; i < end; i++) {
        PduiWidget* item = s->builder(s->arena, i, s->userdata);

        if (item == NULL)
            continue;
        pdui_place_cell(g, item, i, -s->offset);
        w->children[w->count++] = item;
    }
}

void pdui_layout_grid_view(PduiWidget* w, PduiConstraints c) {
    PduiScroll* s = &w->as.scroll;
    PduiCells g = pdui_cells(s, pdui_scroll_cross(s->axis, c));
    int lines = pdui_cell_lines(g, s->item_count);
    s->content = (lines > 0) ? (float)(lines - 1) * g.stride_main + g.main : 0.0f;
    w->size = pdui_scroll_size(s->axis, c, s->content, 0.0f);

    if (s->arena != NULL) {
        pdui_build_visible_cells(w, g);
        return;
    }
    for (int i = 0; i < w->count; i++)
        pdui_place_cell(g, w->children[i], i, -s->offset);
}

// ---------------------------------------------------------------------------
// SectionView: cells in sections, with headers
// ---------------------------------------------------------------------------

PduiWidget* pdui_section_view(PduiArena* arena, PduiSectionViewStyle style, const int* counts,
    int section_count, float offset, PduiItemBuilder header, PduiSectionItemBuilder item,
    void* userdata) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_SECTION_VIEW, NULL);
    PduiSections* sections = (PduiSections*)pdui_arena_alloc(arena, sizeof(PduiSections));

    if (w == NULL || sections == NULL)
        return NULL;
    *sections = (PduiSections){
        .counts = counts,
        .count = (counts != NULL) ? section_count : 0,
        .header_extent = (header != NULL) ? fmaxf(style.header_extent, 0.0f) : 0.0f,
        .pin_headers = style.pin_headers,
        .item = item,
    };
    w->as.scroll = (PduiScroll){
        .axis = PDUI_AXIS_VERTICAL,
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
static float pdui_header_stride(const PduiScroll* s) {
    float extent = s->sections->header_extent;

    return (extent > 0.0f) ? extent + s->main_spacing : 0.0f;
}
static float pdui_section_stride(const PduiScroll* s, PduiCells g, int section) {
    return pdui_header_stride(s)
        + (float)pdui_cell_lines(g, s->sections->counts[section]) * g.stride_main;
}

static PduiWidget* pdui_build_header(const PduiWidget* w, int section, float y) {
    const PduiScroll* s = &w->as.scroll;
    PduiWidget* header = s->builder(s->arena, section, s->userdata);

    if (header != NULL) {
        pdui_layout(header, pdui_constraints_tight(w->size.width, s->sections->header_extent));
        pdui_place(header, PDUI_AXIS_VERTICAL, y, 0.0f);
    }

    return header;
}

// Builds the visible headers and items into `out` and returns how many there
// are. With a NULL `out` it only returns the most there can be.
static int pdui_build_sections(const PduiWidget* w, PduiCells g, PduiWidget** out) {
    const PduiScroll* s = &w->as.scroll;
    const PduiSections* sections = s->sections;
    float viewport = w->size.height;
    int n = 0;
    int pinned = -1;
    float pinned_y = 0.0f;
    float top = -s->offset;
    for (int i = 0; i < sections->count && top < viewport; i++) {
        float bottom = top + pdui_section_stride(s, g, i);
        float items_top = top + pdui_header_stride(s);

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
                PduiWidget* header = (out != NULL) ? pdui_build_header(w, i, top) : NULL;

                if (out == NULL)
                    n++;
                else if (header != NULL)
                    out[n++] = header;
            }
        }
        int first_line = (items_top < 0.0f) ? (int)(-items_top / g.stride_main) : 0;
        PduiSectionItemBuilder build = sections->item;
        for (int j = first_line * g.lanes; build != NULL && j < sections->counts[i]; j++) {
            int line = j / g.lanes;

            if (items_top + (float)line * g.stride_main >= viewport)
                break;
            PduiWidget* item = (out != NULL) ? build(s->arena, i, j, s->userdata) : NULL;

            if (out == NULL) {
                n++;
            } else if (item != NULL) {
                pdui_place_cell(g, item, j, items_top);
                out[n++] = item;
            }
        }
        top = bottom;
    }

    if (pinned >= 0) { // last, so it paints over the items
        PduiWidget* header = (out != NULL) ? pdui_build_header(w, pinned, pinned_y) : NULL;

        if (out == NULL)
            n++;
        else if (header != NULL)
            out[n++] = header;
    }

    return n;
}

void pdui_layout_section_view(PduiWidget* w, PduiConstraints c) {
    PduiScroll* s = &w->as.scroll;
    PduiCells g = pdui_cells(s, pdui_scroll_cross(s->axis, c));
    float content = 0.0f;
    for (int i = 0; i < s->sections->count; i++)
        content += pdui_section_stride(s, g, i);
    s->content = (content > 0.0f) ? content - s->main_spacing : 0.0f;
    w->size = pdui_scroll_size(s->axis, c, s->content, 0.0f);

    int most = pdui_build_sections(w, g, NULL);
    w->children = (PduiWidget**)pdui_arena_alloc(s->arena, (size_t)most * sizeof(PduiWidget*));
    w->count = (w->children != NULL) ? pdui_build_sections(w, g, w->children) : 0;
}

float pdui_section_view_reveal_offset(const PduiWidget* section_view, int section, int index) {
    const PduiScroll* s = pdui_scroll_of(section_view);

    if (s == NULL || s->sections == NULL)
        return 0.0f;

    if (section < 0 || section >= s->sections->count)
        return s->offset;
    PduiCells g = pdui_cells(s, section_view->size.width);
    float start = pdui_header_stride(s);
    for (int i = 0; i < section; i++)
        start += pdui_section_stride(s, g, i);
    int line = (index > 0) ? index / g.lanes : 0;
    start += (float)line * g.stride_main;
    float end = start + g.main;

    if (s->sections->pin_headers || line == 0)
        start -= pdui_header_stride(s);

    return pdui_reveal(section_view, start, end);
}

// ---------------------------------------------------------------------------
// Offsets
// ---------------------------------------------------------------------------

static float pdui_reveal_item(const PduiWidget* w, int index) {
    const PduiScroll* s = pdui_scroll_of(w);

    if (s == NULL)
        return 0.0f;
    int count = s->item_count;

    if (count <= 0)
        return s->offset;
    index = (index < 0) ? 0 : (index >= count) ? count - 1 : index;

    if (w->kind == PDUI_WIDGET_LIST_VIEW) {
        const PduiWidget* child = w->children[index];
        float start = s->offset + ((s->axis == PDUI_AXIS_VERTICAL) ? child->rel_y : child->rel_x);
        return pdui_reveal(w, start, start + pdui_swap_size(s->axis, child->size).width);
    }
    PduiCells g = pdui_cells(s, pdui_swap_size(s->axis, w->size).height);
    int line = index / g.lanes;
    float start = (float)line * g.stride_main;

    return pdui_reveal(w, start, start + g.main);
}

float pdui_list_view_max_scroll(const PduiWidget* list_view) {
    return pdui_max_scroll(list_view);
}
float pdui_list_view_builder_max_scroll(const PduiWidget* lvb) {
    return pdui_max_scroll(lvb);
}
float pdui_grid_view_max_scroll(const PduiWidget* grid_view) {
    return pdui_max_scroll(grid_view);
}
float pdui_grid_view_builder_max_scroll(const PduiWidget* gvb) {
    return pdui_max_scroll(gvb);
}
float pdui_section_view_max_scroll(const PduiWidget* section_view) {
    return pdui_max_scroll(section_view);
}
float pdui_scroll_view_max_scroll(const PduiWidget* scroll_view) {
    return pdui_max_scroll(scroll_view);
}

float pdui_list_view_reveal_offset(const PduiWidget* list_view, int index) {
    return pdui_reveal_item(list_view, index);
}
float pdui_list_view_builder_reveal_offset(const PduiWidget* lvb, int index) {
    return pdui_reveal_item(lvb, index);
}
float pdui_grid_view_reveal_offset(const PduiWidget* grid_view, int index) {
    return pdui_reveal_item(grid_view, index);
}
float pdui_grid_view_builder_reveal_offset(const PduiWidget* gvb, int index) {
    return pdui_reveal_item(gvb, index);
}

// ---------------------------------------------------------------------------
// Scroll physics
// ---------------------------------------------------------------------------

void pdui_scroll_by(PduiScrollSim* sim, float delta) {
    sim->offset += delta;
    sim->velocity = 0.0f;
    sim->has_target = 0;
}

void pdui_scroll_fling(PduiScrollSim* sim, float velocity) {
    sim->velocity = velocity;
    sim->has_target = 0;
}

void pdui_scroll_to(PduiScrollSim* sim, float target) {
    sim->target = target;
    sim->has_target = 1;
    sim->velocity = 0.0f;
}

int pdui_scroll_settled(const PduiScrollSim* sim) {
    return !sim->has_target && sim->velocity == 0.0f;
}

float pdui_scroll_tick(PduiScrollSim* sim, float dt, float max_scroll) {
    dt = fmaxf(dt, 0.0f);
    max_scroll = fmaxf(max_scroll, 0.0f);

    if (sim->has_target) {
        float target = pdui_clampf(sim->target, 0.0f, max_scroll);
        sim->offset = pdui_approach(sim->offset, target, 12.0f, dt);
        sim->has_target = (sim->offset != target);
    } else if (sim->velocity != 0.0f) {
        sim->offset += sim->velocity * dt;
        sim->velocity *= expf(-4.0f * dt);

        if (fabsf(sim->velocity) < 2.0f)
            sim->velocity = 0.0f;
    }
    float clamped = pdui_clampf(sim->offset, 0.0f, max_scroll);

    if (clamped != sim->offset) {
        sim->offset = clamped;
        sim->velocity = 0.0f;
    }

    return sim->offset;
}
