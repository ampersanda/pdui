// Internal shared declarations for the pui widget modules. Not part of the
// public API — include pui.h instead.

#ifndef PUI_INTERNAL_H
#define PUI_INTERNAL_H

#include "pui.h"

// Playdate API access for layout-time work (Text measurement, bitmap
// sizing). Set by pui_init() / pui_render_frame(). Owned by pui_core.c.
extern PlaydateAPI* pui_pd;

// Ambient font pushed by DefaultTextStyle during layout (recursion-scoped:
// each DefaultTextStyle saves/restores around its child).
extern LCDFont* pui_ambient_font;

static inline float pui_clampf(float v, float lo, float hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// --- core services (pui_core.c) --------------------------------------------

// printf into the arena. Returns "" when the arena is exhausted.
const char* pui_arena_printf(PuiArena* arena, const char* fmt, ...)
    __attribute__((format(printf, 2, 3)));

PuiWidget* pui_widget_alloc(PuiArena* arena, PuiWidgetKind kind, PuiWidget* child);
int pui_copy_children(PuiArena* arena, PuiWidget* const* children, int count, PuiWidget*** out);

// Clip stack: pushes intersect with the current top (Playdate has a single
// clip rect); pops restore the previous one. Reset each pui_render_frame.
void pui_push_clip(PlaydateAPI* pd, PuiRect r);
void pui_pop_clip(PlaydateAPI* pd);
void pui_reset_clip(void);

// Save/restore the software clip depth around an offscreen render: inside a
// pushContext the stack's screen-space rects don't apply, so RepaintBoundary
// stashes the depth to 0 before painting its child and restores it after.
int pui_clip_stash(void);
void pui_clip_unstash(int saved);

// Shared layout shapes.
void pui_layout_child_or_min(PuiWidget* w, PuiConstraints c); // size = child | smallest
void pui_layout_with_insets(
    PuiWidget* w, PuiConstraints c, PuiEdgeInsets in); // Padding / NinePatch

// --- pui_boxes.c ------------------------------------------------------------

void pui_layout_sized_box(PuiWidget* w, PuiConstraints c);
void pui_layout_padding(PuiWidget* w, PuiConstraints c);
void pui_layout_fractionally_sized_box(PuiWidget* w, PuiConstraints c);
void pui_layout_constrained_box(PuiWidget* w, PuiConstraints c);
void pui_layout_image(PuiWidget* w, PuiConstraints c);
void pui_layout_default_text_style(PuiWidget* w, PuiConstraints c);
void pui_layout_run_layout_builder(PuiWidget* w, PuiConstraints c);
void pui_layout_aspect_ratio(PuiWidget* w, PuiConstraints c);
void pui_layout_nine_patch(PuiWidget* w, PuiConstraints c);
void pui_layout_fitted_box(PuiWidget* w, PuiConstraints c);
void pui_layout_progress_bar(PuiWidget* w, PuiConstraints c);
void pui_layout_custom_paint(PuiWidget* w, PuiConstraints c);
void pui_paint_custom_paint(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_offset_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_transform(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_draw_mode(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_stencil(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_tiled_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_colored_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_invert_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_fitted_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_progress_bar(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_decorated_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_clip_rect(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_nine_patch(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_repaint_boundary(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// --- pui_flex.c -------------------------------------------------------------

void pui_layout_flex(PuiWidget* w, PuiConstraints c);
void pui_layout_wrap(PuiWidget* w, PuiConstraints c);

// --- pui_text.c -------------------------------------------------------------

// The SDK counts UTF-8 text in codepoints; pui slices strings in bytes. These
// convert, so a slice never measures or draws past its end.
float pui_text_width(PlaydateAPI* pd, LCDFont* font, const char* text, size_t bytes, int tracking);
void pui_draw_text(PlaydateAPI* pd, const char* text, size_t bytes, float x, float y);
void pui_layout_text(PuiWidget* w, PuiConstraints c);
void pui_layout_marquee(PuiWidget* w, PuiConstraints c);
void pui_paint_text(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_marquee(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// --- pui_stack.c ------------------------------------------------------------

void pui_layout_align(PuiWidget* w, PuiConstraints c);
void pui_layout_stack(PuiWidget* w, PuiConstraints c);
void pui_layout_indexed_stack(PuiWidget* w, PuiConstraints c);
void pui_layout_page_view(PuiWidget* w, PuiConstraints c);
void pui_layout_overlay(PuiWidget* w, PuiConstraints c);
int pui_page_view_nearest(const PuiWidget* w);
void pui_paint_stack(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_indexed_stack(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_page_view(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_overlay(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// --- pui_scroll.c -----------------------------------------------------------

// Smallest offset change that reveals [item_start, item_end) in `viewport`.
float pui_reveal(float offset, float viewport, float item_start, float item_end, float max_scroll);
void pui_draw_scrollbar(PlaydateAPI* pd, PuiAxis axis, float x, float y, PuiSize size, float offset,
    float content, PuiScrollbarMode mode, PuiScrollbarDraw draw, void* userdata);
void pui_layout_list_view(PuiWidget* w, PuiConstraints c);
void pui_layout_grid_view(PuiWidget* w, PuiConstraints c);
void pui_layout_list_view_builder(PuiWidget* w, PuiConstraints c);
void pui_layout_grid_view_builder(PuiWidget* w, PuiConstraints c);
void pui_layout_scroll_view(PuiWidget* w, PuiConstraints c);
void pui_paint_list_view(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_grid_view(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_list_view_builder(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_grid_view_builder(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_scroll_view(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// One built header or item of a section view.
typedef struct PuiSectionNode {
    PuiWidget* widget;
    struct PuiSectionNode* next;
} PuiSectionNode;

struct PuiSectionView {
    PuiSectionViewStyle style;
    const int* counts;
    int section_count;
    float offset;
    float content_main;
    PuiItemBuilder header;
    PuiSectionItemBuilder item;
    void* userdata;
    PuiArena* arena;
    PuiSectionNode* visible; // paint order: the pinned header comes last
};

void pui_layout_section_view(PuiWidget* w, PuiConstraints c);
void pui_paint_section_view(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// --- pui_input.c ------------------------------------------------------------

void pui_paint_button(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_slider(PuiWidget* w, PuiConstraints c);
void pui_paint_slider(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_option_selector(PuiWidget* w, PuiConstraints c);
void pui_paint_option_selector(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// --- pui_keyboard.c ---------------------------------------------------------

void pui_layout_keyboard(PuiWidget* w, PuiConstraints c);
void pui_paint_keyboard(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

#endif // PUI_INTERNAL_H
