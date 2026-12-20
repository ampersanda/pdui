// Core: arena, geometry, clip stack, widget allocation, and the
// layout/paint dispatchers. Per-widget logic lives in the pui_*.c modules.

#include "pui_internal.h"

#include <stdarg.h>
#include <stdio.h>

PlaydateAPI* pui_pd;
LCDFont* pui_ambient_font;

void pui_init(PlaydateAPI* pd) {
    pui_pd = pd;
}

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

PuiConstraints pui_constraints_tight(float width, float height) {
    return (PuiConstraints){
        .min_width = width,
        .max_width = width,
        .min_height = height,
        .max_height = height,
    };
}

PuiConstraints pui_constraints_loose(float max_width, float max_height) {
    return (PuiConstraints){
        .min_width = 0.0f,
        .max_width = max_width,
        .min_height = 0.0f,
        .max_height = max_height,
    };
}

PuiSize pui_constraints_constrain(PuiConstraints c, PuiSize size) {
    return (PuiSize){
        .width = pui_clampf(size.width, c.min_width, c.max_width),
        .height = pui_clampf(size.height, c.min_height, c.max_height),
    };
}

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------

#define PUI_ARENA_ALIGN 8u

void pui_arena_init(PuiArena* arena, void* buffer, size_t capacity) {
    arena->base = (uint8_t*)buffer;
    arena->capacity = capacity;
    arena->used = 0;
}

void pui_arena_reset(PuiArena* arena) {
    arena->used = 0;
}

void* pui_arena_alloc(PuiArena* arena, size_t size) {
    size_t offset = (arena->used + (PUI_ARENA_ALIGN - 1)) & ~(size_t)(PUI_ARENA_ALIGN - 1);
    if (size > arena->capacity - offset || offset > arena->capacity)
        return NULL;
    arena->used = offset + size;
    return arena->base + offset;
}

const char* pui_arena_printf(PuiArena* arena, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    char* out = (n >= 0) ? (char*)pui_arena_alloc(arena, (size_t)n + 1) : NULL;
    if (out == NULL)
        return "";
    va_start(args, fmt);
    vsnprintf(out, (size_t)n + 1, fmt, args);
    va_end(args);
    return out;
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

void pui_reset_clip(void) {
    pui_clip_depth = 0;
}

int pui_clip_stash(void) {
    int saved = pui_clip_depth;
    pui_clip_depth = 0;
    return saved;
}

void pui_clip_unstash(int saved) {
    pui_clip_depth = saved;
}

void pui_push_clip(PlaydateAPI* pd, PuiRect r) {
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
    pd->graphics->setClipRect((int)r.x, (int)r.y, (int)(r.width + 0.5f), (int)(r.height + 0.5f));
}

void pui_pop_clip(PlaydateAPI* pd) {
    if (pui_clip_depth > 0)
        pui_clip_depth--;
    if (pui_clip_depth > 0 && pui_clip_depth <= PUI_CLIP_MAX) {
        PuiRect r = pui_clip_stack[pui_clip_depth - 1];
        pd->graphics->setClipRect(
            (int)r.x, (int)r.y, (int)(r.width + 0.5f), (int)(r.height + 0.5f));
    } else {
        pd->graphics->clearClipRect();
    }
}

// ---------------------------------------------------------------------------
// Widget allocation
// ---------------------------------------------------------------------------

PuiWidget* pui_widget_alloc(PuiArena* arena, PuiWidgetKind kind, PuiWidget* child) {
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
int pui_copy_children(PuiArena* arena, PuiWidget* const* children, int count, PuiWidget*** out) {
    int kept = 0;
    for (int i = 0; i < count; i++) {
        if (children[i] != NULL)
            kept++;
    }
    *out = NULL;
    if (kept == 0)
        return 0;
    PuiWidget** copy = (PuiWidget**)pui_arena_alloc(arena, (size_t)kept * sizeof(PuiWidget*));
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

// Shared layout shape: size to the child, or to the smallest allowed size.
void pui_layout_child_or_min(PuiWidget* w, PuiConstraints c) {
    if (w->child != NULL)
        w->size = pui_layout(w->child, c);
    else
        w->size = (PuiSize){ c.min_width, c.min_height };
}

// ---------------------------------------------------------------------------
// Layout dispatch: constraints down, sizes up
// ---------------------------------------------------------------------------

PuiSize pui_layout(PuiWidget* widget, PuiConstraints constraints) {
    switch (widget->kind) {
    case PUI_WIDGET_SIZED_BOX:
        pui_layout_sized_box(widget, constraints);
        break;
    case PUI_WIDGET_PADDING:
        pui_layout_padding(widget, constraints);
        break;
    case PUI_WIDGET_FRACTIONALLY_SIZED_BOX:
        pui_layout_fractionally_sized_box(widget, constraints);
        break;
    case PUI_WIDGET_FLEX:
        pui_layout_flex(widget, constraints);
        break;
    case PUI_WIDGET_WRAP:
        pui_layout_wrap(widget, constraints);
        break;
    case PUI_WIDGET_ALIGN:
        pui_layout_align(widget, constraints);
        break;
    case PUI_WIDGET_TEXT:
        pui_layout_text(widget, constraints);
        break;
    case PUI_WIDGET_MARQUEE:
        pui_layout_marquee(widget, constraints);
        break;
    case PUI_WIDGET_STACK:
        pui_layout_stack(widget, constraints);
        break;
    case PUI_WIDGET_CONSTRAINED_BOX:
        pui_layout_constrained_box(widget, constraints);
        break;
    case PUI_WIDGET_LIST_VIEW:
        pui_layout_list_view(widget, constraints);
        break;
    case PUI_WIDGET_GRID_VIEW:
        pui_layout_grid_view(widget, constraints);
        break;
    case PUI_WIDGET_LIST_VIEW_BUILDER:
        pui_layout_list_view_builder(widget, constraints);
        break;
    case PUI_WIDGET_GRID_VIEW_BUILDER:
        pui_layout_grid_view_builder(widget, constraints);
        break;
    case PUI_WIDGET_IMAGE:
        pui_layout_image(widget, constraints);
        break;
    case PUI_WIDGET_DEFAULT_TEXT_STYLE:
        pui_layout_default_text_style(widget, constraints);
        break;
    case PUI_WIDGET_LAYOUT_BUILDER:
        pui_layout_run_layout_builder(widget, constraints);
        break;
    case PUI_WIDGET_ASPECT_RATIO:
        pui_layout_aspect_ratio(widget, constraints);
        break;
    case PUI_WIDGET_INDEXED_STACK:
        pui_layout_indexed_stack(widget, constraints);
        break;
    case PUI_WIDGET_NINE_PATCH:
        pui_layout_nine_patch(widget, constraints);
        break;
    case PUI_WIDGET_PAGE_VIEW:
        pui_layout_page_view(widget, constraints);
        break;
    case PUI_WIDGET_OVERLAY:
        pui_layout_overlay(widget, constraints);
        break;
    case PUI_WIDGET_FITTED_BOX:
        pui_layout_fitted_box(widget, constraints);
        break;
    case PUI_WIDGET_SLIDER:
        pui_layout_slider(widget, constraints);
        break;
    case PUI_WIDGET_PROGRESS_BAR:
        pui_layout_progress_bar(widget, constraints);
        break;
    case PUI_WIDGET_CUSTOM_PAINT:
        pui_layout_custom_paint(widget, constraints);
        break;
    case PUI_WIDGET_OPTION_SELECTOR:
        pui_layout_option_selector(widget, constraints);
        break;
    case PUI_WIDGET_KEYBOARD:
        pui_layout_keyboard(widget, constraints);
        break;
    case PUI_WIDGET_SINGLE_CHILD_SCROLL_VIEW:
        pui_layout_scroll_view(widget, constraints);
        break;
    case PUI_WIDGET_SECTION_VIEW:
        pui_layout_section_view(widget, constraints);
        break;
    case PUI_WIDGET_COLORED_BOX:
    case PUI_WIDGET_FLEXIBLE:
    case PUI_WIDGET_POSITIONED:
    case PUI_WIDGET_DECORATED_BOX:
    case PUI_WIDGET_BUTTON:
    case PUI_WIDGET_CLIP_RECT:
    case PUI_WIDGET_REPAINT_BOUNDARY:
    case PUI_WIDGET_INVERT_BOX:
    case PUI_WIDGET_VISIBILITY:
    case PUI_WIDGET_OFFSET_BOX:
    case PUI_WIDGET_TRANSFORM:
    case PUI_WIDGET_DRAW_MODE:
    case PUI_WIDGET_STENCIL:
    case PUI_WIDGET_TILED_IMAGE:
        // Size-transparent wrappers (and paint-only decorators).
        pui_layout_child_or_min(widget, constraints);
        break;
    }
    return widget->size;
}

// ---------------------------------------------------------------------------
// Paint dispatch
// ---------------------------------------------------------------------------

void pui_paint(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    switch (widget->kind) {
    // Kinds that draw something, then let the generic child paint below run.
    case PUI_WIDGET_COLORED_BOX:
        pui_paint_colored_box(widget, pd, x, y);
        break;
    case PUI_WIDGET_DECORATED_BOX:
        pui_paint_decorated_box(widget, pd, x, y);
        break;
    case PUI_WIDGET_BUTTON:
        pui_paint_button(widget, pd, x, y);
        break;
    case PUI_WIDGET_NINE_PATCH:
        pui_paint_nine_patch(widget, pd, x, y);
        break;
    case PUI_WIDGET_TILED_IMAGE:
        pui_paint_tiled_image(widget, pd, x, y);
        break;
    // Kinds that fully own their painting (children included).
    case PUI_WIDGET_TEXT:
        pui_paint_text(widget, pd, x, y);
        return;
    case PUI_WIDGET_MARQUEE:
        pui_paint_marquee(widget, pd, x, y);
        return;
    case PUI_WIDGET_IMAGE:
        pui_paint_image(widget, pd, x, y);
        return;
    case PUI_WIDGET_CLIP_RECT:
        pui_paint_clip_rect(widget, pd, x, y);
        return;
    case PUI_WIDGET_REPAINT_BOUNDARY:
        pui_paint_repaint_boundary(widget, pd, x, y);
        return;
    case PUI_WIDGET_INVERT_BOX:
        pui_paint_invert_box(widget, pd, x, y);
        return;
    case PUI_WIDGET_VISIBILITY:
        return; // hidden: laid out, never painted
    case PUI_WIDGET_FITTED_BOX:
        pui_paint_fitted_box(widget, pd, x, y);
        return;
    case PUI_WIDGET_SLIDER:
        pui_paint_slider(widget, pd, x, y);
        return;
    case PUI_WIDGET_PROGRESS_BAR:
        pui_paint_progress_bar(widget, pd, x, y);
        return;
    case PUI_WIDGET_CUSTOM_PAINT:
        pui_paint_custom_paint(widget, pd, x, y);
        return;
    case PUI_WIDGET_OPTION_SELECTOR:
        pui_paint_option_selector(widget, pd, x, y);
        return;
    case PUI_WIDGET_KEYBOARD:
        pui_paint_keyboard(widget, pd, x, y);
        return;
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
    case PUI_WIDGET_STACK:
        pui_paint_stack(widget, pd, x, y);
        return;
    case PUI_WIDGET_INDEXED_STACK:
        pui_paint_indexed_stack(widget, pd, x, y);
        return;
    case PUI_WIDGET_PAGE_VIEW:
        pui_paint_page_view(widget, pd, x, y);
        return;
    case PUI_WIDGET_OVERLAY:
        pui_paint_overlay(widget, pd, x, y);
        return;
    case PUI_WIDGET_LIST_VIEW:
        pui_paint_list_view(widget, pd, x, y);
        return;
    case PUI_WIDGET_GRID_VIEW:
        pui_paint_grid_view(widget, pd, x, y);
        return;
    case PUI_WIDGET_LIST_VIEW_BUILDER:
        pui_paint_list_view_builder(widget, pd, x, y);
        return;
    case PUI_WIDGET_GRID_VIEW_BUILDER:
        pui_paint_grid_view_builder(widget, pd, x, y);
        return;
    case PUI_WIDGET_OFFSET_BOX:
        pui_paint_offset_box(widget, pd, x, y);
        return;
    case PUI_WIDGET_TRANSFORM:
        pui_paint_transform(widget, pd, x, y);
        return;
    case PUI_WIDGET_SINGLE_CHILD_SCROLL_VIEW:
        pui_paint_scroll_view(widget, pd, x, y);
        return;
    case PUI_WIDGET_SECTION_VIEW:
        pui_paint_section_view(widget, pd, x, y);
        return;
    case PUI_WIDGET_DRAW_MODE:
        pui_paint_draw_mode(widget, pd, x, y);
        return;
    case PUI_WIDGET_STENCIL:
        pui_paint_stencil(widget, pd, x, y);
        return;
    default:
        break;
    }

    // Single-child widgets: the child's offset was assigned during layout
    // (zero for everything except Padding / NinePatch).
    if (widget->child != NULL)
        pui_paint(widget->child, pd, x + widget->child->rel_x, y + widget->child->rel_y);
}

// ---------------------------------------------------------------------------
// Frame driver
// ---------------------------------------------------------------------------

void pui_render_frame(PuiWidget* root, PlaydateAPI* pd) {
    pui_pd = pd;
    pui_reset_clip();
    pd->graphics->clearClipRect();
    if (root == NULL)
        return; // arena exhausted mid-build, or empty tree: skip the frame
    pui_layout(root, pui_constraints_loose((float)LCD_COLUMNS, (float)LCD_ROWS));
    pui_paint(root, pd, 0.0f, 0.0f);
}

LCDBitmap* pui_render_to_bitmap(PuiWidget* root, PlaydateAPI* pd, int width, int height) {
    if (root == NULL || width <= 0 || height <= 0)
        return NULL;
    pui_pd = pd;
    LCDBitmap* bitmap = pd->graphics->newBitmap(width, height, kColorClear);
    if (bitmap == NULL)
        return NULL;
    pui_layout(root, pui_constraints_tight((float)width, (float)height));
    int saved = pui_clip_stash(); // clips inside are bitmap-local
    pd->graphics->pushContext(bitmap);
    pui_paint(root, pd, 0.0f, 0.0f);
    pd->graphics->popContext();
    pui_clip_unstash(saved);
    return bitmap;
}
