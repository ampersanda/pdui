// Arena, constraints, clipping, widget allocation, layout and paint dispatch,
// and the frame.

#include "pdui_internal.h"

#include <stdarg.h>
#include <stdio.h>

PlaydateAPI* pdui_pd;

void pdui_init(PlaydateAPI* pd) {
    pdui_pd = pd;
    pdui_text_init(pd);
}

// ---------------------------------------------------------------------------
// Constraints
// ---------------------------------------------------------------------------

PduiConstraints pdui_constraints_tight(float width, float height) {
    return (PduiConstraints){ width, width, height, height };
}

PduiConstraints pdui_constraints_loose(float max_width, float max_height) {
    return (PduiConstraints){ 0.0f, max_width, 0.0f, max_height };
}

PduiSize pdui_constraints_constrain(PduiConstraints c, PduiSize size) {
    return (PduiSize){
        .width = pdui_clampf(size.width, c.min_width, c.max_width),
        .height = pdui_clampf(size.height, c.min_height, c.max_height),
    };
}

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------

#define PDUI_ARENA_ALIGN 8u

void pdui_arena_init(PduiArena* arena, void* buffer, size_t capacity) {
    arena->base = (uint8_t*)buffer;
    arena->capacity = capacity;
    arena->used = 0;
}

void pdui_arena_reset(PduiArena* arena) {
    arena->used = 0;
}

void* pdui_arena_alloc(PduiArena* arena, size_t size) {
    uintptr_t next = (uintptr_t)arena->base + arena->used;
    size_t offset = arena->used + (size_t)(-next & (PDUI_ARENA_ALIGN - 1)); // `base` may be odd

    if (offset > arena->capacity || size > arena->capacity - offset)
        return NULL;
    arena->used = offset + size;

    return arena->base + offset;
}

const char* pdui_arena_printf(PduiArena* arena, const char* fmt, ...) {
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

static PduiClip pdui_clip;

static void pdui_set_clip(PlaydateAPI* pd, PduiClip clip) {
    pdui_clip = clip;

    if (!clip.active) {
        pd->graphics->clearClipRect();
        return;
    }
    PduiPixels r
        = pdui_pixels(clip.rect.x, clip.rect.y, (PduiSize){ clip.rect.width, clip.rect.height });
    pd->graphics->setClipRect(r.x, r.y, r.width, r.height);
}

PduiClip pdui_push_clip(PlaydateAPI* pd, PduiRect r) {
    PduiClip previous = pdui_clip;

    if (previous.active) {
        PduiRect p = previous.rect;
        float x0 = fmaxf(r.x, p.x);
        float y0 = fmaxf(r.y, p.y);
        float x1 = fminf(r.x + r.width, p.x + p.width);
        float y1 = fminf(r.y + r.height, p.y + p.height);
        r = (PduiRect){ x0, y0, fmaxf(x1 - x0, 0.0f), fmaxf(y1 - y0, 0.0f) };
    }
    pdui_set_clip(pd, (PduiClip){ r, 1 });

    return previous;
}

void pdui_pop_clip(PlaydateAPI* pd, PduiClip previous) {
    pdui_set_clip(pd, previous);
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

PduiWidget* pdui_widget_alloc(PduiArena* arena, PduiWidgetKind kind, PduiWidget* child) {
    PduiWidget* w = (PduiWidget*)pdui_arena_alloc(arena, sizeof(PduiWidget));

    if (w == NULL)
        return NULL;
    // `as` is left to the caller. Clearing it too took 2 ms a frame for 500
    // widgets on the device, where RAM is slow.
    w->kind = kind;
    w->child = child;
    w->children = NULL;
    w->count = 0;
    w->size = (PduiSize){ 0.0f, 0.0f };
    w->rel_x = 0.0f;
    w->rel_y = 0.0f;

    return w;
}

PduiWidget* pdui_widget_alloc_multi(
    PduiArena* arena, PduiWidgetKind kind, PduiWidget* const* children, int count) {
    PduiWidget* w = pdui_widget_alloc(arena, kind, NULL);

    if (w == NULL)
        return NULL;
    int kept = 0;
    for (int i = 0; i < count; i++)
        kept += children[i] != NULL;

    if (kept == 0)
        return w;
    w->children = (PduiWidget**)pdui_arena_alloc(arena, (size_t)kept * sizeof(PduiWidget*));

    if (w->children == NULL)
        return NULL;
    for (int i = 0; i < count; i++) {
        if (children[i] != NULL)
            w->children[w->count++] = children[i];
    }

    return w;
}

static PduiChildren pdui_all_children(const PduiWidget* w) {
    if (w->child != NULL)
        return (PduiChildren){ &w->child, 1 };

    return (PduiChildren){ w->children, w->count };
}

PduiChildren pdui_reachable_children(const PduiWidget* w) {
    int index;

    switch (w->kind) {
    case PDUI_WIDGET_VISIBILITY:
        return (PduiChildren){ NULL, 0 };
    case PDUI_WIDGET_OVERLAY:
        if (w->as.overlay.dialog != NULL)
            return (PduiChildren){ &w->as.overlay.dialog, 1 };
        return pdui_all_children(w);
    case PDUI_WIDGET_INDEXED_STACK:
        index = w->as.stack.index;
        break;
    case PDUI_WIDGET_PAGE_VIEW:
        index = (int)pdui_clampf(
            w->as.page_view.position + 0.5f, 0.0f, (float)((w->count > 0) ? w->count - 1 : 0));
        break;
    default:
        return pdui_all_children(w);
    }

    if (index < 0 || index >= w->count)
        return (PduiChildren){ NULL, 0 };

    return (PduiChildren){ &w->children[index], 1 };
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pdui_layout_child_or_min(PduiWidget* w, PduiConstraints c) {
    w->size
        = (w->child != NULL) ? pdui_layout(w->child, c) : (PduiSize){ c.min_width, c.min_height };
}

PduiSize pdui_layout(PduiWidget* w, PduiConstraints c) {
    switch (w->kind) {
    case PDUI_WIDGET_ALIGN:
        pdui_layout_align(w, c);
        break;
    case PDUI_WIDGET_ASPECT_RATIO:
        pdui_layout_aspect_ratio(w, c);
        break;
    case PDUI_WIDGET_CONSTRAINED_BOX:
        pdui_layout_constrained_box(w, c);
        break;
    case PDUI_WIDGET_CUSTOM_PAINT:
        pdui_layout_custom_paint(w, c);
        break;
    case PDUI_WIDGET_DEFAULT_TEXT_STYLE:
        pdui_layout_default_text_style(w, c);
        break;
    case PDUI_WIDGET_FITTED_BOX:
        pdui_layout_fitted_box(w, c);
        break;
    case PDUI_WIDGET_FLEX:
        pdui_layout_flex(w, c);
        break;
    case PDUI_WIDGET_FRACTIONALLY_SIZED_BOX:
        pdui_layout_fractionally_sized_box(w, c);
        break;
    case PDUI_WIDGET_GRID_VIEW:
        pdui_layout_grid_view(w, c);
        break;
    case PDUI_WIDGET_IMAGE:
        pdui_layout_image(w, c);
        break;
    case PDUI_WIDGET_KEYBOARD:
        pdui_layout_keyboard(w, c);
        break;
    case PDUI_WIDGET_LAYOUT_BUILDER:
        pdui_layout_layout_builder(w, c);
        break;
    case PDUI_WIDGET_LIST_VIEW:
        pdui_layout_list_view(w, c);
        break;
    case PDUI_WIDGET_MARQUEE:
        pdui_layout_marquee(w, c);
        break;
    case PDUI_WIDGET_NINE_PATCH:
        pdui_layout_with_insets(w, c, w->as.nine_patch.slice);
        break;
    case PDUI_WIDGET_OPTION_SELECTOR:
        pdui_layout_option_selector(w, c);
        break;
    case PDUI_WIDGET_OVERLAY:
        pdui_layout_overlay(w, c);
        break;
    case PDUI_WIDGET_PADDING:
        pdui_layout_with_insets(w, c, w->as.padding.insets);
        break;
    case PDUI_WIDGET_PAGE_VIEW:
        pdui_layout_page_view(w, c);
        break;
    case PDUI_WIDGET_PROGRESS_BAR:
        pdui_layout_progress_bar(w, c);
        break;
    case PDUI_WIDGET_SECTION_VIEW:
        pdui_layout_section_view(w, c);
        break;
    case PDUI_WIDGET_SIZED_BOX:
        pdui_layout_sized_box(w, c);
        break;
    case PDUI_WIDGET_SLIDER:
        pdui_layout_slider(w, c);
        break;
    case PDUI_WIDGET_INDEXED_STACK:
    case PDUI_WIDGET_STACK:
        pdui_layout_stack(w, c);
        break;
    case PDUI_WIDGET_TEXT:
        pdui_layout_text(w, c);
        break;
    case PDUI_WIDGET_WRAP:
        pdui_layout_wrap(w, c);
        break;
    case PDUI_WIDGET_BUTTON:
    case PDUI_WIDGET_CLIP_RECT:
    case PDUI_WIDGET_COLORED_BOX:
    case PDUI_WIDGET_DECORATED_BOX:
    case PDUI_WIDGET_DRAW_MODE:
    case PDUI_WIDGET_FLEXIBLE:
    case PDUI_WIDGET_INVERT_BOX:
    case PDUI_WIDGET_OFFSET_BOX:
    case PDUI_WIDGET_POSITIONED:
    case PDUI_WIDGET_REPAINT_BOUNDARY:
    case PDUI_WIDGET_STENCIL:
    case PDUI_WIDGET_TILED_IMAGE:
    case PDUI_WIDGET_TRANSFORM:
    case PDUI_WIDGET_VISIBILITY:
        pdui_layout_child_or_min(w, c);
        break;
    }

    return w->size;
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

static void pdui_paint_list(PduiChildren children, PlaydateAPI* pd, float x, float y) {
    for (int i = 0; i < children.count; i++) {
        const PduiWidget* child = children.list[i];
        pdui_paint(child, pd, x + child->rel_x, y + child->rel_y);
    }
}

void pdui_paint_children(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    pdui_paint_list(pdui_all_children(w), pd, x, y);
}

void pdui_paint(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    switch (w->kind) {
    // Backgrounds, with the children painted on top below.
    case PDUI_WIDGET_BUTTON:
        pdui_paint_button(w, pd, x, y);
        break;
    case PDUI_WIDGET_COLORED_BOX:
        pdui_paint_colored_box(w, pd, x, y);
        break;
    case PDUI_WIDGET_DECORATED_BOX:
        pdui_paint_decorated_box(w, pd, x, y);
        break;
    case PDUI_WIDGET_NINE_PATCH:
        pdui_paint_nine_patch(w, pd, x, y);
        break;
    case PDUI_WIDGET_TILED_IMAGE:
        pdui_paint_tiled_image(w, pd, x, y);
        break;

    case PDUI_WIDGET_ALIGN:
    case PDUI_WIDGET_ASPECT_RATIO:
    case PDUI_WIDGET_CONSTRAINED_BOX:
    case PDUI_WIDGET_DEFAULT_TEXT_STYLE:
    case PDUI_WIDGET_FLEX:
    case PDUI_WIDGET_FLEXIBLE:
    case PDUI_WIDGET_FRACTIONALLY_SIZED_BOX:
    case PDUI_WIDGET_LAYOUT_BUILDER:
    case PDUI_WIDGET_PADDING:
    case PDUI_WIDGET_POSITIONED:
    case PDUI_WIDGET_SIZED_BOX:
    case PDUI_WIDGET_STACK:
    case PDUI_WIDGET_WRAP:
        break;

    // Kinds that control how, or whether, their children are painted.
    case PDUI_WIDGET_INDEXED_STACK:
    case PDUI_WIDGET_VISIBILITY:
        pdui_paint_list(pdui_reachable_children(w), pd, x, y);
        return;
    case PDUI_WIDGET_CLIP_RECT:
    case PDUI_WIDGET_FITTED_BOX:
        pdui_paint_clipped(w, pd, x, y);
        return;
    case PDUI_WIDGET_DRAW_MODE:
        pdui_paint_draw_mode(w, pd, x, y);
        return;
    case PDUI_WIDGET_INVERT_BOX:
        pdui_paint_invert_box(w, pd, x, y);
        return;
    case PDUI_WIDGET_OFFSET_BOX:
        pdui_paint_children(w, pd, x + w->as.offset_box.dx, y + w->as.offset_box.dy);
        return;
    case PDUI_WIDGET_OVERLAY:
        pdui_paint_overlay(w, pd, x, y);
        return;
    case PDUI_WIDGET_PAGE_VIEW:
        pdui_paint_viewport(w, pd, PDUI_AXIS_HORIZONTAL, x, y);
        return;
    case PDUI_WIDGET_REPAINT_BOUNDARY:
        pdui_paint_repaint_boundary(w, pd, x, y);
        return;
    case PDUI_WIDGET_GRID_VIEW:
    case PDUI_WIDGET_LIST_VIEW:
    case PDUI_WIDGET_SECTION_VIEW:
        pdui_paint_scrollable(w, pd, x, y);
        return;
    case PDUI_WIDGET_STENCIL:
        pdui_paint_stencil(w, pd, x, y);
        return;
    case PDUI_WIDGET_TRANSFORM:
        pdui_paint_transform(w, pd, x, y);
        return;

    // Leaves.
    case PDUI_WIDGET_CUSTOM_PAINT:
        pdui_paint_custom_paint(w, pd, x, y);
        return;
    case PDUI_WIDGET_IMAGE:
        pdui_paint_image(w, pd, x, y);
        return;
    case PDUI_WIDGET_KEYBOARD:
        pdui_paint_keyboard(w, pd, x, y);
        return;
    case PDUI_WIDGET_MARQUEE:
        pdui_paint_marquee(w, pd, x, y);
        return;
    case PDUI_WIDGET_OPTION_SELECTOR:
        pdui_paint_option_selector(w, pd, x, y);
        return;
    case PDUI_WIDGET_PROGRESS_BAR:
        pdui_paint_progress_bar(w, pd, x, y);
        return;
    case PDUI_WIDGET_SLIDER:
        pdui_paint_slider(w, pd, x, y);
        return;
    case PDUI_WIDGET_TEXT:
        pdui_paint_text(w, pd, x, y);
        return;
    }
    pdui_paint_children(w, pd, x, y);
}

LCDBitmap* pdui_paint_to_bitmap(
    const PduiWidget* w, PlaydateAPI* pd, LCDBitmap* stencil, int tile_stencil) {
    PduiPixels r = pdui_pixels(0.0f, 0.0f, w->size);

    if (r.width <= 0 || r.height <= 0)
        return NULL;
    LCDBitmap* bitmap = pd->graphics->newBitmap(r.width, r.height, kColorClear);

    if (bitmap == NULL)
        return NULL;
    // Screen clips do not apply inside, and popContext restores the SDK's own
    // clip rect.
    PduiClip saved = pdui_clip;
    pdui_clip = (PduiClip){ 0 };
    pd->graphics->pushContext(bitmap);

    if (stencil != NULL)
        pd->graphics->setStencilImage(stencil, tile_stencil);
    pdui_paint(w, pd, 0.0f, 0.0f);

    if (stencil != NULL)
        pd->graphics->setStencilImage(NULL, 0);
    pd->graphics->popContext();
    pdui_clip = saved;

    return bitmap;
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

void pdui_render_frame(PduiWidget* root, PlaydateAPI* pd) {
    pdui_pd = pd;
    pdui_set_clip(pd, (PduiClip){ 0 });

    if (root == NULL)
        return;
    pdui_layout(root, pdui_constraints_loose((float)LCD_COLUMNS, (float)LCD_ROWS));
    pdui_paint(root, pd, 0.0f, 0.0f);
}

LCDBitmap* pdui_render_to_bitmap(PduiWidget* root, PlaydateAPI* pd, int width, int height) {
    if (root == NULL || width <= 0 || height <= 0)
        return NULL;
    pdui_pd = pd;
    pdui_layout(root, pdui_constraints_tight((float)width, (float)height));

    return pdui_paint_to_bitmap(root, pd, NULL, 0);
}
