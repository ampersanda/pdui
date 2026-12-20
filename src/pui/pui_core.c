// Arena, constraints, clipping, widget allocation, layout and paint dispatch,
// and the frame.

#include "pui_internal.h"

#include <stdarg.h>
#include <stdio.h>

PlaydateAPI* pui_pd;

void pui_init(PlaydateAPI* pd) {
    pui_pd = pd;
}

// ---------------------------------------------------------------------------
// Constraints
// ---------------------------------------------------------------------------

PuiConstraints pui_constraints_tight(float width, float height) {
    return (PuiConstraints){ width, width, height, height };
}

PuiConstraints pui_constraints_loose(float max_width, float max_height) {
    return (PuiConstraints){ 0.0f, max_width, 0.0f, max_height };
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
    uintptr_t next = (uintptr_t)arena->base + arena->used;
    size_t offset = arena->used + (size_t)(-next & (PUI_ARENA_ALIGN - 1)); // `base` may be odd
    if (offset > arena->capacity || size > arena->capacity - offset)
        return NULL;
    arena->used = offset + size;
    return arena->base + offset;
}

const char* pui_arena_printf(PuiArena* arena, const char* fmt, ...) {
    size_t room = arena->capacity - arena->used;
    char* out = (char*)arena->base + arena->used;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(out, room, fmt, args);
    va_end(args);
    if (n < 0 || (size_t)n >= room)
        return "";
    arena->used += (size_t)n + 1;
    return out;
}

// ---------------------------------------------------------------------------
// Clipping
// ---------------------------------------------------------------------------

static PuiClip pui_clip;

static void pui_set_clip(PlaydateAPI* pd, PuiClip clip) {
    pui_clip = clip;
    if (!clip.active) {
        pd->graphics->clearClipRect();
        return;
    }
    PuiPixels r
        = pui_pixels(clip.rect.x, clip.rect.y, (PuiSize){ clip.rect.width, clip.rect.height });
    pd->graphics->setClipRect(r.x, r.y, r.width, r.height);
}

PuiClip pui_push_clip(PlaydateAPI* pd, PuiRect r) {
    PuiClip previous = pui_clip;
    if (previous.active) {
        PuiRect p = previous.rect;
        float x0 = fmaxf(r.x, p.x);
        float y0 = fmaxf(r.y, p.y);
        float x1 = fminf(r.x + r.width, p.x + p.width);
        float y1 = fminf(r.y + r.height, p.y + p.height);
        r = (PuiRect){ x0, y0, fmaxf(x1 - x0, 0.0f), fmaxf(y1 - y0, 0.0f) };
    }
    pui_set_clip(pd, (PuiClip){ r, 1 });
    return previous;
}

void pui_pop_clip(PlaydateAPI* pd, PuiClip previous) {
    pui_set_clip(pd, previous);
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

PuiWidget* pui_widget_alloc(PuiArena* arena, PuiWidgetKind kind, PuiWidget* child) {
    PuiWidget* w = (PuiWidget*)pui_arena_alloc(arena, sizeof(PuiWidget));
    if (w == NULL)
        return NULL;
    // `as` is left to the caller. Clearing it too took 2 ms a frame for 500
    // widgets on the device, where RAM is slow.
    w->kind = kind;
    w->child = child;
    w->children = NULL;
    w->count = 0;
    w->size = (PuiSize){ 0.0f, 0.0f };
    w->rel_x = 0.0f;
    w->rel_y = 0.0f;
    return w;
}

PuiWidget* pui_widget_alloc_multi(
    PuiArena* arena, PuiWidgetKind kind, PuiWidget* const* children, int count) {
    PuiWidget* w = pui_widget_alloc(arena, kind, NULL);
    if (w == NULL)
        return NULL;
    int kept = 0;
    for (int i = 0; i < count; i++)
        kept += children[i] != NULL;
    if (kept == 0)
        return w;
    w->children = (PuiWidget**)pui_arena_alloc(arena, (size_t)kept * sizeof(PuiWidget*));
    if (w->children == NULL)
        return NULL;
    for (int i = 0; i < count; i++) {
        if (children[i] != NULL)
            w->children[w->count++] = children[i];
    }
    return w;
}

static PuiChildren pui_all_children(const PuiWidget* w) {
    if (w->child != NULL)
        return (PuiChildren){ &w->child, 1 };
    return (PuiChildren){ w->children, w->count };
}

PuiChildren pui_reachable_children(const PuiWidget* w) {
    int index;
    switch (w->kind) {
    case PUI_WIDGET_VISIBILITY:
        return (PuiChildren){ NULL, 0 };
    case PUI_WIDGET_OVERLAY:
        if (w->as.overlay.dialog != NULL)
            return (PuiChildren){ &w->as.overlay.dialog, 1 };
        return pui_all_children(w);
    case PUI_WIDGET_INDEXED_STACK:
        index = w->as.stack.index;
        break;
    case PUI_WIDGET_PAGE_VIEW:
        index = (int)pui_clampf(
            w->as.page_view.position + 0.5f, 0.0f, (float)((w->count > 0) ? w->count - 1 : 0));
        break;
    default:
        return pui_all_children(w);
    }
    if (index < 0 || index >= w->count)
        return (PuiChildren){ NULL, 0 };
    return (PuiChildren){ &w->children[index], 1 };
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pui_layout_child_or_min(PuiWidget* w, PuiConstraints c) {
    w->size = (w->child != NULL) ? pui_layout(w->child, c) : (PuiSize){ c.min_width, c.min_height };
}

PuiSize pui_layout(PuiWidget* w, PuiConstraints c) {
    switch (w->kind) {
    case PUI_WIDGET_ALIGN:
        pui_layout_align(w, c);
        break;
    case PUI_WIDGET_ASPECT_RATIO:
        pui_layout_aspect_ratio(w, c);
        break;
    case PUI_WIDGET_CONSTRAINED_BOX:
        pui_layout_constrained_box(w, c);
        break;
    case PUI_WIDGET_CUSTOM_PAINT:
        pui_layout_custom_paint(w, c);
        break;
    case PUI_WIDGET_DEFAULT_TEXT_STYLE:
        pui_layout_default_text_style(w, c);
        break;
    case PUI_WIDGET_FITTED_BOX:
        pui_layout_fitted_box(w, c);
        break;
    case PUI_WIDGET_FLEX:
        pui_layout_flex(w, c);
        break;
    case PUI_WIDGET_FRACTIONALLY_SIZED_BOX:
        pui_layout_fractionally_sized_box(w, c);
        break;
    case PUI_WIDGET_GRID_VIEW:
        pui_layout_grid_view(w, c);
        break;
    case PUI_WIDGET_IMAGE:
        pui_layout_image(w, c);
        break;
    case PUI_WIDGET_KEYBOARD:
        pui_layout_keyboard(w, c);
        break;
    case PUI_WIDGET_LAYOUT_BUILDER:
        pui_layout_layout_builder(w, c);
        break;
    case PUI_WIDGET_LIST_VIEW:
        pui_layout_list_view(w, c);
        break;
    case PUI_WIDGET_MARQUEE:
        pui_layout_marquee(w, c);
        break;
    case PUI_WIDGET_NINE_PATCH:
        pui_layout_with_insets(w, c, w->as.nine_patch.slice);
        break;
    case PUI_WIDGET_OPTION_SELECTOR:
        pui_layout_option_selector(w, c);
        break;
    case PUI_WIDGET_OVERLAY:
        pui_layout_overlay(w, c);
        break;
    case PUI_WIDGET_PADDING:
        pui_layout_with_insets(w, c, w->as.padding.insets);
        break;
    case PUI_WIDGET_PAGE_VIEW:
        pui_layout_page_view(w, c);
        break;
    case PUI_WIDGET_PROGRESS_BAR:
        pui_layout_progress_bar(w, c);
        break;
    case PUI_WIDGET_SECTION_VIEW:
        pui_layout_section_view(w, c);
        break;
    case PUI_WIDGET_SIZED_BOX:
        pui_layout_sized_box(w, c);
        break;
    case PUI_WIDGET_SLIDER:
        pui_layout_slider(w, c);
        break;
    case PUI_WIDGET_INDEXED_STACK:
    case PUI_WIDGET_STACK:
        pui_layout_stack(w, c);
        break;
    case PUI_WIDGET_TEXT:
        pui_layout_text(w, c);
        break;
    case PUI_WIDGET_WRAP:
        pui_layout_wrap(w, c);
        break;
    case PUI_WIDGET_BUTTON:
    case PUI_WIDGET_CLIP_RECT:
    case PUI_WIDGET_COLORED_BOX:
    case PUI_WIDGET_DECORATED_BOX:
    case PUI_WIDGET_DRAW_MODE:
    case PUI_WIDGET_FLEXIBLE:
    case PUI_WIDGET_INVERT_BOX:
    case PUI_WIDGET_OFFSET_BOX:
    case PUI_WIDGET_POSITIONED:
    case PUI_WIDGET_REPAINT_BOUNDARY:
    case PUI_WIDGET_STENCIL:
    case PUI_WIDGET_TILED_IMAGE:
    case PUI_WIDGET_TRANSFORM:
    case PUI_WIDGET_VISIBILITY:
        pui_layout_child_or_min(w, c);
        break;
    }
    return w->size;
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

static void pui_paint_list(PuiChildren children, PlaydateAPI* pd, float x, float y) {
    for (int i = 0; i < children.count; i++) {
        const PuiWidget* child = children.list[i];
        pui_paint(child, pd, x + child->rel_x, y + child->rel_y);
    }
}

void pui_paint_children(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    pui_paint_list(pui_all_children(w), pd, x, y);
}

void pui_paint(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    switch (w->kind) {
    // Backgrounds, with the children painted on top below.
    case PUI_WIDGET_BUTTON:
        pui_paint_button(w, pd, x, y);
        break;
    case PUI_WIDGET_COLORED_BOX:
        pui_paint_colored_box(w, pd, x, y);
        break;
    case PUI_WIDGET_DECORATED_BOX:
        pui_paint_decorated_box(w, pd, x, y);
        break;
    case PUI_WIDGET_NINE_PATCH:
        pui_paint_nine_patch(w, pd, x, y);
        break;
    case PUI_WIDGET_TILED_IMAGE:
        pui_paint_tiled_image(w, pd, x, y);
        break;

    case PUI_WIDGET_ALIGN:
    case PUI_WIDGET_ASPECT_RATIO:
    case PUI_WIDGET_CONSTRAINED_BOX:
    case PUI_WIDGET_DEFAULT_TEXT_STYLE:
    case PUI_WIDGET_FLEX:
    case PUI_WIDGET_FLEXIBLE:
    case PUI_WIDGET_FRACTIONALLY_SIZED_BOX:
    case PUI_WIDGET_LAYOUT_BUILDER:
    case PUI_WIDGET_PADDING:
    case PUI_WIDGET_POSITIONED:
    case PUI_WIDGET_SIZED_BOX:
    case PUI_WIDGET_STACK:
    case PUI_WIDGET_WRAP:
        break;

    // Kinds that control how, or whether, their children are painted.
    case PUI_WIDGET_INDEXED_STACK:
    case PUI_WIDGET_VISIBILITY:
        pui_paint_list(pui_reachable_children(w), pd, x, y);
        return;
    case PUI_WIDGET_CLIP_RECT:
    case PUI_WIDGET_FITTED_BOX:
        pui_paint_clipped(w, pd, x, y);
        return;
    case PUI_WIDGET_DRAW_MODE:
        pui_paint_draw_mode(w, pd, x, y);
        return;
    case PUI_WIDGET_INVERT_BOX:
        pui_paint_invert_box(w, pd, x, y);
        return;
    case PUI_WIDGET_OFFSET_BOX:
        pui_paint_children(w, pd, x + w->as.offset_box.dx, y + w->as.offset_box.dy);
        return;
    case PUI_WIDGET_OVERLAY:
        pui_paint_overlay(w, pd, x, y);
        return;
    case PUI_WIDGET_PAGE_VIEW:
        pui_paint_viewport(w, pd, PUI_AXIS_HORIZONTAL, x, y);
        return;
    case PUI_WIDGET_REPAINT_BOUNDARY:
        pui_paint_repaint_boundary(w, pd, x, y);
        return;
    case PUI_WIDGET_GRID_VIEW:
    case PUI_WIDGET_LIST_VIEW:
    case PUI_WIDGET_SECTION_VIEW:
        pui_paint_scrollable(w, pd, x, y);
        return;
    case PUI_WIDGET_STENCIL:
        pui_paint_stencil(w, pd, x, y);
        return;
    case PUI_WIDGET_TRANSFORM:
        pui_paint_transform(w, pd, x, y);
        return;

    // Leaves.
    case PUI_WIDGET_CUSTOM_PAINT:
        pui_paint_custom_paint(w, pd, x, y);
        return;
    case PUI_WIDGET_IMAGE:
        pui_paint_image(w, pd, x, y);
        return;
    case PUI_WIDGET_KEYBOARD:
        pui_paint_keyboard(w, pd, x, y);
        return;
    case PUI_WIDGET_MARQUEE:
        pui_paint_marquee(w, pd, x, y);
        return;
    case PUI_WIDGET_OPTION_SELECTOR:
        pui_paint_option_selector(w, pd, x, y);
        return;
    case PUI_WIDGET_PROGRESS_BAR:
        pui_paint_progress_bar(w, pd, x, y);
        return;
    case PUI_WIDGET_SLIDER:
        pui_paint_slider(w, pd, x, y);
        return;
    case PUI_WIDGET_TEXT:
        pui_paint_text(w, pd, x, y);
        return;
    }
    pui_paint_children(w, pd, x, y);
}

LCDBitmap* pui_paint_to_bitmap(
    const PuiWidget* w, PlaydateAPI* pd, LCDBitmap* stencil, int tile_stencil) {
    PuiPixels r = pui_pixels(0.0f, 0.0f, w->size);
    if (r.width <= 0 || r.height <= 0)
        return NULL;
    LCDBitmap* bitmap = pd->graphics->newBitmap(r.width, r.height, kColorClear);
    if (bitmap == NULL)
        return NULL;
    // Screen clips do not apply inside, and popContext restores the SDK's own
    // clip rect.
    PuiClip saved = pui_clip;
    pui_clip = (PuiClip){ 0 };
    pd->graphics->pushContext(bitmap);
    if (stencil != NULL)
        pd->graphics->setStencilImage(stencil, tile_stencil);
    pui_paint(w, pd, 0.0f, 0.0f);
    if (stencil != NULL)
        pd->graphics->setStencilImage(NULL, 0);
    pd->graphics->popContext();
    pui_clip = saved;
    return bitmap;
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

void pui_render_frame(PuiWidget* root, PlaydateAPI* pd) {
    pui_pd = pd;
    pui_set_clip(pd, (PuiClip){ 0 });
    if (root == NULL)
        return;
    pui_layout(root, pui_constraints_loose((float)LCD_COLUMNS, (float)LCD_ROWS));
    pui_paint(root, pd, 0.0f, 0.0f);
}

LCDBitmap* pui_render_to_bitmap(PuiWidget* root, PlaydateAPI* pd, int width, int height) {
    if (root == NULL || width <= 0 || height <= 0)
        return NULL;
    pui_pd = pd;
    pui_layout(root, pui_constraints_tight((float)width, (float)height));
    return pui_paint_to_bitmap(root, pd, NULL, 0);
}
