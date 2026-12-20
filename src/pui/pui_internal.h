// Shared by the pui modules. Games include pui.h instead.

#ifndef PUI_INTERNAL_H
#define PUI_INTERNAL_H

#include "pui.h"

// ---------------------------------------------------------------------------
// Widget
//
// To add a kind: extend the enum and the union, then build. The layout and paint
// switches in pui_core.c have no `default`, so the compiler lists what is
// missing. Also look at pui_reachable_children if it hides children, and at
// pui_builds_in_layout if it builds them.
// ---------------------------------------------------------------------------

typedef enum {
    PUI_WIDGET_ALIGN,
    PUI_WIDGET_ASPECT_RATIO,
    PUI_WIDGET_BUTTON,
    PUI_WIDGET_CLIP_RECT,
    PUI_WIDGET_COLORED_BOX,
    PUI_WIDGET_CONSTRAINED_BOX,
    PUI_WIDGET_CUSTOM_PAINT,
    PUI_WIDGET_DECORATED_BOX,
    PUI_WIDGET_DEFAULT_TEXT_STYLE,
    PUI_WIDGET_DRAW_MODE,
    PUI_WIDGET_FITTED_BOX,
    PUI_WIDGET_FLEX,
    PUI_WIDGET_FLEXIBLE,
    PUI_WIDGET_FRACTIONALLY_SIZED_BOX,
    PUI_WIDGET_GRID_VIEW, // equal cells, eager or built on demand
    PUI_WIDGET_IMAGE,
    PUI_WIDGET_INDEXED_STACK,
    PUI_WIDGET_INVERT_BOX,
    PUI_WIDGET_KEYBOARD,
    PUI_WIDGET_LAYOUT_BUILDER,
    PUI_WIDGET_LIST_VIEW,
    PUI_WIDGET_MARQUEE,
    PUI_WIDGET_NINE_PATCH,
    PUI_WIDGET_OFFSET_BOX,
    PUI_WIDGET_OPTION_SELECTOR,
    PUI_WIDGET_OVERLAY,
    PUI_WIDGET_PADDING,
    PUI_WIDGET_PAGE_VIEW,
    PUI_WIDGET_POSITIONED,
    PUI_WIDGET_PROGRESS_BAR,
    PUI_WIDGET_REPAINT_BOUNDARY,
    PUI_WIDGET_SECTION_VIEW,
    PUI_WIDGET_SIZED_BOX,
    PUI_WIDGET_SLIDER,
    PUI_WIDGET_STACK,
    PUI_WIDGET_STENCIL,
    PUI_WIDGET_TEXT,
    PUI_WIDGET_TILED_IMAGE,
    PUI_WIDGET_TRANSFORM,
    PUI_WIDGET_VISIBILITY, // only exists while hidden
    PUI_WIDGET_WRAP,
} PuiWidgetKind;

typedef struct {
    const char* text;
    size_t len; // bytes
    LCDFont* font;
} PuiLabel;

typedef enum {
    PUI_TEXT_LINE,
    PUI_TEXT_WRAP,
    PUI_TEXT_ELLIPSIS,
} PuiTextMode;

typedef struct {
    const int* counts;
    int count;
    float header_extent;
    int pin_headers;
    PuiSectionItemBuilder item;
} PuiSections;

typedef struct {
    PuiAxis axis;
    float offset; // whole px, so content does not shift inside its row
    float content; // extent along the axis, set by layout
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;

    int item_count;
    float main_spacing;

    // Cells (GRID_VIEW and SECTION_VIEW).
    int lanes;
    float item_extent; // 0 = from aspect_ratio
    float aspect_ratio;
    float cross_spacing;

    // Set when children are built during layout, NULL otherwise.
    PuiArena* arena;
    PuiItemBuilder builder; // headers, in a SECTION_VIEW
    void* userdata;
    const PuiSections* sections;
} PuiScroll;

struct PuiWidget {
    PuiWidgetKind kind;
    PuiWidget* child; // single-child kinds
    PuiWidget** children; // multi-child kinds; has no NULL entries
    int count;
    PuiSize size; // set by layout
    float rel_x; // offset in the parent, set by the parent's layout
    float rel_y;
    union {
        struct {
            PuiAlignment alignment;
        } align;
        struct {
            float ratio;
        } aspect_ratio;
        struct {
            int focused;
            PuiOnPress on_press;
            void* userdata;
        } button;
        struct {
            LCDColor color;
        } colored_box;
        struct {
            PuiConstraints extra;
        } constrained_box;
        struct {
            PuiCustomPaintFn fn;
            void* userdata;
        } custom_paint;
        struct {
            PuiDecoration decoration;
        } decorated_box;
        struct {
            LCDFont* font;
        } default_text_style;
        struct {
            LCDBitmapDrawMode mode;
        } draw_mode;
        struct {
            PuiBoxFit fit;
        } fitted_box;
        struct {
            PuiAxis axis;
            PuiFlexStyle style;
        } flex;
        struct {
            int flex;
            int tight; // Expanded rather than Flexible
        } flexible;
        struct {
            float width_factor;
            float height_factor;
        } fractionally_sized_box;
        struct {
            LCDBitmap* bitmap;
            LCDBitmapFlip flip;
        } image;
        struct {
            const PuiKeyboardState* state;
            LCDFont* font;
        } keyboard;
        struct {
            PuiLayoutBuilderFn fn;
            void* userdata;
            PuiArena* arena;
        } layout_builder;
        struct {
            PuiLabel label;
            float shift;
        } marquee;
        struct {
            LCDBitmap* bitmap;
            PuiEdgeInsets slice;
        } nine_patch;
        struct {
            float dx;
            float dy;
        } offset_box;
        struct {
            PuiLabel label;
            int focused;
        } option_selector;
        struct {
            PuiWidget* dialog; // `child` is the body
            PuiAlignment alignment;
            LCDColor scrim;
            int has_scrim;
        } overlay;
        struct {
            PuiEdgeInsets insets;
        } padding;
        struct {
            float position;
        } page_view;
        struct {
            float left;
            float top;
            float right;
            float bottom;
        } positioned;
        struct {
            float value;
        } progress_bar;
        struct {
            PuiRepaintCache* cache;
            int version;
        } repaint_boundary;
        PuiScroll scroll; // LIST_VIEW, GRID_VIEW and SECTION_VIEW
        struct {
            float width;
            float height;
        } sized_box;
        struct {
            float value;
            int focused;
        } slider;
        struct {
            PuiAlignment alignment;
            int index; // INDEXED_STACK only
        } stack;
        struct {
            LCDBitmap* bitmap;
            int tile;
        } stencil;
        struct {
            PuiLabel label;
            PuiTextMode mode;
            PuiTextStyle style;
        } text;
        struct {
            LCDBitmap* bitmap;
        } tiled_image;
        struct {
            float angle;
            float scale_x;
            float scale_y;
        } transform;
        struct {
            float spacing;
            float run_spacing;
        } wrap;
    } as;
};

// ---------------------------------------------------------------------------
// Numbers and geometry
// ---------------------------------------------------------------------------

static inline float pui_clampf(float v, float lo, float hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// The whole of a bounded axis, or `fallback` on an unbounded one.
static inline float pui_fill(float max, float fallback) {
    return (max < PUI_INFINITY) ? max : fallback;
}

// Frame-rate-independent ease that snaps once within half a pixel.
static inline float pui_approach(float value, float target, float rate, float dt) {
    value += (target - value) * (1.0f - expf(-rate * ((dt > 0.0f) ? dt : 0.0f)));
    return (fabsf(target - value) < 0.5f) ? target : value;
}

// These swap width and height on the vertical axis, so layout code can treat
// width as the main extent and height as the cross one. Applying one twice
// gives the original back.
static inline PuiSize pui_swap_size(PuiAxis axis, PuiSize s) {
    return (axis == PUI_AXIS_HORIZONTAL) ? s : (PuiSize){ s.height, s.width };
}
static inline PuiConstraints pui_swap_constraints(PuiAxis axis, PuiConstraints c) {
    return (axis == PUI_AXIS_HORIZONTAL)
        ? c
        : (PuiConstraints){ c.min_height, c.max_height, c.min_width, c.max_width };
}

static inline void pui_place(PuiWidget* w, PuiAxis axis, float main, float cross) {
    w->rel_x = (axis == PUI_AXIS_HORIZONTAL) ? main : cross;
    w->rel_y = (axis == PUI_AXIS_HORIZONTAL) ? cross : main;
}

static inline void pui_place_aligned(PuiWidget* w, PuiSize box, PuiAlignment alignment) {
    w->rel_x = (box.width - w->size.width) * alignment.x;
    w->rel_y = (box.height - w->size.height) * alignment.y;
}

// Every edge rounds down, so boxes that touch in layout touch on screen. A cast
// would round up off the top left of the screen. The margin is for shares that
// add up to 399.9999.
static inline int pui_px(float position) {
    return (int)floorf(position + 0.01f);
}

typedef struct {
    int x;
    int y;
    int width;
    int height;
} PuiPixels;

static inline PuiPixels pui_pixels(float x, float y, PuiSize size) {
    int l = pui_px(x), t = pui_px(y);
    return (PuiPixels){ l, t, pui_px(x + size.width) - l, pui_px(y + size.height) - t };
}

// ---------------------------------------------------------------------------
// Core (pui_core.c)
// ---------------------------------------------------------------------------

extern PlaydateAPI* pui_pd; // NULL before pui_init

PuiWidget* pui_widget_alloc(PuiArena* arena, PuiWidgetKind kind, PuiWidget* child);

// Copies `children` into the arena without its NULL entries.
PuiWidget* pui_widget_alloc_multi(
    PuiArena* arena, PuiWidgetKind kind, PuiWidget* const* children, int count);

// The children that take focus and presses, and that an IndexedStack paints.
typedef struct {
    PuiWidget* const* list;
    int count;
} PuiChildren;
PuiChildren pui_reachable_children(const PuiWidget* w);

// Sizes to the child, or to the minimum without one.
void pui_layout_child_or_min(PuiWidget* w, PuiConstraints c);

void pui_paint_children(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// Paints a laid-out widget into a new transparent bitmap, through `stencil`
// unless it is NULL. Returns NULL when empty or out of memory.
LCDBitmap* pui_paint_to_bitmap(
    const PuiWidget* w, PlaydateAPI* pd, LCDBitmap* stencil, int tile_stencil);

// The Playdate has a single clip rect, so pushing intersects with the current
// one and returns it for pui_pop_clip.
typedef struct {
    PuiRect rect;
    int active;
} PuiClip;
PuiClip pui_push_clip(PlaydateAPI* pd, PuiRect r);
void pui_pop_clip(PlaydateAPI* pd, PuiClip previous);

// ---------------------------------------------------------------------------
// Text (pui_text.c)
//
// The SDK counts UTF-8 in codepoints and pui slices in bytes. These convert.
// ---------------------------------------------------------------------------

PuiLabel pui_label(const char* text, LCDFont* font);
static inline int pui_is_continuation(char byte) { // of a UTF-8 sequence
    return ((unsigned char)byte & 0xC0) == 0x80;
}

void pui_label_resolve_font(LCDFont** font); // NULL becomes the DefaultTextStyle
float pui_label_width(PlaydateAPI* pd, const PuiLabel* label);
void pui_draw_label_centered(PlaydateAPI* pd, const PuiLabel* label, PuiRect box);

// ---------------------------------------------------------------------------
// Layout and paint per kind
// ---------------------------------------------------------------------------

// pui_boxes.c
void pui_layout_with_insets(PuiWidget* w, PuiConstraints c, PuiEdgeInsets in);
void pui_layout_sized_box(PuiWidget* w, PuiConstraints c);
void pui_layout_fractionally_sized_box(PuiWidget* w, PuiConstraints c);
void pui_layout_constrained_box(PuiWidget* w, PuiConstraints c);
void pui_layout_aspect_ratio(PuiWidget* w, PuiConstraints c);
void pui_layout_fitted_box(PuiWidget* w, PuiConstraints c);
void pui_layout_layout_builder(PuiWidget* w, PuiConstraints c);
void pui_paint_colored_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_decorated_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_controls.c
void pui_paint_button(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_slider(PuiWidget* w, PuiConstraints c);
void pui_paint_slider(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_progress_bar(PuiWidget* w, PuiConstraints c);
void pui_paint_progress_bar(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_option_selector(PuiWidget* w, PuiConstraints c);
void pui_paint_option_selector(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_effects.c
void pui_layout_custom_paint(PuiWidget* w, PuiConstraints c);
void pui_paint_custom_paint(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_clipped(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_invert_box(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_draw_mode(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_stencil(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_transform(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_repaint_boundary(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_flex.c
void pui_layout_flex(PuiWidget* w, PuiConstraints c);
void pui_layout_wrap(PuiWidget* w, PuiConstraints c);

// pui_image.c
void pui_layout_image(PuiWidget* w, PuiConstraints c);
void pui_paint_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_tiled_image(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_paint_nine_patch(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_keyboard.c
void pui_layout_keyboard(PuiWidget* w, PuiConstraints c);
void pui_paint_keyboard(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_scroll.c
void pui_layout_list_view(PuiWidget* w, PuiConstraints c);
void pui_layout_grid_view(PuiWidget* w, PuiConstraints c);
void pui_layout_section_view(PuiWidget* w, PuiConstraints c);
void pui_paint_scrollable(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
// Clips to the widget and skips children outside it along `axis`.
void pui_paint_viewport(const PuiWidget* w, PlaydateAPI* pd, PuiAxis axis, float x, float y);

// pui_stack.c
void pui_layout_align(PuiWidget* w, PuiConstraints c);
void pui_layout_stack(PuiWidget* w, PuiConstraints c);
void pui_layout_page_view(PuiWidget* w, PuiConstraints c);
void pui_layout_overlay(PuiWidget* w, PuiConstraints c);
void pui_paint_overlay(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

// pui_text.c
void pui_layout_default_text_style(PuiWidget* w, PuiConstraints c);
void pui_layout_text(PuiWidget* w, PuiConstraints c);
void pui_paint_text(const PuiWidget* w, PlaydateAPI* pd, float x, float y);
void pui_layout_marquee(PuiWidget* w, PuiConstraints c);
void pui_paint_marquee(const PuiWidget* w, PlaydateAPI* pd, float x, float y);

#endif // PUI_INTERNAL_H
