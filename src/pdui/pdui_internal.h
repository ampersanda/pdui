// Shared by the pdui modules. Games include pdui.h instead.

#ifndef PDUI_INTERNAL_H
#define PDUI_INTERNAL_H

#include "pdui.h"

// ---------------------------------------------------------------------------
// Widget
//
// To add a kind: extend the enum and the union, then build. The layout and paint
// switches in pdui_core.c have no `default`, so the compiler lists what is
// missing. Also look at pdui_reachable_children if it hides children, and at
// pdui_builds_in_layout if it builds them.
// ---------------------------------------------------------------------------

typedef enum {
    PDUI_WIDGET_ALIGN,
    PDUI_WIDGET_ASPECT_RATIO,
    PDUI_WIDGET_BUTTON,
    PDUI_WIDGET_CLIP_RECT,
    PDUI_WIDGET_COLORED_BOX,
    PDUI_WIDGET_CONSTRAINED_BOX,
    PDUI_WIDGET_CUSTOM_PAINT,
    PDUI_WIDGET_DECORATED_BOX,
    PDUI_WIDGET_DEFAULT_TEXT_STYLE,
    PDUI_WIDGET_DRAW_MODE,
    PDUI_WIDGET_FITTED_BOX,
    PDUI_WIDGET_FLEX,
    PDUI_WIDGET_FLEXIBLE,
    PDUI_WIDGET_FRACTIONALLY_SIZED_BOX,
    PDUI_WIDGET_GRID_VIEW, // equal cells, eager or built on demand
    PDUI_WIDGET_IMAGE,
    PDUI_WIDGET_INDEXED_STACK,
    PDUI_WIDGET_INVERT_BOX,
    PDUI_WIDGET_KEYBOARD,
    PDUI_WIDGET_LAYOUT_BUILDER,
    PDUI_WIDGET_LIST_VIEW,
    PDUI_WIDGET_MARQUEE,
    PDUI_WIDGET_NINE_PATCH,
    PDUI_WIDGET_OFFSET_BOX,
    PDUI_WIDGET_OPTION_SELECTOR,
    PDUI_WIDGET_OVERLAY,
    PDUI_WIDGET_PADDING,
    PDUI_WIDGET_PAGE_VIEW,
    PDUI_WIDGET_POSITIONED,
    PDUI_WIDGET_PROGRESS_BAR,
    PDUI_WIDGET_REPAINT_BOUNDARY,
    PDUI_WIDGET_SECTION_VIEW,
    PDUI_WIDGET_SIZED_BOX,
    PDUI_WIDGET_SLIDER,
    PDUI_WIDGET_STACK,
    PDUI_WIDGET_STENCIL,
    PDUI_WIDGET_TEXT,
    PDUI_WIDGET_TILED_IMAGE,
    PDUI_WIDGET_TRANSFORM,
    PDUI_WIDGET_VISIBILITY, // only exists while hidden
    PDUI_WIDGET_WRAP,
} PduiWidgetKind;

typedef struct {
    const char* text;
    size_t len; // bytes
    LCDFont* font;
} PduiLabel;

typedef enum {
    PDUI_TEXT_LINE,
    PDUI_TEXT_WRAP,
    PDUI_TEXT_ELLIPSIS,
} PduiTextMode;

typedef struct {
    const int* counts;
    int count;
    float header_extent;
    int pin_headers;
    PduiSectionItemBuilder item;
} PduiSections;

typedef struct {
    PduiAxis axis;
    float offset; // whole px, so content does not shift inside its row
    float content; // extent along the axis, set by layout
    PduiScrollbarMode scrollbar;
    PduiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;

    int item_count;
    float main_spacing;

    // Cells (GRID_VIEW and SECTION_VIEW).
    int lanes;
    float item_extent; // 0 = from aspect_ratio
    float aspect_ratio;
    float cross_spacing;

    // Set when children are built during layout, NULL otherwise.
    PduiArena* arena;
    PduiItemBuilder builder; // headers, in a SECTION_VIEW
    void* userdata;
    const PduiSections* sections;
} PduiScroll;

struct PduiWidget {
    PduiWidgetKind kind;
    PduiWidget* child; // single-child kinds
    PduiWidget** children; // multi-child kinds; has no NULL entries
    int count;
    PduiSize size; // set by layout
    float rel_x; // offset in the parent, set by the parent's layout
    float rel_y;
    union {
        struct {
            PduiAlignment alignment;
        } align;
        struct {
            float ratio;
        } aspect_ratio;
        struct {
            int focused;
            PduiOnPress on_press;
            void* userdata;
        } button;
        struct {
            LCDColor color;
        } colored_box;
        struct {
            PduiConstraints extra;
        } constrained_box;
        struct {
            PduiCustomPaintFn fn;
            void* userdata;
        } custom_paint;
        struct {
            PduiDecoration decoration;
        } decorated_box;
        struct {
            LCDFont* font;
        } default_text_style;
        struct {
            LCDBitmapDrawMode mode;
        } draw_mode;
        struct {
            PduiBoxFit fit;
        } fitted_box;
        struct {
            PduiAxis axis;
            PduiFlexStyle style;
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
            const PduiKeyboardState* state;
            LCDFont* font;
        } keyboard;
        struct {
            PduiLayoutBuilderFn fn;
            void* userdata;
            PduiArena* arena;
        } layout_builder;
        struct {
            PduiLabel label;
            float shift;
        } marquee;
        struct {
            LCDBitmap* bitmap;
            PduiEdgeInsets slice;
        } nine_patch;
        struct {
            float dx;
            float dy;
        } offset_box;
        struct {
            PduiLabel label;
            int focused;
        } option_selector;
        struct {
            PduiWidget* dialog; // `child` is the body
            PduiAlignment alignment;
            LCDColor scrim;
            int has_scrim;
        } overlay;
        struct {
            PduiEdgeInsets insets;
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
            PduiRepaintCache* cache;
            int version;
        } repaint_boundary;
        PduiScroll scroll; // LIST_VIEW, GRID_VIEW and SECTION_VIEW
        struct {
            float width;
            float height;
        } sized_box;
        struct {
            float value;
            int focused;
        } slider;
        struct {
            PduiAlignment alignment;
            int index; // INDEXED_STACK only
        } stack;
        struct {
            LCDBitmap* bitmap;
            int tile;
        } stencil;
        struct {
            PduiLabel label;
            PduiTextMode mode;
            PduiTextStyle style;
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

static inline float pdui_clampf(float v, float lo, float hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// The whole of a bounded axis, or `fallback` on an unbounded one.
static inline float pdui_fill(float max, float fallback) {
    return (max < PDUI_INFINITY) ? max : fallback;
}

// Frame-rate-independent ease that snaps once within half a pixel.
static inline float pdui_approach(float value, float target, float rate, float dt) {
    value += (target - value) * (1.0f - expf(-rate * ((dt > 0.0f) ? dt : 0.0f)));
    return (fabsf(target - value) < 0.5f) ? target : value;
}

// These swap width and height on the vertical axis, so layout code can treat
// width as the main extent and height as the cross one. Applying one twice
// gives the original back.
static inline PduiSize pdui_swap_size(PduiAxis axis, PduiSize s) {
    return (axis == PDUI_AXIS_HORIZONTAL) ? s : (PduiSize){ s.height, s.width };
}
static inline PduiConstraints pdui_swap_constraints(PduiAxis axis, PduiConstraints c) {
    return (axis == PDUI_AXIS_HORIZONTAL)
        ? c
        : (PduiConstraints){ c.min_height, c.max_height, c.min_width, c.max_width };
}

static inline void pdui_place(PduiWidget* w, PduiAxis axis, float main, float cross) {
    w->rel_x = (axis == PDUI_AXIS_HORIZONTAL) ? main : cross;
    w->rel_y = (axis == PDUI_AXIS_HORIZONTAL) ? cross : main;
}

static inline void pdui_place_aligned(PduiWidget* w, PduiSize box, PduiAlignment alignment) {
    w->rel_x = (box.width - w->size.width) * alignment.x;
    w->rel_y = (box.height - w->size.height) * alignment.y;
}

// Every edge rounds down, so boxes that touch in layout touch on screen. A cast
// would round up off the top left of the screen. The margin is for shares that
// add up to 399.9999.
static inline int pdui_px(float position) {
    return (int)floorf(position + 0.01f);
}

typedef struct {
    int x;
    int y;
    int width;
    int height;
} PduiPixels;

static inline PduiPixels pdui_pixels(float x, float y, PduiSize size) {
    int l = pdui_px(x), t = pdui_px(y);
    return (PduiPixels){ l, t, pdui_px(x + size.width) - l, pdui_px(y + size.height) - t };
}

// ---------------------------------------------------------------------------
// Core (pdui_core.c)
// ---------------------------------------------------------------------------

extern PlaydateAPI* pdui_pd; // NULL before pdui_init

PduiWidget* pdui_widget_alloc(PduiArena* arena, PduiWidgetKind kind, PduiWidget* child);

// Copies `children` into the arena without its NULL entries.
PduiWidget* pdui_widget_alloc_multi(
    PduiArena* arena, PduiWidgetKind kind, PduiWidget* const* children, int count);

// The children that take focus and presses, and that an IndexedStack paints.
typedef struct {
    PduiWidget* const* list;
    int count;
} PduiChildren;
PduiChildren pdui_reachable_children(const PduiWidget* w);

// Sizes to the child, or to the minimum without one.
void pdui_layout_child_or_min(PduiWidget* w, PduiConstraints c);

void pdui_paint_children(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// Paints a laid-out widget into a new transparent bitmap, through `stencil`
// unless it is NULL. Returns NULL when empty or out of memory.
LCDBitmap* pdui_paint_to_bitmap(
    const PduiWidget* w, PlaydateAPI* pd, LCDBitmap* stencil, int tile_stencil);

// The Playdate has a single clip rect, so pushing intersects with the current
// one and returns it for pdui_pop_clip.
typedef struct {
    PduiRect rect;
    int active;
} PduiClip;
PduiClip pdui_push_clip(PlaydateAPI* pd, PduiRect r);
void pdui_pop_clip(PlaydateAPI* pd, PduiClip previous);

// ---------------------------------------------------------------------------
// Text (pdui_text.c)
//
// The SDK counts UTF-8 in codepoints and pdui slices in bytes. These convert.
// ---------------------------------------------------------------------------

PduiLabel pdui_label(const char* text, LCDFont* font);
static inline int pdui_is_continuation(char byte) { // of a UTF-8 sequence
    return ((unsigned char)byte & 0xC0) == 0x80;
}

void pdui_text_init(PlaydateAPI* pd); // from pdui_init
void pdui_label_resolve_font(LCDFont** font); // NULL becomes the DefaultTextStyle
float pdui_label_width(PlaydateAPI* pd, const PduiLabel* label);
void pdui_draw_label_centered(PlaydateAPI* pd, const PduiLabel* label, PduiRect box);

// ---------------------------------------------------------------------------
// Layout and paint per kind
// ---------------------------------------------------------------------------

// pdui_boxes.c
void pdui_layout_with_insets(PduiWidget* w, PduiConstraints c, PduiEdgeInsets in);
void pdui_layout_sized_box(PduiWidget* w, PduiConstraints c);
void pdui_layout_fractionally_sized_box(PduiWidget* w, PduiConstraints c);
void pdui_layout_constrained_box(PduiWidget* w, PduiConstraints c);
void pdui_layout_aspect_ratio(PduiWidget* w, PduiConstraints c);
void pdui_layout_fitted_box(PduiWidget* w, PduiConstraints c);
void pdui_layout_layout_builder(PduiWidget* w, PduiConstraints c);
void pdui_paint_colored_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_decorated_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_controls.c
void pdui_paint_button(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_layout_slider(PduiWidget* w, PduiConstraints c);
void pdui_paint_slider(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_layout_progress_bar(PduiWidget* w, PduiConstraints c);
void pdui_paint_progress_bar(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_layout_option_selector(PduiWidget* w, PduiConstraints c);
void pdui_paint_option_selector(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_effects.c
void pdui_layout_custom_paint(PduiWidget* w, PduiConstraints c);
void pdui_paint_custom_paint(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_clipped(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_invert_box(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_draw_mode(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_stencil(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_transform(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_repaint_boundary(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_flex.c
void pdui_layout_flex(PduiWidget* w, PduiConstraints c);
void pdui_layout_wrap(PduiWidget* w, PduiConstraints c);

// pdui_image.c
void pdui_layout_image(PduiWidget* w, PduiConstraints c);
void pdui_paint_image(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_tiled_image(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_paint_nine_patch(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_keyboard.c
void pdui_layout_keyboard(PduiWidget* w, PduiConstraints c);
void pdui_paint_keyboard(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_scroll.c
void pdui_layout_list_view(PduiWidget* w, PduiConstraints c);
void pdui_layout_grid_view(PduiWidget* w, PduiConstraints c);
void pdui_layout_section_view(PduiWidget* w, PduiConstraints c);
void pdui_paint_scrollable(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
// Clips to the widget and skips children outside it along `axis`.
void pdui_paint_viewport(const PduiWidget* w, PlaydateAPI* pd, PduiAxis axis, float x, float y);

// pdui_stack.c
void pdui_layout_align(PduiWidget* w, PduiConstraints c);
void pdui_layout_stack(PduiWidget* w, PduiConstraints c);
void pdui_layout_page_view(PduiWidget* w, PduiConstraints c);
void pdui_layout_overlay(PduiWidget* w, PduiConstraints c);
void pdui_paint_overlay(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

// pdui_text.c
void pdui_layout_default_text_style(PduiWidget* w, PduiConstraints c);
void pdui_layout_text(PduiWidget* w, PduiConstraints c);
void pdui_paint_text(const PduiWidget* w, PlaydateAPI* pd, float x, float y);
void pdui_layout_marquee(PduiWidget* w, PduiConstraints c);
void pdui_paint_marquee(const PduiWidget* w, PlaydateAPI* pd, float x, float y);

#endif // PDUI_INTERNAL_H
