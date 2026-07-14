#include "pui.h"

#include <string.h>

static inline float pui_clampf(float v, float lo, float hi);

// Playdate API access for layout-time work (Text measurement). Set by
// pui_init() / pui_render_frame().
static PlaydateAPI* pui_pd;

// Ambient font pushed by DefaultTextStyle during layout (recursion-scoped:
// each DefaultTextStyle saves/restores around its child).
static LCDFont* pui_ambient_font;

void pui_init(PlaydateAPI* pd)
{
    pui_pd = pd;
}

// ---------------------------------------------------------------------------
// Clip stack
//
// Playdate exposes a single clip rect, so nesting (ListView inside ClipRect,
// etc.) is handled here: pushes intersect with the current top and pops
// restore the previous rect.
// ---------------------------------------------------------------------------

#define PUI_CLIP_MAX 8

static PuiRect pui_clip_stack[PUI_CLIP_MAX];
static int pui_clip_depth;

static void pui_push_clip(PlaydateAPI* pd, PuiRect r)
{
    if (pui_clip_depth > 0) {
        PuiRect top = pui_clip_stack[pui_clip_depth - 1];
        float x0 = (r.x > top.x) ? r.x : top.x;
        float y0 = (r.y > top.y) ? r.y : top.y;
        float x1 = r.x + r.width;
        float tx1 = top.x + top.width;
        if (tx1 < x1)
            x1 = tx1;
        float y1 = r.y + r.height;
        float ty1 = top.y + top.height;
        if (ty1 < y1)
            y1 = ty1;
        r = (PuiRect){ x0, y0, (x1 > x0) ? x1 - x0 : 0.0f, (y1 > y0) ? y1 - y0 : 0.0f };
    }
    if (pui_clip_depth < PUI_CLIP_MAX)
        pui_clip_stack[pui_clip_depth] = r;
    pui_clip_depth++;
    pd->graphics->setClipRect((int)r.x, (int)r.y,
        (int)(r.width + 0.5f), (int)(r.height + 0.5f));
}

static void pui_pop_clip(PlaydateAPI* pd)
{
    if (pui_clip_depth > 0)
        pui_clip_depth--;
    if (pui_clip_depth > 0 && pui_clip_depth <= PUI_CLIP_MAX) {
        PuiRect r = pui_clip_stack[pui_clip_depth - 1];
        pd->graphics->setClipRect((int)r.x, (int)r.y,
            (int)(r.width + 0.5f), (int)(r.height + 0.5f));
    } else {
        pd->graphics->clearClipRect();
    }
}

// ---------------------------------------------------------------------------
// Scrollbar
// ---------------------------------------------------------------------------

// Built-in bar: 4px gutter at the trailing edge, 1px frame, 2px thumb.
static void pui_scrollbar_builtin(PlaydateAPI* pd, PuiRect track, PuiRect thumb, void* userdata)
{
    (void)userdata;
    pd->graphics->fillRect((int)track.x, (int)track.y,
        (int)(track.width + 0.5f), (int)(track.height + 0.5f), kColorWhite);
    pd->graphics->drawRect((int)track.x, (int)track.y,
        (int)(track.width + 0.5f), (int)(track.height + 0.5f), kColorBlack);
    pd->graphics->fillRect((int)(thumb.x + 1.0f), (int)(thumb.y + 1.0f),
        (int)(thumb.width - 2.0f + 0.5f), (int)(thumb.height - 2.0f + 0.5f), kColorBlack);
}

// Draws a scrollbar over the trailing edge of a scrollable at (x, y) with
// size `size`, scrolled `offset` of `content` px along `axis`.
static void pui_draw_scrollbar(PlaydateAPI* pd, PuiAxis axis, float x, float y,
    PuiSize size, float offset, float content,
    PuiScrollbarMode mode, PuiScrollbarDraw draw, void* userdata)
{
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

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

static inline float pui_clampf(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

PuiConstraints pui_constraints_tight(float width, float height)
{
    return (PuiConstraints){
        .min_width = width,
        .max_width = width,
        .min_height = height,
        .max_height = height,
    };
}

PuiConstraints pui_constraints_loose(float max_width, float max_height)
{
    return (PuiConstraints){
        .min_width = 0.0f,
        .max_width = max_width,
        .min_height = 0.0f,
        .max_height = max_height,
    };
}

PuiSize pui_constraints_constrain(PuiConstraints c, PuiSize size)
{
    return (PuiSize){
        .width = pui_clampf(size.width, c.min_width, c.max_width),
        .height = pui_clampf(size.height, c.min_height, c.max_height),
    };
}

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------

#define PUI_ARENA_ALIGN 8u

void pui_arena_init(PuiArena* arena, void* buffer, size_t capacity)
{
    arena->base = (uint8_t*)buffer;
    arena->capacity = capacity;
    arena->used = 0;
}

void pui_arena_reset(PuiArena* arena)
{
    arena->used = 0;
}

void* pui_arena_alloc(PuiArena* arena, size_t size)
{
    size_t offset = (arena->used + (PUI_ARENA_ALIGN - 1)) & ~(size_t)(PUI_ARENA_ALIGN - 1);
    if (size > arena->capacity - offset || offset > arena->capacity)
        return NULL;
    arena->used = offset + size;
    return arena->base + offset;
}

// ---------------------------------------------------------------------------
// Widget constructors
// ---------------------------------------------------------------------------

static PuiWidget* pui_widget_alloc(PuiArena* arena, PuiWidgetKind kind, PuiWidget* child)
{
    PuiWidget* w = pui_arena_alloc(arena, sizeof(PuiWidget));
    if (w == NULL)
        return NULL;
    w->kind = kind;
    w->child = child;
    w->size = (PuiSize){ 0.0f, 0.0f };
    w->rel_x = 0.0f;
    w->rel_y = 0.0f;
    return w;
}

// Copies the caller's (typically stack-temporary) child list into the arena,
// dropping NULL entries. Returns the surviving count; *out is NULL only when
// the arena is exhausted (count 0 yields an empty, valid widget).
static int pui_copy_children(PuiArena* arena, PuiWidget* const* children, int count,
    PuiWidget*** out)
{
    int kept = 0;
    for (int i = 0; i < count; i++) {
        if (children[i] != NULL)
            kept++;
    }
    *out = NULL;
    if (kept == 0)
        return 0;
    PuiWidget** copy = pui_arena_alloc(arena, (size_t)kept * sizeof(PuiWidget*));
    if (copy == NULL)
        return -1;
    int j = 0;
    for (int i = 0; i < count; i++) {
        if (children[i] != NULL)
            copy[j++] = children[i];
    }
    *out = copy;
    return kept;
}

PuiWidget* pui_sized_box(PuiArena* arena, float width, float height, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.sized_box.width = width;
    w->as.sized_box.height = height;
    return w;
}

PuiWidget* pui_colored_box(PuiArena* arena, LCDColor color, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_COLORED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.colored_box.color = color;
    return w;
}

PuiWidget* pui_padding(PuiArena* arena, PuiEdgeInsets insets, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PADDING, child);
    if (w == NULL)
        return NULL;
    w->as.padding.insets = insets;
    return w;
}

PuiWidget* pui_padding_all(PuiArena* arena, float inset, PuiWidget* child)
{
    return pui_padding(arena, pui_edge_insets_all(inset), child);
}

PuiWidget* pui_fractionally_sized_box(PuiArena* arena, float width_factor, float height_factor, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FRACTIONALLY_SIZED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.fractionally_sized_box.width_factor = width_factor;
    w->as.fractionally_sized_box.height_factor = height_factor;
    return w;
}

PuiWidget* pui_flex(PuiArena* arena, PuiAxis axis, PuiFlexStyle style,
    PuiWidget* const* children, int count)
{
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

PuiWidget* pui_row(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count)
{
    return pui_flex(arena, PUI_AXIS_HORIZONTAL, style, children, count);
}

PuiWidget* pui_column(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count)
{
    return pui_flex(arena, PUI_AXIS_VERTICAL, style, children, count);
}

PuiWidget* pui_wrap(PuiArena* arena, float spacing, float run_spacing,
    PuiWidget* const* children, int count)
{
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

static PuiWidget* pui_flexible_make(PuiArena* arena, int flex, int tight, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_FLEXIBLE, child);
    if (w == NULL)
        return NULL;
    w->as.flexible.flex = (flex >= 1) ? flex : 1;
    w->as.flexible.tight = tight;
    return w;
}

PuiWidget* pui_expanded(PuiArena* arena, int flex, PuiWidget* child)
{
    return pui_flexible_make(arena, flex, 1, child);
}

PuiWidget* pui_flexible(PuiArena* arena, int flex, PuiWidget* child)
{
    return pui_flexible_make(arena, flex, 0, child);
}

PuiWidget* pui_align(PuiArena* arena, PuiAlignment alignment, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ALIGN, child);
    if (w == NULL)
        return NULL;
    w->as.align.alignment = alignment;
    return w;
}

PuiWidget* pui_center(PuiArena* arena, PuiWidget* child)
{
    return pui_align(arena, PUI_ALIGNMENT_CENTER, child);
}

PuiWidget* pui_text(PuiArena* arena, const char* text, LCDFont* font)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TEXT, NULL);
    if (w == NULL)
        return NULL;
    w->as.text.text = text;
    w->as.text.len = (text != NULL) ? strlen(text) : 0;
    w->as.text.font = font;
    return w;
}

PuiWidget* pui_stack(PuiArena* arena, PuiAlignment alignment, PuiWidget* const* children, int count)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_STACK, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.stack.children);
    if (kept < 0)
        return NULL;
    w->as.stack.count = kept;
    w->as.stack.alignment = alignment;
    return w;
}

PuiWidget* pui_positioned(PuiArena* arena, float left, float top, float right, float bottom, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_POSITIONED, child);
    if (w == NULL)
        return NULL;
    w->as.positioned.left = left;
    w->as.positioned.top = top;
    w->as.positioned.right = right;
    w->as.positioned.bottom = bottom;
    return w;
}

PuiWidget* pui_positioned_fill(PuiArena* arena, PuiWidget* child)
{
    return pui_positioned(arena, 0.0f, 0.0f, 0.0f, 0.0f, child);
}

PuiWidget* pui_constrained_box(PuiArena* arena, PuiConstraints extra, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_CONSTRAINED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.constrained_box.extra = extra;
    return w;
}

PuiWidget* pui_decorated_box(PuiArena* arena, PuiDecoration decoration, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DECORATED_BOX, child);
    if (w == NULL)
        return NULL;
    w->as.decorated_box.decoration = decoration;
    return w;
}

PuiWidget* pui_list_view(PuiArena* arena, PuiListViewStyle style, float offset, PuiWidget* const* children, int count)
{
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

float pui_list_view_max_scroll(const PuiWidget* list_view)
{
    if (list_view == NULL || list_view->kind != PUI_WIDGET_LIST_VIEW)
        return 0.0f;
    float viewport = (list_view->as.list_view.style.axis == PUI_AXIS_VERTICAL)
        ? list_view->size.height
        : list_view->size.width;
    float max = list_view->as.list_view.content_main - viewport;
    return (max > 0.0f) ? max : 0.0f;
}

// Shared by ListView and GridView: smallest offset change that reveals the
// item spanning [item_start, item_end) in a viewport of `extent`.
static float pui_reveal(float offset, float viewport, float item_start, float item_end, float max_scroll)
{
    if (item_start < offset)
        offset = item_start;
    else if (item_end > offset + viewport)
        offset = item_end - viewport;
    return pui_clampf(offset, 0.0f, max_scroll);
}

float pui_list_view_reveal_offset(const PuiWidget* list_view, int index)
{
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
    return pui_reveal(offset, viewport, start, start + extent,
        pui_list_view_max_scroll(list_view));
}

PuiWidget* pui_grid_view(PuiArena* arena, PuiGridViewStyle style, float offset, PuiWidget* const* children, int count)
{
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

float pui_grid_view_max_scroll(const PuiWidget* grid_view)
{
    if (grid_view == NULL || grid_view->kind != PUI_WIDGET_GRID_VIEW)
        return 0.0f;
    float max = grid_view->as.grid_view.content_main - grid_view->size.height;
    return (max > 0.0f) ? max : 0.0f;
}

float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index)
{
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

PuiWidget* pui_button(PuiArena* arena, int focused, PuiOnPress on_press, void* userdata, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_BUTTON, child);
    if (w == NULL)
        return NULL;
    w->as.button.focused = focused;
    w->as.button.on_press = on_press;
    w->as.button.userdata = userdata;
    return w;
}

int pui_dispatch_press(const PuiWidget* root, PDButtons pushed)
{
    if (root == NULL || (pushed & kButtonA) == 0)
        return 0;
    if (root->kind == PUI_WIDGET_BUTTON && root->as.button.focused
        && root->as.button.on_press != NULL) {
        root->as.button.on_press(root->as.button.userdata);
        return 1;
    }
    // Multi-child kinds carry their arrays in the union; everything else
    // recurses through `child`.
    PuiWidget* const* children = NULL;
    int n = 0;
    switch (root->kind) {
    case PUI_WIDGET_FLEX:
        children = root->as.flex.children;
        n = root->as.flex.count;
        break;
    case PUI_WIDGET_WRAP:
        children = root->as.wrap.children;
        n = root->as.wrap.count;
        break;
    case PUI_WIDGET_STACK:
        children = root->as.stack.children;
        n = root->as.stack.count;
        break;
    case PUI_WIDGET_LIST_VIEW:
        children = root->as.list_view.children;
        n = root->as.list_view.count;
        break;
    case PUI_WIDGET_GRID_VIEW:
        children = root->as.grid_view.children;
        n = root->as.grid_view.count;
        break;
    case PUI_WIDGET_INDEXED_STACK: {
        // Only the visible page receives presses.
        int idx = root->as.indexed_stack.index;
        if (idx >= 0 && idx < root->as.indexed_stack.count)
            return pui_dispatch_press(root->as.indexed_stack.children[idx], pushed);
        return 0;
    }
    default:
        return (root->child != NULL) ? pui_dispatch_press(root->child, pushed) : 0;
    }
    for (int i = 0; i < n; i++) {
        if (pui_dispatch_press(children[i], pushed))
            return 1;
    }
    return 0;
}

PuiWidget* pui_image(PuiArena* arena, LCDBitmap* bitmap)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_IMAGE, NULL);
    if (w == NULL)
        return NULL;
    w->as.image.bitmap = bitmap;
    return w;
}

PuiWidget* pui_default_text_style(PuiArena* arena, LCDFont* font, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DEFAULT_TEXT_STYLE, child);
    if (w == NULL)
        return NULL;
    w->as.default_text_style.font = font;
    return w;
}

PuiWidget* pui_layout_builder(PuiArena* arena, PuiLayoutBuilderFn fn, void* userdata)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_LAYOUT_BUILDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.layout_builder.fn = fn;
    w->as.layout_builder.userdata = userdata;
    w->as.layout_builder.arena = arena;
    return w;
}

PuiWidget* pui_clip_rect(PuiArena* arena, PuiWidget* child)
{
    return pui_widget_alloc(arena, PUI_WIDGET_CLIP_RECT, child);
}

PuiWidget* pui_aspect_ratio(PuiArena* arena, float ratio, PuiWidget* child)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_ASPECT_RATIO, child);
    if (w == NULL)
        return NULL;
    w->as.aspect_ratio.ratio = (ratio > 0.0f) ? ratio : 1.0f;
    return w;
}

PuiWidget* pui_indexed_stack(PuiArena* arena, int index, PuiAlignment alignment, PuiWidget* const* children, int count)
{
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_INDEXED_STACK, NULL);
    if (w == NULL)
        return NULL;
    int kept = pui_copy_children(arena, children, count, &w->as.indexed_stack.children);
    if (kept < 0)
        return NULL;
    w->as.indexed_stack.count = kept;
    w->as.indexed_stack.index = index;
    w->as.indexed_stack.alignment = alignment;
    return w;
}

PuiWidget* pui_spacer(PuiArena* arena, int flex)
{
    return pui_expanded(arena, flex, NULL);
}

// ---------------------------------------------------------------------------
// Layout: constraints down, sizes up
// ---------------------------------------------------------------------------

static void pui_layout_flex(PuiWidget* widget, PuiConstraints c)
{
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
    float child_min_cross =
        (st.cross_axis_alignment == PUI_CROSS_AXIS_ALIGNMENT_STRETCH) ? max_cross : 0.0f;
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

    widget->size = horizontal
        ? (PuiSize){ own_main, own_cross }
        : (PuiSize){ own_cross, own_main };
}

static void pui_layout_wrap(PuiWidget* widget, PuiConstraints c)
{
    PuiWidget** children = widget->as.wrap.children;
    int n = widget->as.wrap.count;
    float spacing = widget->as.wrap.spacing;
    float run_spacing = widget->as.wrap.run_spacing;
    float limit = c.max_width;

    // Items get a loose copy of the incoming width and an unbounded height.
    PuiConstraints cc = { 0.0f, limit, 0.0f, PUI_INFINITY };

    float widest_run = 0.0f;
    float run_x = 0.0f;      // next item's x within the current run
    float run_height = 0.0f; // tallest item in the current run
    float top = 0.0f;        // y of the current run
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
            advance = s.width;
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

static void pui_layout_stack(PuiWidget* widget, PuiConstraints c)
{
    PuiWidget** children = widget->as.stack.children;
    int n = widget->as.stack.count;
    PuiAlignment al = widget->as.stack.alignment;

    // Pass 1: non-positioned children get loose constraints; the biggest one
    // sets the Stack's size. All-positioned → expand to the incoming max.
    PuiConstraints loose = { 0.0f, c.max_width, 0.0f, c.max_height };
    float big_w = 0.0f;
    float big_h = 0.0f;
    int non_positioned = 0;
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        if (ch->kind == PUI_WIDGET_POSITIONED)
            continue;
        PuiSize s = pui_layout(ch, loose);
        non_positioned++;
        if (s.width > big_w)
            big_w = s.width;
        if (s.height > big_h)
            big_h = s.height;
    }
    if (non_positioned == 0) {
        big_w = (c.max_width < PUI_INFINITY) ? c.max_width : 0.0f;
        big_h = (c.max_height < PUI_INFINITY) ? c.max_height : 0.0f;
    }
    PuiSize own = pui_constraints_constrain(c, (PuiSize){ big_w, big_h });
    widget->size = own;

    // Pass 2: place everything now that the Stack's size is known.
    for (int i = 0; i < n; i++) {
        PuiWidget* ch = children[i];
        if (ch->kind != PUI_WIDGET_POSITIONED) {
            ch->rel_x = (own.width - ch->size.width) * al.x;
            ch->rel_y = (own.height - ch->size.height) * al.y;
            continue;
        }
        float l = ch->as.positioned.left;
        float t = ch->as.positioned.top;
        float r = ch->as.positioned.right;
        float b = ch->as.positioned.bottom;
        PuiConstraints pc = { 0.0f, own.width, 0.0f, own.height };
        if (l >= 0.0f && r >= 0.0f) {
            float tw = own.width - l - r;
            if (tw < 0.0f)
                tw = 0.0f;
            pc.min_width = tw;
            pc.max_width = tw;
        }
        if (t >= 0.0f && b >= 0.0f) {
            float th = own.height - t - b;
            if (th < 0.0f)
                th = 0.0f;
            pc.min_height = th;
            pc.max_height = th;
        }
        PuiSize s = pui_layout(ch, pc);
        ch->rel_x = (l >= 0.0f) ? l
            : (r >= 0.0f) ? own.width - r - s.width
                          : (own.width - s.width) * al.x;
        ch->rel_y = (t >= 0.0f) ? t
            : (b >= 0.0f) ? own.height - b - s.height
                          : (own.height - s.height) * al.y;
    }
}

PuiSize pui_layout(PuiWidget* widget, PuiConstraints constraints)
{
    switch (widget->kind) {
    case PUI_WIDGET_SIZED_BOX: {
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
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, inner);
        else
            widget->size = (PuiSize){ inner.min_width, inner.min_height };
        break;
    }
    case PUI_WIDGET_COLORED_BOX: {
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_PADDING: {
        PuiEdgeInsets in = widget->as.padding.insets;
        float h = in.left + in.right;
        float v = in.top + in.bottom;
        if (widget->child != NULL) {
            // Deflate: the child lays out in the space left over after the
            // insets (never negative, and min stays <= max).
            PuiConstraints inner;
            inner.max_width = constraints.max_width - h;
            if (inner.max_width < 0.0f)
                inner.max_width = 0.0f;
            inner.max_height = constraints.max_height - v;
            if (inner.max_height < 0.0f)
                inner.max_height = 0.0f;
            inner.min_width = pui_clampf(constraints.min_width - h, 0.0f, inner.max_width);
            inner.min_height = pui_clampf(constraints.min_height - v, 0.0f, inner.max_height);
            PuiSize child_size = pui_layout(widget->child, inner);
            widget->child->rel_x = in.left;
            widget->child->rel_y = in.top;
            widget->size = pui_constraints_constrain(constraints,
                (PuiSize){ child_size.width + h, child_size.height + v });
        } else {
            widget->size = pui_constraints_constrain(constraints, (PuiSize){ h, v });
        }
        break;
    }
    case PUI_WIDGET_FRACTIONALLY_SIZED_BOX: {
        float wf = widget->as.fractionally_sized_box.width_factor;
        float hf = widget->as.fractionally_sized_box.height_factor;
        if (widget->child != NULL) {
            // Each set factor becomes a tight constraint of
            // factor * available extent; an unset axis passes through.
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
        break;
    }
    case PUI_WIDGET_FLEX:
        pui_layout_flex(widget, constraints);
        break;
    case PUI_WIDGET_WRAP:
        pui_layout_wrap(widget, constraints);
        break;
    case PUI_WIDGET_FLEXIBLE: {
        // Transparent wrapper: the enclosing flex already shaped the
        // constraints; outside a flex it just passes them through.
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_ALIGN: {
        float own_w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : 0.0f;
        float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : 0.0f;
        if (widget->child != NULL) {
            PuiConstraints loose = { 0.0f, constraints.max_width, 0.0f, constraints.max_height };
            PuiSize cs = pui_layout(widget->child, loose);
            // Shrink-wrap the child on unbounded axes.
            if (constraints.max_width >= PUI_INFINITY)
                own_w = cs.width;
            if (constraints.max_height >= PUI_INFINITY)
                own_h = cs.height;
            widget->size = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
            widget->child->rel_x = (widget->size.width - cs.width) * widget->as.align.alignment.x;
            widget->child->rel_y = (widget->size.height - cs.height) * widget->as.align.alignment.y;
        } else {
            widget->size = pui_constraints_constrain(constraints, (PuiSize){ own_w, own_h });
        }
        break;
    }
    case PUI_WIDGET_TEXT: {
        // A NULL font resolves to the nearest DefaultTextStyle ancestor
        // (stored back so paint sees the same font).
        if (widget->as.text.font == NULL)
            widget->as.text.font = pui_ambient_font;
        PuiSize s = { 0.0f, 0.0f };
        if (pui_pd != NULL && widget->as.text.text != NULL) {
            s.width = (float)pui_pd->graphics->getTextWidth(
                widget->as.text.font, widget->as.text.text, widget->as.text.len,
                kUTF8Encoding, 0);
            s.height = (float)pui_pd->graphics->getFontHeight(widget->as.text.font);
        }
        widget->size = pui_constraints_constrain(constraints, s);
        break;
    }
    case PUI_WIDGET_STACK:
        pui_layout_stack(widget, constraints);
        break;
    case PUI_WIDGET_POSITIONED: {
        // Transparent wrapper: the enclosing Stack shaped the constraints
        // and will assign this widget's offset.
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_CONSTRAINED_BOX: {
        // Flutter's enforce: clamp the extra constraints into the incoming
        // range, so the parent always wins a conflict.
        PuiConstraints ex = widget->as.constrained_box.extra;
        PuiConstraints inner = {
            pui_clampf(ex.min_width, constraints.min_width, constraints.max_width),
            pui_clampf(ex.max_width, constraints.min_width, constraints.max_width),
            pui_clampf(ex.min_height, constraints.min_height, constraints.max_height),
            pui_clampf(ex.max_height, constraints.min_height, constraints.max_height),
        };
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, inner);
        else
            widget->size = (PuiSize){ inner.min_width, inner.min_height };
        break;
    }
    case PUI_WIDGET_DECORATED_BOX: {
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_LIST_VIEW: {
        // Items: tight cross axis (viewport extent), unbounded main axis.
        PuiWidget** children = widget->as.list_view.children;
        int n = widget->as.list_view.count;
        float spacing = widget->as.list_view.style.spacing;
        int vertical = (widget->as.list_view.style.axis == PUI_AXIS_VERTICAL);
        float max_cross = vertical ? constraints.max_width : constraints.max_height;
        PuiConstraints cc = vertical
            ? (PuiConstraints){ 0.0f, max_cross, 0.0f, PUI_INFINITY }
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
        break;
    }
    case PUI_WIDGET_GRID_VIEW: {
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
        float content = (rows > 0)
            ? (float)rows * cell_h + (float)(rows - 1) * st.main_spacing
            : 0.0f;
        widget->as.grid_view.content_main = content;
        float own_h = (constraints.max_height < PUI_INFINITY) ? constraints.max_height : content;
        widget->size = pui_constraints_constrain(constraints, (PuiSize){ vw, own_h });
        break;
    }
    case PUI_WIDGET_BUTTON:
    case PUI_WIDGET_CLIP_RECT: {
        // Size-transparent wrappers.
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_IMAGE: {
        PuiSize s = { 0.0f, 0.0f };
        if (pui_pd != NULL && widget->as.image.bitmap != NULL) {
            int bw = 0, bh = 0, rowbytes = 0;
            pui_pd->graphics->getBitmapData(widget->as.image.bitmap,
                &bw, &bh, &rowbytes, NULL, NULL);
            s.width = (float)bw;
            s.height = (float)bh;
        }
        widget->size = pui_constraints_constrain(constraints, s);
        break;
    }
    case PUI_WIDGET_DEFAULT_TEXT_STYLE: {
        LCDFont* saved = pui_ambient_font;
        pui_ambient_font = widget->as.default_text_style.font;
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        pui_ambient_font = saved;
        break;
    }
    case PUI_WIDGET_LAYOUT_BUILDER: {
        widget->child = (widget->as.layout_builder.fn != NULL)
            ? widget->as.layout_builder.fn(widget->as.layout_builder.arena,
                  constraints, widget->as.layout_builder.userdata)
            : NULL;
        if (widget->child != NULL)
            widget->size = pui_layout(widget->child, constraints);
        else
            widget->size = (PuiSize){ constraints.min_width, constraints.min_height };
        break;
    }
    case PUI_WIDGET_ASPECT_RATIO: {
        float r = widget->as.aspect_ratio.ratio;
        float w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width
                                                         : constraints.min_width;
        float h = w / r;
        if (h > constraints.max_height) {
            h = constraints.max_height;
            w = h * r;
        }
        PuiSize s = pui_constraints_constrain(constraints, (PuiSize){ w, h });
        if (widget->child != NULL)
            pui_layout(widget->child, pui_constraints_tight(s.width, s.height));
        widget->size = s;
        break;
    }
    case PUI_WIDGET_INDEXED_STACK: {
        // Same sizing as Stack's non-positioned pass: loose children,
        // biggest wins, all placed by alignment (only `index` paints).
        PuiWidget** children = widget->as.indexed_stack.children;
        int n = widget->as.indexed_stack.count;
        PuiAlignment al = widget->as.indexed_stack.alignment;
        PuiConstraints loose = { 0.0f, constraints.max_width, 0.0f, constraints.max_height };
        float big_w = 0.0f;
        float big_h = 0.0f;
        for (int i = 0; i < n; i++) {
            PuiSize s = pui_layout(children[i], loose);
            if (s.width > big_w)
                big_w = s.width;
            if (s.height > big_h)
                big_h = s.height;
        }
        widget->size = pui_constraints_constrain(constraints, (PuiSize){ big_w, big_h });
        for (int i = 0; i < n; i++) {
            children[i]->rel_x = (widget->size.width - children[i]->size.width) * al.x;
            children[i]->rel_y = (widget->size.height - children[i]->size.height) * al.y;
        }
        break;
    }
    }
    return widget->size;
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

void pui_paint(const PuiWidget* widget, PlaydateAPI* pd, float x, float y)
{
    switch (widget->kind) {
    case PUI_WIDGET_COLORED_BOX:
        pd->graphics->fillRect(
            (int)x,
            (int)y,
            (int)(widget->size.width + 0.5f),
            (int)(widget->size.height + 0.5f),
            widget->as.colored_box.color);
        break;
    case PUI_WIDGET_FLEX:
        for (int i = 0; i < widget->as.flex.count; i++) {
            const PuiWidget* ch = widget->as.flex.children[i];
            pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
        }
        return;
    case PUI_WIDGET_WRAP:
        for (int i = 0; i < widget->as.wrap.count; i++) {
            const PuiWidget* ch = widget->as.wrap.children[i];
            pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
        }
        return;
    case PUI_WIDGET_TEXT:
        if (widget->as.text.text != NULL) {
            pd->graphics->setFont(widget->as.text.font);
            pd->graphics->drawText(widget->as.text.text, widget->as.text.len,
                kUTF8Encoding, (int)x, (int)y);
        }
        return;
    case PUI_WIDGET_STACK:
        for (int i = 0; i < widget->as.stack.count; i++) {
            const PuiWidget* ch = widget->as.stack.children[i];
            pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
        }
        return;
    case PUI_WIDGET_LIST_VIEW: {
        // Clip to the viewport, cull items entirely outside it, then draw
        // the scrollbar on top.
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
        pui_draw_scrollbar(pd, widget->as.list_view.style.axis, x, y,
            widget->size, widget->as.list_view.offset,
            widget->as.list_view.content_main,
            widget->as.list_view.style.scrollbar,
            widget->as.list_view.style.scrollbar_draw,
            widget->as.list_view.style.scrollbar_userdata);
        pui_pop_clip(pd);
        return;
    }
    case PUI_WIDGET_GRID_VIEW: {
        float h = widget->size.height;
        pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, h });
        for (int i = 0; i < widget->as.grid_view.count; i++) {
            const PuiWidget* ch = widget->as.grid_view.children[i];
            if (ch->rel_y + ch->size.height <= 0.0f || ch->rel_y >= h)
                continue;
            pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
        }
        pui_draw_scrollbar(pd, PUI_AXIS_VERTICAL, x, y,
            widget->size, widget->as.grid_view.offset,
            widget->as.grid_view.content_main,
            widget->as.grid_view.style.scrollbar,
            widget->as.grid_view.style.scrollbar_draw,
            widget->as.grid_view.style.scrollbar_userdata);
        pui_pop_clip(pd);
        return;
    }
    case PUI_WIDGET_BUTTON:
        if (widget->as.button.focused)
            pd->graphics->drawRoundRect((int)x, (int)y,
                (int)(widget->size.width + 0.5f), (int)(widget->size.height + 0.5f),
                3, 2, kColorBlack);
        break;
    case PUI_WIDGET_IMAGE:
        if (widget->as.image.bitmap != NULL) {
            int bw = 0, bh = 0, rowbytes = 0;
            pd->graphics->getBitmapData(widget->as.image.bitmap,
                &bw, &bh, &rowbytes, NULL, NULL);
            if ((int)(widget->size.width + 0.5f) == bw
                && (int)(widget->size.height + 0.5f) == bh)
                pd->graphics->drawBitmap(widget->as.image.bitmap,
                    (int)x, (int)y, kBitmapUnflipped);
            else if (bw > 0 && bh > 0)
                pd->graphics->drawScaledBitmap(widget->as.image.bitmap,
                    (int)x, (int)y,
                    widget->size.width / (float)bw,
                    widget->size.height / (float)bh);
        }
        return;
    case PUI_WIDGET_CLIP_RECT:
        pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
        if (widget->child != NULL)
            pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
        pui_pop_clip(pd);
        return;
    case PUI_WIDGET_INDEXED_STACK: {
        int idx = widget->as.indexed_stack.index;
        if (idx >= 0 && idx < widget->as.indexed_stack.count) {
            const PuiWidget* ch = widget->as.indexed_stack.children[idx];
            pui_paint(ch, pd, x + ch->rel_x, y + ch->rel_y);
        }
        return;
    }
    case PUI_WIDGET_DECORATED_BOX: {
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
            pd->graphics->drawRoundRect(ix, iy, iw, ih, radius,
                (int)(dec->border_width + 0.5f), dec->border_color);
        break;
    }
    default:
        break;
    }

    // Single-child widgets: the child's offset was assigned during layout
    // (zero for everything except Padding).
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
}

// ---------------------------------------------------------------------------
// Frame driver
// ---------------------------------------------------------------------------

void pui_render_frame(PuiWidget* root, PlaydateAPI* pd)
{
    pui_pd = pd;
    pui_clip_depth = 0;
    pd->graphics->clearClipRect();
    if (root == NULL)
        return; // arena exhausted mid-build, or empty tree: skip the frame
    pui_layout(root, pui_constraints_loose((float)LCD_COLUMNS, (float)LCD_ROWS));
    pui_paint(root, pd, 0.0f, 0.0f);
}
