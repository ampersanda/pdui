// pui — Playdate UI toolkit.
//
// Flutter-style declarative UI in C for the Playdate.
//
// Concepts:
//   - Widgets are immutable descriptions, rebuilt every frame.
//   - Layout: constraints flow down, sizes flow up (Flutter's box protocol).
//   - All widgets are allocated from a bump arena that is reset each frame,
//     so building the tree costs a pointer increment per widget and there is
//     never a free().
//   - Dispatch is a switch on a kind tag (no vtables).
//
// Performance notes:
//   - Everything is single-precision float. The Playdate's Cortex-M7F has an
//     FPU for floats only; doubles are emulated in software. Keep the `f`
//     suffix on literals and never call double-returning libm functions.
//   - One layout pass + one paint pass per frame, both simple pre-order
//     recursions over a pointer-linked tree living in contiguous arena
//     memory.

#ifndef PUI_H
#define PUI_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "pd_api.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

// Sentinel for an unspecified SizedBox dimension (pass constraints through).
#define PUI_UNSET (-1.0f)

// Unbounded constraint extent (Row/Column give children an unbounded main
// axis, as in Flutter). Single-precision infinity.
#define PUI_INFINITY ((float)INFINITY)

typedef struct {
    float width;
    float height;
} PuiSize;

typedef struct {
    float x;
    float y;
    float width;
    float height;
} PuiRect;

// Box constraints, as in Flutter: a widget must pick a size where
// min_width <= width <= max_width and min_height <= height <= max_height.
typedef struct {
    float min_width;
    float max_width;
    float min_height;
    float max_height;
} PuiConstraints;

PuiConstraints pui_constraints_tight(float width, float height);
PuiConstraints pui_constraints_loose(float max_width, float max_height);
PuiSize pui_constraints_constrain(PuiConstraints c, PuiSize size);

static inline PuiConstraints pui_constraints(
    float min_width, float max_width, float min_height, float max_height) {
    return (PuiConstraints){ min_width, max_width, min_height, max_height };
}

typedef struct {
    float left;
    float top;
    float right;
    float bottom;
} PuiEdgeInsets;

static inline PuiEdgeInsets pui_edge_insets_all(float value) {
    return (PuiEdgeInsets){ value, value, value, value };
}

static inline PuiEdgeInsets pui_edge_insets_symmetric(float horizontal, float vertical) {
    return (PuiEdgeInsets){ horizontal, vertical, horizontal, vertical };
}

// Where a child sits inside the parent's extra space, as a fraction per
// axis: 0 = start (left/top), 0.5 = center, 1 = end (right/bottom).
// (Flutter's Alignment uses -1..1; 0..1 needs no remapping arithmetic.)
typedef struct {
    float x;
    float y;
} PuiAlignment;

#define PUI_ALIGNMENT_TOP_LEFT ((PuiAlignment){ 0.0f, 0.0f })
#define PUI_ALIGNMENT_TOP_CENTER ((PuiAlignment){ 0.5f, 0.0f })
#define PUI_ALIGNMENT_TOP_RIGHT ((PuiAlignment){ 1.0f, 0.0f })
#define PUI_ALIGNMENT_CENTER_LEFT ((PuiAlignment){ 0.0f, 0.5f })
#define PUI_ALIGNMENT_CENTER ((PuiAlignment){ 0.5f, 0.5f })
#define PUI_ALIGNMENT_CENTER_RIGHT ((PuiAlignment){ 1.0f, 0.5f })
#define PUI_ALIGNMENT_BOTTOM_LEFT ((PuiAlignment){ 0.0f, 1.0f })
#define PUI_ALIGNMENT_BOTTOM_CENTER ((PuiAlignment){ 0.5f, 1.0f })
#define PUI_ALIGNMENT_BOTTOM_RIGHT ((PuiAlignment){ 1.0f, 1.0f })

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------

typedef struct {
    uint8_t* base;
    size_t capacity;
    size_t used;
} PuiArena;

// Caller owns `buffer` (typically a static array); the arena never allocates.
void pui_arena_init(PuiArena* arena, void* buffer, size_t capacity);

// O(1): rewinds the bump pointer. Call once at the top of every frame.
void pui_arena_reset(PuiArena* arena);

// Returns 8-byte-aligned memory, or NULL when the arena is exhausted.
void* pui_arena_alloc(PuiArena* arena, size_t size);

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

typedef enum {
    PUI_WIDGET_SIZED_BOX,
    PUI_WIDGET_COLORED_BOX,
    PUI_WIDGET_PADDING,
    PUI_WIDGET_FRACTIONALLY_SIZED_BOX,
    PUI_WIDGET_FLEX, // Row and Column (see PuiAxis)
    PUI_WIDGET_WRAP,
    PUI_WIDGET_FLEXIBLE, // Expanded / Flexible, only meaningful inside a flex
    PUI_WIDGET_ALIGN, // Align / Center
    PUI_WIDGET_TEXT,
    PUI_WIDGET_STACK,
    PUI_WIDGET_POSITIONED, // only meaningful inside a Stack
    PUI_WIDGET_CONSTRAINED_BOX,
    PUI_WIDGET_DECORATED_BOX,
    PUI_WIDGET_LIST_VIEW,
    PUI_WIDGET_GRID_VIEW,
    PUI_WIDGET_BUTTON,
    PUI_WIDGET_IMAGE,
    PUI_WIDGET_DEFAULT_TEXT_STYLE,
    PUI_WIDGET_LAYOUT_BUILDER,
    PUI_WIDGET_CLIP_RECT,
    PUI_WIDGET_ASPECT_RATIO,
    PUI_WIDGET_INDEXED_STACK,
    PUI_WIDGET_LIST_VIEW_BUILDER,
    PUI_WIDGET_NINE_PATCH,
    PUI_WIDGET_PAGE_VIEW,
    PUI_WIDGET_OVERLAY,
    PUI_WIDGET_MARQUEE,
    PUI_WIDGET_REPAINT_BOUNDARY,
    PUI_WIDGET_INVERT_BOX,
    PUI_WIDGET_VISIBILITY, // only exists while hidden (see pui_visibility)
    PUI_WIDGET_FITTED_BOX,
    PUI_WIDGET_SLIDER,
    PUI_WIDGET_PROGRESS_BAR,
    PUI_WIDGET_CUSTOM_PAINT,
    PUI_WIDGET_OFFSET_BOX,
    PUI_WIDGET_GRID_VIEW_BUILDER,
    PUI_WIDGET_OPTION_SELECTOR,
    PUI_WIDGET_KEYBOARD,
    PUI_WIDGET_SINGLE_CHILD_SCROLL_VIEW,
    PUI_WIDGET_TRANSFORM,
    PUI_WIDGET_DRAW_MODE,
    PUI_WIDGET_STENCIL,
    PUI_WIDGET_TILED_IMAGE,
    PUI_WIDGET_SECTION_VIEW,
} PuiWidgetKind;

// CustomPaint callback: draw anything inside `bounds` (absolute screen px;
// painting is clipped to it). Runs during the paint pass, every frame.
typedef void (*PuiCustomPaintFn)(PlaydateAPI* pd, PuiRect bounds, void* userdata);

// How a FittedBox scales its child into the available space.
typedef enum {
    PUI_FIT_CONTAIN, // largest size that fits entirely (letterboxed)
    PUI_FIT_COVER, // smallest size that covers the box (overflow clipped)
    PUI_FIT_FILL, // stretch both axes to the box (ratio not preserved)
} PuiBoxFit;

// Caller-owned cache for a RepaintBoundary. Because the widget tree is
// rebuilt from the arena every frame, the cached bitmap cannot live in the
// tree — keep one of these in your own persistent state (like a scroll
// offset) and pass its address in each frame. Zero-initialize it; free it
// with pui_repaint_cache_free() when the owning screen goes away.
typedef struct {
    LCDBitmap* bitmap; // owned; (re)allocated by the RepaintBoundary
    int version; // version last rendered into `bitmap`
    int width; // size last rendered (px)
    int height;
} PuiRepaintCache;

// Caller-owned state for a pui_keyboard. The edited text lives in a caller
// buffer (`text`, NUL-terminated, `capacity` bytes including the NUL);
// `row`/`col` track the highlighted key and `shift` the sticky caps toggle.
// Initialize with pui_keyboard_init(); mutate only via pui_keyboard_handle().
typedef struct {
    char* text;
    size_t capacity;
    size_t len;
    int row; // highlighted key: 0-3 = character rows, 4 = shift/space/del/ok
    int col; // 0..9
    int shift; // sticky symbol layer: stays on until pressed again (Switch-style)
} PuiKeyboardState;

// What a d-pad/button frame did to the keyboard state.
typedef enum {
    PUI_KEYBOARD_IDLE, // nothing, or the highlight moved
    PUI_KEYBOARD_CHANGED, // text was edited (character typed or deleted)
    PUI_KEYBOARD_SUBMIT, // ok pressed: close the keyboard, text is final
} PuiKeyboardEvent;

// VERTICAL is deliberately 0 so a zero-initialized PuiListViewStyle scrolls
// vertically, matching Flutter's ListView default.
typedef enum {
    PUI_AXIS_VERTICAL,
    PUI_AXIS_HORIZONTAL,
} PuiAxis;

// How a scrollable shows its scrollbar. AUTO (the zero default) draws the
// built-in bar whenever the content overflows the viewport; HIDDEN never
// draws one.
typedef enum {
    PUI_SCROLLBAR_AUTO,
    PUI_SCROLLBAR_HIDDEN,
} PuiScrollbarMode;

// Custom scrollbar painter: `track` is the full gutter, `thumb` the filled
// part. Set on the style to replace the built-in bar.
typedef void (*PuiScrollbarDraw)(PlaydateAPI* pd, PuiRect track, PuiRect thumb, void* userdata);

// Zero-initialized == vertical, no spacing, auto scrollbar, built-in bar.
typedef struct {
    PuiAxis axis; // scroll direction; the cross axis is tight to the viewport
    float spacing;
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw; // NULL = built-in 4px bar at the trailing edge
    void* scrollbar_userdata;
} PuiListViewStyle;

// Zero-initialized == 1 column; set cross_count. aspect_ratio 0 means 1.
typedef struct {
    int cross_count; // lanes: columns when vertical, rows when horizontal
    float main_spacing; // gap between cells along the scroll direction
    float cross_spacing; // gap between lanes
    float aspect_ratio; // cell width / height
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
    PuiAxis axis; // scroll direction; horizontal fills top-to-bottom, then right
} PuiGridViewStyle;

typedef void (*PuiOnPress)(void* userdata);

typedef struct PuiWidget PuiWidget;

// Builds a subtree once the incoming constraints are known (LayoutBuilder).
// Runs during layout, every frame — keep it cheap. Returns NULL for "no
// child".
typedef PuiWidget* (*PuiLayoutBuilderFn)(
    PuiArena* arena, PuiConstraints constraints, void* userdata);

// Builds one item of a pui_list_view_builder. Called during layout for
// visible indices only. Returns NULL to skip the row.
typedef PuiWidget* (*PuiItemBuilder)(PuiArena* arena, int index, void* userdata);

// Box decoration: optional fill, optional border, optional rounded corners.
// `has_fill` exists because kColorBlack is 0 — a zero-initialized decoration
// draws nothing.
typedef struct {
    int has_fill;
    LCDColor fill;
    float border_width; // 0 = no border
    LCDColor border_color;
    float corner_radius; // 0 = square
} PuiDecoration;

// How leftover main-axis space is distributed (as in Flutter).
typedef enum {
    PUI_MAIN_AXIS_ALIGNMENT_START, // default
    PUI_MAIN_AXIS_ALIGNMENT_CENTER,
    PUI_MAIN_AXIS_ALIGNMENT_END,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY,
} PuiMainAxisAlignment;

// How children are placed on the cross axis. Note: the zero default is
// START, not CENTER as in Flutter, so a zero-initialized style is cheap and
// predictable.
typedef enum {
    PUI_CROSS_AXIS_ALIGNMENT_START, // default
    PUI_CROSS_AXIS_ALIGNMENT_CENTER,
    PUI_CROSS_AXIS_ALIGNMENT_END,
    PUI_CROSS_AXIS_ALIGNMENT_STRETCH, // children get a tight cross extent
} PuiCrossAxisAlignment;

typedef enum {
    PUI_MAIN_AXIS_SIZE_MAX, // fill the main axis when bounded (Flutter default)
    PUI_MAIN_AXIS_SIZE_MIN, // shrink-wrap the content
} PuiMainAxisSize;

// Zero-initialized == start/start/max with no spacing, so callers can write
// (PuiFlexStyle){ .spacing = 8.0f } and rely on the rest.
typedef struct {
    PuiMainAxisAlignment main_axis_alignment;
    PuiCrossAxisAlignment cross_axis_alignment;
    PuiMainAxisSize main_axis_size;
    float spacing; // gap between adjacent children on the main axis
} PuiFlexStyle;

struct PuiWidget {
    PuiWidgetKind kind;
    PuiWidget* child; // NULL when the widget has no child
    PuiSize size; // computed by pui_layout()
    float rel_x; // offset within the parent, assigned by the parent's layout
    float rel_y;
    union {
        struct {
            float width; // PUI_UNSET leaves the axis unconstrained
            float height; // PUI_UNSET leaves the axis unconstrained
        } sized_box;
        struct {
            LCDColor color;
        } colored_box;
        struct {
            PuiEdgeInsets insets;
        } padding;
        struct {
            float width_factor; // PUI_UNSET passes constraints through
            float height_factor; // PUI_UNSET passes constraints through
        } fractionally_sized_box;
        struct {
            PuiWidget** children; // arena-copied array, NULL entries dropped
            int count;
            PuiAxis axis;
            PuiFlexStyle style;
        } flex;
        struct {
            PuiWidget** children; // arena-copied array, NULL entries dropped
            int count;
            float spacing; // gap between items within a run
            float run_spacing; // gap between runs
        } wrap;
        struct {
            int flex; // share of leftover main-axis space (>= 1)
            int tight; // 1 = Expanded (fill the share), 0 = Flexible (up to it)
        } flexible;
        struct {
            PuiAlignment alignment;
        } align;
        struct {
            const char* text; // NOT copied; must outlive the frame
            size_t len;
            LCDFont* font;
            int wrap; // 0 = single line; 1 = word wrap; 2 = ellipsis (see pui_text_ellipsis)
            PDTextAlignment align;
            int tracking; // extra px between letters
            int leading; // extra px between lines
        } text;
        struct {
            const char* text; // NOT copied; must outlive the frame
            size_t len;
            LCDFont* font;
            float shift; // caller-advanced scroll phase in px
        } marquee;
        struct {
            PuiRepaintCache* cache; // caller-owned; survives the arena reset
            int version; // re-render when this changes
        } repaint_boundary;
        struct {
            PuiWidget** children; // arena-copied array, NULL entries dropped
            int count;
            PuiAlignment alignment; // placement of non-positioned children
        } stack;
        struct {
            float left; // PUI_UNSET = free on that side
            float top;
            float right;
            float bottom;
        } positioned;
        struct {
            PuiConstraints extra; // enforced within the incoming constraints
        } constrained_box;
        struct {
            PuiDecoration decoration;
        } decorated_box;
        struct {
            PuiWidget** children; // arena-copied array, NULL entries dropped
            int count;
            PuiListViewStyle style;
            float offset; // scroll position in px (0 = start)
            float content_main; // set by layout; see pui_list_view_max_scroll
        } list_view;
        struct {
            PuiWidget** children;
            int count;
            PuiGridViewStyle style;
            float offset;
            float content_main;
        } grid_view;
        struct {
            int focused; // draw the focus ring; pui_dispatch_press target
            PuiOnPress on_press; // fired by pui_dispatch_press on the A button
            void* userdata;
        } button;
        struct {
            LCDBitmap* bitmap; // not owned; sized via getBitmapData
            LCDBitmapFlip flip;
        } image;
        struct {
            LCDFont* font; // ambient font for descendant pui_text(…, NULL)
        } default_text_style;
        struct {
            PuiLayoutBuilderFn fn;
            void* userdata;
            PuiArena* arena; // the builder allocates from the same arena
        } layout_builder;
        struct {
            float ratio; // width / height
        } aspect_ratio;
        struct {
            PuiWidget** children;
            int count;
            int index; // which child paints; all children are laid out
            PuiAlignment alignment;
        } indexed_stack;
        struct {
            PuiItemBuilder builder;
            void* userdata;
            PuiArena* arena; // items are built into the same arena
            PuiListViewStyle style;
            float item_extent; // fixed main-axis size per item
            int item_count;
            float offset;
            float content_main;
            PuiWidget** visible; // built during layout: only on-screen items
            int visible_count;
            int first_index; // item index of visible[0]
        } list_view_builder;
        struct {
            LCDBitmap* bitmap; // not owned
            PuiEdgeInsets slice; // fixed corner extents; child padded by these
        } nine_patch;
        struct {
            PuiWidget** children;
            int count;
            float position; // in pages; 1.25 = a quarter past page 1
        } page_view;
        struct {
            PuiWidget* dialog; // NULL = overlay inactive (body only)
            PuiAlignment alignment;
            LCDColor scrim;
            int has_scrim;
        } overlay;
        struct {
            PuiBoxFit fit;
        } fitted_box;
        struct {
            float value; // 0..1
            int focused; // draws the thumb filled (caller-managed focus)
        } slider;
        struct {
            float value; // 0..1
        } progress_bar;
        struct {
            PuiCustomPaintFn fn;
            void* userdata;
        } custom_paint;
        struct {
            float dx; // paint-time translation in px; layout is unaffected
            float dy;
        } offset_box;
        struct {
            PuiItemBuilder builder;
            void* userdata;
            PuiArena* arena; // items are built into the same arena
            PuiGridViewStyle style;
            int item_count;
            float offset;
            float content_main;
            PuiWidget** visible; // built during layout: on-screen rows only
            int visible_count;
            int first_index; // item index of visible[0]
        } grid_view_builder;
        struct {
            const char* label; // NOT copied; must outlive the frame
            size_t len;
            LCDFont* font;
            int focused; // draws the focus ring (caller-managed, like Slider)
        } option_selector;
        struct {
            const PuiKeyboardState* state; // caller-owned; read at paint
            LCDFont* font;
        } keyboard;
        struct {
            PuiAxis axis; // scroll direction; cross axis is tight to the viewport
            float offset; // scroll position in px (0 = start)
            float content_main; // set by layout; see pui_scroll_view_max_scroll
        } scroll_view;
        struct {
            float angle; // degrees, clockwise, about the child's center
            float scale_x;
            float scale_y;
        } transform;
        struct {
            LCDBitmapDrawMode mode;
        } draw_mode;
        struct {
            LCDBitmap* bitmap; // not owned; white = visible, black = hidden
            int tile;
        } stencil;
        struct {
            LCDBitmap* bitmap; // not owned; repeated across the box
        } tiled_image;
        struct PuiSectionView* section_view; // arena-allocated config + layout results
    } as;
};

// Constructors return NULL when the arena is exhausted; constructors accept a
// NULL child, so an out-of-memory result propagates safely to the root.

// Forces its child to the given width/height (clamped by incoming
// constraints). Pass PUI_UNSET to leave an axis alone. Without a child it
// simply occupies the resulting size.
PuiWidget* pui_sized_box(PuiArena* arena, float width, float height, PuiWidget* child);

// Fills its own bounds with `color`, then paints its child on top. Sizes to
// its child, or to the smallest allowed size when it has no child.
PuiWidget* pui_colored_box(PuiArena* arena, LCDColor color, PuiWidget* child);

// Insets its child by `insets`: the child gets deflated constraints and is
// painted offset by (left, top); own size is the child's size plus the
// insets, clamped by the incoming constraints.
PuiWidget* pui_padding(PuiArena* arena, PuiEdgeInsets insets, PuiWidget* child);

// Shorthand for pui_padding with the same inset on all four sides.
PuiWidget* pui_padding_all(PuiArena* arena, float inset, PuiWidget* child);

// Sizes its child to a fraction of the available space: each set factor
// turns into a tight constraint of factor * max extent on that axis
// (PUI_UNSET passes the incoming constraints through). The widget itself
// still sizes to the incoming constraints applied to the child's size, so
// the child may be smaller than (or overflow) this widget, anchored at the
// top-left (wrap in pui_align to position it).
PuiWidget* pui_fractionally_sized_box(
    PuiArena* arena, float width_factor, float height_factor, PuiWidget* child);

// Expands a brace list of children into the (children, count) pair the
// multi-child constructors take:
//   pui_row(&arena, style, PUI_CHILDREN(a, b, c))
// The temporary array lives on the stack; constructors copy it into the
// arena. NULL entries (e.g. from an exhausted arena, or a conditional
// `flag ? w : NULL`) are dropped.
#define PUI_CHILDREN(...)                                                                          \
    ((PuiWidget* const[]){ __VA_ARGS__ }),                                                         \
        (int)(sizeof((PuiWidget* const[]){ __VA_ARGS__ }) / sizeof(PuiWidget*))

// Lays children out along `axis`; non-flex children get an unbounded main
// axis and a loose (or tight, for STRETCH) cross axis, as in Flutter.
// Children wrapped in pui_expanded/pui_flexible share the leftover main-axis
// space by their flex factor — that requires a bounded main axis; on an
// unbounded one they are laid out like ordinary children.
PuiWidget* pui_flex(
    PuiArena* arena, PuiAxis axis, PuiFlexStyle style, PuiWidget* const* children, int count);
PuiWidget* pui_row(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count);
PuiWidget* pui_column(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count);

// Marks a flex child as claiming `flex` shares of the leftover main-axis
// space. Expanded fills its share exactly; Flexible may be smaller (the
// share is only an upper bound). Outside a Row/Column both are transparent
// pass-throughs.
PuiWidget* pui_expanded(PuiArena* arena, int flex, PuiWidget* child);
PuiWidget* pui_flexible(PuiArena* arena, int flex, PuiWidget* child);

// Positions its child inside itself per `alignment`; the child gets loose
// constraints, and Align expands to the incoming max on bounded axes
// (shrink-wraps the child on unbounded ones).
PuiWidget* pui_align(PuiArena* arena, PuiAlignment alignment, PuiWidget* child);
PuiWidget* pui_center(PuiArena* arena, PuiWidget* child);

// Single line of text in `font`, sized via getTextWidth/getFontHeight (no
// wrapping). `text` is not copied — it must stay alive through pui_paint.
// Requires pui_init() (or a prior pui_render_frame) so measurement can reach
// the Playdate API.
PuiWidget* pui_text(PuiArena* arena, const char* text, LCDFont* font);

// Overlapping children painted in order (first = bottom). Non-positioned
// children get loose constraints and sit at `alignment`; the Stack sizes to
// the biggest non-positioned child (or expands to the incoming max when all
// children are positioned). pui_positioned children are placed by their
// edge offsets after the Stack's size is known.
PuiWidget* pui_stack(
    PuiArena* arena, PuiAlignment alignment, PuiWidget* const* children, int count);

// Pins a Stack child's edges: a set `left`/`right` (or `top`/`bottom`)
// becomes a distance from that Stack edge; PUI_UNSET leaves the side free.
// Both sides set on an axis → the child gets a tight extent between them;
// one or neither → the child keeps its own size (give it one via SizedBox)
// and free axes fall back to the Stack's alignment. Outside a Stack it's a
// transparent pass-through.
PuiWidget* pui_positioned(
    PuiArena* arena, float left, float top, float right, float bottom, PuiWidget* child);

// Positioned with all four edges at 0: stretches the child over the Stack.
PuiWidget* pui_positioned_fill(PuiArena* arena, PuiWidget* child);

// Applies `extra` constraints on top of the incoming ones (the incoming
// constraints win where they conflict, as in Flutter's enforce). Use
// PUI_INFINITY for an unbounded max.
PuiWidget* pui_constrained_box(PuiArena* arena, PuiConstraints extra, PuiWidget* child);

// Draws a PuiDecoration (fill, border, rounded corners) behind its child.
// Sizes exactly like ColoredBox: to the child, or to the smallest allowed
// size without one.
PuiWidget* pui_decorated_box(PuiArena* arena, PuiDecoration decoration, PuiWidget* child);

// Scrolling list along style.axis (vertical by default). Items get a tight
// cross axis and an unbounded main axis; the ListView fills the incoming max
// extent and shows the slice at `offset` (px from the start), clipping to
// its own bounds and skipping paint for off-screen items. A scrollbar is
// drawn at the trailing edge whenever the content overflows (see
// PuiScrollbarMode / PuiScrollbarDraw on the style). Layout is still
// O(children) — build hundreds of items, not thousands.
//
// Scrolling is the caller's state (the tree is rebuilt every frame): keep a
// float, feed it back in each frame, and clamp it after layout with
// pui_list_view_max_scroll() — e.g.
//   scroll += pd->system->getCrankChange();
//   ... build tree, pui_render_frame(root, pd) ...
//   scroll = clamp(scroll, 0, pui_list_view_max_scroll(list));
// (the widget stays readable until the next arena reset).
//
// For up/down item selection, keep an int index as caller state, move it on
// d-pad presses, and after layout set
//   scroll = pui_list_view_reveal_offset(list, index);
// to nudge the offset just enough to bring that item fully into view.
PuiWidget* pui_list_view(
    PuiArena* arena, PuiListViewStyle style, float offset, PuiWidget* const* children, int count);

// Max useful scroll offset: content extent minus viewport extent (>= 0).
// Valid only after the enclosing tree was laid out this frame.
float pui_list_view_max_scroll(const PuiWidget* list_view);

// Smallest change to the current offset that makes children[index] fully
// visible (already clamped to [0, max_scroll]). Valid after layout.
float pui_list_view_reveal_offset(const PuiWidget* list_view, int index);

// Scrolling grid with style.cross_count fixed lanes. Vertical by default:
// cell width comes from the viewport, cell height from style.aspect_ratio.
// With style.axis horizontal the lanes are rows, cell height comes from the
// viewport, and items fill top-to-bottom before moving right. Same
// offset/scrollbar/culling model as pui_list_view.
PuiWidget* pui_grid_view(
    PuiArena* arena, PuiGridViewStyle style, float offset, PuiWidget* const* children, int count);
float pui_grid_view_max_scroll(const PuiWidget* grid_view);
float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index);

// The interaction base (Playdate has no touchscreen, so the GestureDetector
// analog is focus + the A button). Purely visual by itself: draws a 2px
// rounded focus ring around its child when `focused`. Wire behavior with
// pui_dispatch_press().
PuiWidget* pui_button(
    PuiArena* arena, int focused, PuiOnPress on_press, void* userdata, PuiWidget* child);

// Fires the focused button's on_press when `pushed` contains kButtonA.
// Call once per frame with the `pushed` mask from getButtonState(). Returns
// 1 if a callback fired. Walks the whole tree — call it on the built root
// (before or after pui_render_frame; the tree must still be alive).
int pui_dispatch_press(const PuiWidget* root, PDButtons pushed);

// Draws an LCDBitmap at its natural size (scaled with drawScaledBitmap when
// the constraints force a different size). The bitmap is not owned.
PuiWidget* pui_image(PuiArena* arena, LCDBitmap* bitmap);

// pui_image mirrored on either axis (Flutter's Transform.flip). Works at any
// size, scaled or not.
PuiWidget* pui_image_flipped(PuiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip);

// Repeats `bitmap` across the box, then paints its child on top (Flutter's
// DecorationImage with ImageRepeat.repeat). Sizes like ColoredBox. The
// bitmap is not owned.
PuiWidget* pui_tiled_image(PuiArena* arena, LCDBitmap* bitmap, PuiWidget* child);

// Paints its child with an LCDBitmapDrawMode (Flutter's ColorFiltered).
// Affects text and bitmaps, not filled shapes: kDrawModeFillWhite gives
// white text on a black panel. Restores the previous mode afterwards.
PuiWidget* pui_draw_mode(PuiArena* arena, LCDBitmapDrawMode mode, PuiWidget* child);

// Masks its child's painting (Flutter's ShaderMask): pixels show where
// `stencil` is white and vanish where it is black. The stencil is anchored
// at the child's top-left; with `tile` it repeats (its width must then be a
// multiple of 32). Layout is unaffected. The child is rendered through a
// temporary bitmap every frame, so keep masked subtrees small.
PuiWidget* pui_stencil(PuiArena* arena, LCDBitmap* stencil, int tile, PuiWidget* child);

// Sets the ambient font for descendant pui_text widgets constructed with a
// NULL font (resolved during layout).
PuiWidget* pui_default_text_style(PuiArena* arena, LCDFont* font, PuiWidget* child);

// Defers building its subtree until layout, when the incoming constraints
// are known. The builder runs every frame.
PuiWidget* pui_layout_builder(PuiArena* arena, PuiLayoutBuilderFn fn, void* userdata);

// Clips its child's painting to its own bounds. Clips nest correctly (a
// small internal clip stack intersects rectangles), but they are always
// rectangular — Playdate has no cheap rounded clip, so there is no ClipRRect
// (a DecoratedBox border visually rounds corners instead).
PuiWidget* pui_clip_rect(PuiArena* arena, PuiWidget* child);

// Sizes to the largest size within the constraints that has the given
// width/height ratio, then gives its child that size tightly.
PuiWidget* pui_aspect_ratio(PuiArena* arena, float ratio, PuiWidget* child);

// Lays out all children (loose constraints, sized to the biggest, placed by
// `alignment`) but paints only children[index]. Cheap page switcher.
PuiWidget* pui_indexed_stack(
    PuiArena* arena, int index, PuiAlignment alignment, PuiWidget* const* children, int count);

// Empty Expanded: eats `flex` shares of a Row/Column's leftover space.
PuiWidget* pui_spacer(PuiArena* arena, int flex);

// Caches its child's *painting* into an offscreen bitmap (like Flutter's
// RepaintBoundary, but version-gated). The child is still laid out every
// frame, but its paint calls only run when `version` differs from what the
// cache last rendered (or when the child's size changed) — otherwise the
// cached bitmap is blitted, turning a whole subtree into one drawBitmap.
// Bump `version` whenever the subtree's appearance changes.
//
// `cache` is caller-owned persistent state (see PuiRepaintCache): keep one
// per boundary in your own storage, zero-initialized, and pass its address
// each frame. The bitmap has a transparent background, so the cached layer
// composites correctly over whatever is behind it.
PuiWidget* pui_repaint_boundary(
    PuiArena* arena, PuiRepaintCache* cache, int version, PuiWidget* child);

// Releases a cache's bitmap (call when the owning screen is torn down). Safe
// on a zero-initialized or already-freed cache; leaves it reusable.
void pui_repaint_cache_free(PuiRepaintCache* cache, PlaydateAPI* pd);

// Multiline text: greedy word wrap against the incoming max width, explicit
// '\n' respected; a single word wider than the line is broken mid-word.
// Same contract as pui_text otherwise (string not copied,
// NULL font = DefaultTextStyle). Unbounded width degrades to one line.
PuiWidget* pui_paragraph(PuiArena* arena, const char* text, LCDFont* font);

// Text styling beyond the font. Zero-initialized == left-aligned with the
// font's own spacing.
typedef struct {
    PDTextAlignment align; // kAlignTextLeft / Center / Right
    int tracking; // extra px between letters (Flutter's letterSpacing)
    int leading; // extra px between lines (paragraphs only)
} PuiTextStyle;

// pui_text with a PuiTextStyle. Center/right alignment needs room to align
// in, so a non-left style fills the incoming max width when it is bounded.
PuiWidget* pui_text_styled(PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style);

// pui_paragraph with a PuiTextStyle: aligned multiline text. Same
// fill-the-width rule as pui_text_styled for center/right.
PuiWidget* pui_paragraph_styled(
    PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style);

// Auto-scrolling one-line text for labels wider than their box: fills the
// incoming width, clips, and loops the string horizontally offset by
// `shift` px (caller-advanced each frame, e.g. shift += 1.0f). Draws
// statically when the text already fits.
PuiWidget* pui_marquee(PuiArena* arena, const char* text, LCDFont* font, float shift);

// "Opacity" on a 1-bit screen: fills with an ordered-dither pattern.
// `level` 0.0 = white .. 1.0 = black (quantized to 17 steps). Sugar over
// pui_colored_box with a Bayer LCDPattern; sizes the same way.
PuiWidget* pui_dither_box(PuiArena* arena, float level, PuiWidget* child);

// Virtualized ListView: only the items intersecting the viewport are built
// (via `builder`) and laid out each frame, so item_count can be thousands.
// Requires a fixed per-item main-axis extent. Same style/offset/scrollbar
// model as pui_list_view.
PuiWidget* pui_list_view_builder(PuiArena* arena, PuiListViewStyle style, float item_extent,
    int item_count, float offset, PuiItemBuilder builder, void* userdata);
float pui_list_view_builder_max_scroll(const PuiWidget* lvb);
float pui_list_view_builder_reveal_offset(const PuiWidget* lvb, int index);

// Bitmap panel with fixed corners: `slice` marks the 9-patch borders in
// bitmap pixels — corners draw unscaled, edges stretch on one axis, the
// center stretches on both. The child is inset by `slice`, like Padding.
PuiWidget* pui_nine_patch(
    PuiArena* arena, LCDBitmap* bitmap, PuiEdgeInsets slice, PuiWidget* child);

// Checkbox / radio sugar: a Button wrapping [glyph, 6px gap, label]. State
// is caller-owned — pass `checked`/`selected` in, flip it in the callback.
PuiWidget* pui_checkbox(PuiArena* arena, int checked, int focused, PuiOnPress on_toggle,
    void* userdata, PuiWidget* label);
PuiWidget* pui_radio(PuiArena* arena, int selected, int focused, PuiOnPress on_select,
    void* userdata, PuiWidget* label);

// Horizontally sliding pages: each child gets the full viewport tightly and
// sits at (index - position) * width. Animate by easing `position` toward a
// target page each frame (caller state). Presses/focus go to the nearest
// page (round(position)).
PuiWidget* pui_page_view(PuiArena* arena, float position, PuiWidget* const* children, int count);

// Modal layer: paints `body`, then (when `dialog` is non-NULL) a scrim over
// it and the dialog at `alignment`. While the dialog is up it captures all
// presses and focus — body buttons are unreachable. `has_scrim` exists
// because kColorBlack is 0; pass a dither pattern LCDColor for a see-through
// scrim.
PuiWidget* pui_overlay(PuiArena* arena, PuiWidget* body, PuiWidget* dialog, PuiAlignment alignment,
    LCDColor scrim, int has_scrim);

// D-pad key-repeat helper (the Playdate keyboard feel): call once per frame
// per direction with "is the button currently down". Returns the number of
// steps to take this frame — 1 on the initial press, 0 during the hold
// delay (~350ms at 50fps), then 1 every few frames, accelerating after a
// second of holding. Keep one PuiRepeat (zero-initialized) per direction.
typedef struct {
    int frames; // internal hold counter
} PuiRepeat;

int pui_repeat_step(PuiRepeat* r, int held);

// Focus traversal: stamps `focused` on the index-th button (0-based) in
// visual order among the buttons reachable this frame — IndexedStack only
// walks the visible page, PageView the nearest page, Overlay the dialog
// when open. Returns the reachable button count (0 clears all focus). Call
// after building the tree, before pui_render_frame / pui_dispatch_press.
// Items inside pui_list_view_builder are not visited (they don't exist
// until layout) — set `focused` inside the item builder instead.
int pui_focus_apply(PuiWidget* root, int index);

// Horizontal flow layout: items are placed left-to-right and wrap into a new
// run when the next item would exceed the incoming max width. `spacing` is
// the gap within a run, `run_spacing` the gap between runs. Runs are
// top-left aligned.
PuiWidget* pui_wrap(
    PuiArena* arena, float spacing, float run_spacing, PuiWidget* const* children, int count);

// Spatial d-pad focus navigation: from the button at focus-order `index`
// (the same ordering pui_focus_apply uses), finds the geometrically nearest
// reachable button in the direction of `dir` (one of kButtonUp/Down/Left/
// Right) and returns its focus-order index — or `index` unchanged when
// nothing lies that way. Positions come from layout, so call it AFTER
// pui_render_frame (or pui_layout) while the tree is still alive, and feed
// the result to pui_focus_apply on the next frame:
//   if (pushed & (kButtonUp|kButtonDown|kButtonLeft|kButtonRight))
//       focus = pui_focus_move(root, focus, pushed);
// Reaches the same buttons as pui_focus_apply (visible IndexedStack page,
// nearest PageView page, Overlay dialog when open; ListView.builder items
// are not visited). Off-screen items in a scrolled ListView are still
// candidates — pair with pui_list_view_reveal_offset to bring them in.
int pui_focus_move(PuiWidget* root, int index, PDButtons dir);

// Paints its child, then inverts every pixel in its own bounds (fillRect
// with kColorXOR). The classic 1-bit selection highlight: wrap a list row in
// one when it is selected and the whole row flips black-for-white — no
// second set of "inverted" colors needed. Sizes like ColoredBox.
PuiWidget* pui_invert_box(PuiArena* arena, PuiWidget* child);

// Flutter's Visibility: when `visible` the child is returned as-is (zero
// overhead); when hidden with `maintain_size` the child is laid out (keeps
// its slot in a Row/Column) but not painted, and its buttons drop out of
// focus/press traversal; when hidden without `maintain_size` returns NULL
// (multi-child constructors drop NULL entries — the child is simply gone).
PuiWidget* pui_visibility(PuiArena* arena, int visible, int maintain_size, PuiWidget* child);

// Scales its child into the available space per PuiBoxFit: the child is
// measured unconstrained, then re-laid-out at the fitted size (centered;
// COVER overflow is clipped). Note this resizes the child rather than
// scaling its pixels — bitmaps (pui_image) scale, text reflows. The child
// is laid out twice per frame.
PuiWidget* pui_fitted_box(PuiArena* arena, PuiBoxFit fit, PuiWidget* child);

// Thin horizontal rule: fills the incoming width (use inside a Column),
// `thickness` px tall (<= 0 means 1). Sugar over
// FractionallySizedBox + SizedBox + ColoredBox.
PuiWidget* pui_divider(PuiArena* arena, float thickness);

// Vertical rule: fills the incoming height (use inside a Row).
PuiWidget* pui_vertical_divider(PuiArena* arena, float thickness);

// Value bar with a round thumb, `value` 0..1. Purely visual — state is
// caller-owned like Checkbox: keep a float, move it on crank/d-pad input,
// pass it back each frame. `focused` fills the thumb (the caller manages
// slider focus itself; pui_focus_apply only visits buttons). Fills the
// incoming width (120 px when unbounded), 16 px tall.
PuiWidget* pui_slider(PuiArena* arena, float value, int focused);

// Determinate progress bar, `value` 0..1: 1px rounded outline, black fill
// growing left to right. Fills the incoming width (120 px when unbounded),
// 8 px tall. Wrap in a SizedBox for other extents.
PuiWidget* pui_progress_bar(PuiArena* arena, float value);

// Flutter's CustomPaint: an escape hatch into raw Playdate drawing. Layout
// gives it a rect (fills the incoming max on bounded axes, min on unbounded
// — wrap in a SizedBox/Expanded to size it), then `fn` is called every
// frame with the absolute bounds, clipped to them. Draw with the full
// pd->graphics API inside — canvases, charts, 3D, particles.
PuiWidget* pui_custom_paint(PuiArena* arena, PuiCustomPaintFn fn, void* userdata);

// Single-line text that truncates with "..." when the incoming max width is
// too small (Flutter's TextOverflow.ellipsis). Sizes like pui_text, capped
// at the max width; the cut respects UTF-8 boundaries. Same string-not-
// copied contract as pui_text; NULL font = DefaultTextStyle.
PuiWidget* pui_text_ellipsis(PuiArena* arena, const char* text, LCDFont* font);

// Translates its child's *painting* by (dx, dy) px — layout, size, and
// hit/focus geometry are unaffected (Flutter's Transform.translate). Cheap
// per-frame animation lever: drive dx/dy from a PuiAnim for shakes and
// slide-ins. Painting is NOT clipped to the box, so the child may draw
// outside it (wrap in pui_clip_rect to contain it).
PuiWidget* pui_offset_box(PuiArena* arena, float dx, float dy, PuiWidget* child);

// Virtualized GridView: only the cells intersecting the viewport are built
// via `builder` and laid out, so item_count can be thousands. Cell size and
// style.axis work like pui_grid_view; same offset/scrollbar model.
// Items are not visited by pui_focus_apply/pui_focus_move — set `focused`
// inside the builder, as with pui_list_view_builder.
PuiWidget* pui_grid_view_builder(PuiArena* arena, PuiGridViewStyle style, int item_count,
    float offset, PuiItemBuilder builder, void* userdata);
float pui_grid_view_builder_max_scroll(const PuiWidget* gvb);
float pui_grid_view_builder_reveal_offset(const PuiWidget* gvb, int index);

// Style for pui_section_view. item_extent is required; the rest may be 0.
typedef struct {
    int cross_count; // columns per section (0 = 1, a plain list)
    float item_extent; // fixed row height
    float header_extent; // fixed header height; 0 = no headers
    float main_spacing; // gap between rows, and after a header or section
    float cross_spacing; // gap between columns
    int pin_headers; // current section's header sticks to the top
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
} PuiSectionViewStyle;

// Builds one item of a pui_section_view: row `index` of section `section`.
typedef PuiWidget* (*PuiSectionItemBuilder)(
    PuiArena* arena, int section, int index, void* userdata);

// Vertically scrolling list or grid split into sections with headers
// (Flutter's SliverMainAxisGroup + PinnedHeaderSliver). counts[s] is the
// item count of section s; the array must outlive the frame. Only visible
// headers and items are built. `header` receives the section number; give
// pinned headers an opaque background, since rows scroll under them.
// Focus works as in pui_list_view_builder: set `focused` in the builder.
PuiWidget* pui_section_view(PuiArena* arena, PuiSectionViewStyle style, const int* counts,
    int section_count, float offset, PuiItemBuilder header, PuiSectionItemBuilder item,
    void* userdata);
float pui_section_view_max_scroll(const PuiWidget* section_view);

// Smallest offset change that shows the given item, keeping it clear of a
// pinned header. The first row also reveals its section's header.
float pui_section_view_reveal_offset(const PuiWidget* section_view, int section, int index);

// Tab-selection callback: `index` is the pressed tab.
typedef void (*PuiOnSelect)(int index, void* userdata);

// Tab bar sugar: a Row of Buttons, one per label, with a 2px underline
// under the `active` tab. Pressing a tab (focus + A, via the normal
// pui_focus_apply / pui_dispatch_press flow) calls on_select(index,
// userdata) — flip your own active-index state there and pair it with an
// IndexedStack for the pages. `labels` must outlive the frame; count is
// capped at 8.
PuiWidget* pui_tab_bar(PuiArena* arena, const char* const* labels, int count, int active,
    PuiOnSelect on_select, void* userdata);

// Playdate's DropdownButton: a `< value >` settings row showing the current
// option. State is caller-owned like Slider: keep an index, step it on d-pad
// left/right while the row is focused (pui_option_selector_step wraps it),
// and pass the current label back each frame. `focused` draws the Button
// focus ring (caller-managed; pui_focus_apply only visits buttons). Fills
// the incoming width (label + arrows when unbounded), one line tall. The
// label is not copied and must outlive the frame; NULL font =
// DefaultTextStyle.
PuiWidget* pui_option_selector(PuiArena* arena, const char* label, int focused, LCDFont* font);

// Steps an option index by the d-pad presses in `pushed` (left = previous,
// right = next), wrapping at both ends. Returns the new index.
int pui_option_selector_step(int index, int count, PDButtons pushed);

// Switch-style on-screen keyboard — the Playdate C API has no system
// keyboard. A dark panel with four 10-key character rows (digits, qwerty)
// and a shift/space/del/ok row; the highlighted key is drawn inverted.
// Modal by design: while it is up, feed ALL input to pui_keyboard_handle
// and stop dispatching presses/focus yourself (run held d-pad buttons
// through pui_repeat_step for key repeat). Fills the incoming width (the
// full screen when unbounded), 120 px tall — pin it to the bottom of a
// Stack. The state must outlive the frame (it is read at paint).
PuiWidget* pui_keyboard(PuiArena* arena, const PuiKeyboardState* state, LCDFont* font);

// Points `state` at a caller-owned text buffer (`capacity` bytes including
// the NUL) and resets the highlight to the qwerty row. The buffer may be
// pre-filled with a NUL-terminated string — editing continues from its end.
void pui_keyboard_init(PuiKeyboardState* state, char* buffer, size_t capacity);

// Applies one frame of input: d-pad moves the highlight (columns wrap), A
// presses the highlighted key (ok returns SUBMIT), and B is backspace
// regardless of the highlight (Switch idiom). Shift is a sticky layer
// toggle, not just caps: letters go uppercase and the other keys show
// their symbol — digits become their US-layout punctuation (1 -> !, ...),
// `-` becomes `_`, and `, . ?` become `; : '` — the caps preview exactly
// what A will type.
// Returns what happened so the caller can react (refresh derived labels on
// CHANGED, close the keyboard on SUBMIT).
PuiKeyboardEvent pui_keyboard_handle(PuiKeyboardState* state, PDButtons pushed);

// Free-form scrollable (Flutter's SingleChildScrollView): the child gets an
// unbounded main axis and a tight cross axis, the viewport fills the
// incoming max extent, clips, and shows the slice at `offset` px. The
// built-in scrollbar appears on overflow. Same caller-state contract as
// ListView: keep a float, feed it back each frame, clamp after layout with
// pui_scroll_view_max_scroll() (PuiScrollSim works too). Use it to scroll a
// whole Column/form; for long same-shaped item lists prefer pui_list_view.
PuiWidget* pui_single_child_scroll_view(
    PuiArena* arena, PuiAxis axis, float offset, PuiWidget* child);

// Max useful scroll offset: content extent minus viewport extent (>= 0).
// Valid only after the enclosing tree was laid out this frame.
float pui_scroll_view_max_scroll(const PuiWidget* scroll_view);

// Rotates (degrees, clockwise) and scales its child's *painting* about the
// child's center; layout, size, and focus geometry are unaffected (Flutter's
// Transform.rotate / Transform.scale). Identity (0, 1, 1) paints through
// free; anything else renders the child into a temporary bitmap every frame
// and blits it with drawRotatedBitmap — keep transformed subtrees small.
// Painting is not clipped to the box (wrap in pui_clip_rect to contain it).
PuiWidget* pui_transform(
    PuiArena* arena, float angle, float scale_x, float scale_y, PuiWidget* child);

// Caller-owned state for pui_animated_box: the extents currently painted,
// eased toward the requested target each frame. Zero-initialize.
typedef struct {
    float width; // current animated extents (px)
    float height;
    int init; // first call snaps to the target instead of easing
} PuiAnimatedBoxState;

// Implicitly animated SizedBox (Flutter's AnimatedContainer, size only):
// pass the *target* extents each frame and the box eases toward them —
// change the target and it glides, no PuiAnim bookkeeping. `dt` is seconds
// since the last frame; PUI_UNSET leaves an axis alone. Sugar over
// pui_sized_box, so it composes with DecoratedBox/ColoredBox for animated
// panels.
PuiWidget* pui_animated_box(PuiArena* arena, PuiAnimatedBoxState* state, float width, float height,
    float dt, PuiWidget* child);

// Caller-owned TextField state: a keyboard state (which wraps your text
// buffer) plus the editing flag and the d-pad repeaters the modal keyboard
// needs. Initialize with pui_text_field_init(); the buffer may be
// pre-filled.
typedef struct {
    PuiKeyboardState kb;
    int editing; // keyboard up? set by the field's press, cleared on SUBMIT
    PuiRepeat rep_left; // key-repeat state for held d-pad buttons
    PuiRepeat rep_right;
    PuiRepeat rep_up;
    PuiRepeat rep_down;
} PuiTextFieldState;

void pui_text_field_init(PuiTextFieldState* state, char* buffer, size_t capacity);

// One frame of TextField input. While `editing` it owns ALL input: held
// d-pad buttons repeat (Playdate-keyboard feel), A types, B deletes, ok
// submits (clears `editing`). Call it every frame BEFORE building the tree;
// while state->editing (and on the frame this returns SUBMIT) skip your own
// pui_dispatch_press / focus handling — the keyboard is modal. Returns
// IDLE immediately when not editing.
PuiKeyboardEvent pui_text_field_handle(
    PuiTextFieldState* state, PDButtons current, PDButtons pushed);

// The field widget (Flutter's TextField): a bordered Button showing the
// buffer's text (ellipsized), a trailing `_` cursor while editing, or
// `placeholder` when empty. Pressing it (focus + A via the normal dispatch
// flow) opens the keyboard by setting state->editing. NULL font =
// DefaultTextStyle.
PuiWidget* pui_text_field(
    PuiArena* arena, PuiTextFieldState* state, const char* placeholder, int focused, LCDFont* font);

// The matching modal keyboard: a pui_keyboard over the field's state while
// editing, NULL otherwise (NULL children are dropped, so it can sit
// unconditionally in a Stack — pin it to the bottom).
PuiWidget* pui_text_field_keyboard(PuiArena* arena, const PuiTextFieldState* state, LCDFont* font);

// ---------------------------------------------------------------------------
// Media
//
// Time-driven widgets take `time` in seconds from your own clock, so pausing
// or slowing the animation is just a matter of what you pass.
// ---------------------------------------------------------------------------

// Plays an LCDBitmapTable as a looping animation (Flutter's Image with an
// animated GIF): shows frame time * fps, wrapped. Sizes like pui_image.
PuiWidget* pui_animated_image(PuiArena* arena, LCDBitmapTable* table, float time, float fps);

// Indeterminate spinner (Flutter's CircularProgressIndicator): a rotating
// three-quarter ring, 20x20. Wrap in a SizedBox for other sizes.
PuiWidget* pui_spinner(PuiArena* arena, float time);

// Draws part of an LCDTileMap, scrolled by (scroll_x, scroll_y) px and
// clipped. Sizes to the whole map, limited by the incoming constraints.
// The map is not owned.
PuiWidget* pui_tilemap(PuiArena* arena, LCDTileMap* map, float scroll_x, float scroll_y);

// Shows a .pdv video at `time` seconds, looping or holding the last frame
// (Flutter's VideoPlayer). Sizes like pui_image. The frame is decoded while
// the tree is built, so leave the widget out when it is not visible. The
// player is not owned. Returns NULL if the frame cannot be decoded.
PuiWidget* pui_video(PuiArena* arena, LCDVideoPlayer* player, float time, int loop);

// Shows a video stream (file, HTTP or TCP source), advancing it by one
// update. Build it once per frame. Returns NULL until video data arrives.
PuiWidget* pui_video_stream(PuiArena* arena, LCDStreamPlayer* stream);

// Largest QR code pui makes: version 10, 57x57 modules, 271 bytes of text.
#define PUI_QR_MAX_SIZE 57
#define PUI_QR_MAX_TEXT 271

// Caller-owned encoded QR code. size 0 = empty.
typedef struct {
    int size; // modules per side
    uint8_t modules[(PUI_QR_MAX_SIZE * PUI_QR_MAX_SIZE + 7) / 8]; // 1 = black, row-major
} PuiQrCode;

// Encodes `text` (byte mode, error correction level L, smallest version that
// fits). Returns 1, or 0 when the text is too long. Slow enough to run once
// when the text changes rather than every frame.
int pui_qr_encode(PuiQrCode* qr, const char* text);

// Draws an encoded QR code as the largest square that fits, with whole-pixel
// modules and the 4-module white border scanners need. `qr` must outlive the
// frame. Draws a blank square when the box is too small.
PuiWidget* pui_qr_code(PuiArena* arena, const PuiQrCode* qr);

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

// Blink phase for cursors and "press A" prompts: 1 while visible. Always 1
// when the player has turned on the system's Reduce Flashing setting.
int pui_blink_on(float time, float on_seconds, float off_seconds);

// 1 when Reduce Flashing is on (Flutter's MediaQuery.disableAnimationsOf).
// Check it before full-screen flashes or fast inversions.
int pui_reduce_flashing(void);

// Turns crank motion into discrete steps (CoreLibs getCrankTicks). Keep one
// zero-initialized per control and feed it getCrankChange() every frame.
typedef struct {
    float degrees; // leftover motion below one tick
} PuiCrankTicks;

// Returns the signed number of ticks crossed this frame.
int pui_crank_ticks(PuiCrankTicks* state, float crank_change, int ticks_per_revolution);

// "Use the crank" bubble pointing right, alternating `label` with a turning
// crank. Show it while the crank is docked, in the bottom-right corner:
//   pd->system->isCrankDocked() ? pui_crank_indicator(...) : NULL
// `label` uses the DefaultTextStyle font; NULL shows only the crank.
PuiWidget* pui_crank_indicator(PuiArena* arena, const char* label, float time);

// Ties a system menu item to an int you own. Must outlive the menu item.
typedef struct {
    PDMenuItem* item;
    int* value;
} PuiMenuBinding;

// Adds a checkmark item to the system menu; *value follows it (0 or 1).
// Returns 0 when the menu is full (the system allows three items).
int pui_menu_bind_checkmark(PuiMenuBinding* binding, const char* title, int* value);

// Adds an options item to the system menu; *value is the selected index.
int pui_menu_bind_options(
    PuiMenuBinding* binding, const char* title, const char** options, int count, int* value);

// Renders a tree as the picture beside the system menu. Call it on
// kEventPause. Keep content in the left 200 px; the menu covers the rest.
// Start from a white ColoredBox, since unpainted areas stay transparent.
void pui_set_menu_image(PuiWidget* root, int x_offset);

// Looks `key` up in the game's .strings file for the system language
// (Flutter's Localizations). Returns an arena copy, or `key` when missing.
const char* pui_tr(PuiArena* arena, const char* key);

// Current local time as text, honoring the system's 24-hour setting.
PuiWidget* pui_clock(PuiArena* arena, LCDFont* font);

// Battery icon, 26x12: filled to the charge level, with a bolt while charging.
PuiWidget* pui_battery(PuiArena* arena);

// Wi-Fi icon, 18x14: full arcs when connected, struck through otherwise.
PuiWidget* pui_wifi(PuiArena* arena);

// Leaderboard rows (rank, player, score) from a scoreboards->getScores
// result. `player` marks that player's row by inverting it; may be NULL.
// NULL scores show a spinner, so pass your pointer straight through while
// loading. Fills the incoming width. `scores` must outlive the frame.
PuiWidget* pui_leaderboard(
    PuiArena* arena, const PDScoresList* scores, const char* player, float time, LCDFont* font);

// ---------------------------------------------------------------------------
// Scroll physics
// ---------------------------------------------------------------------------

// Momentum + ease-to-target simulation for a scroll offset (the offset you
// feed to ListView/GridView each frame). Zero-initialize one per scrollable
// and drive it once per frame:
//   scroll.offset stays the source of truth;
//   pui_scroll_by(&sim, crank_px)               — direct drag (crank)
//   pui_scroll_fling(&sim, px_per_sec)          — decaying momentum
//   pui_scroll_to(&sim, reveal_offset)          — animated ease to a target
//   offset = pui_scroll_tick(&sim, dt, pui_list_view_max_scroll(list));
// Tick clamps to [0, max_scroll] and kills velocity at the edges. `dt` is
// seconds (pd->system->getElapsedTime / resetElapsedTime, or 1/refresh
// rate).
typedef struct {
    float offset; // current scroll position in px — pass to the widget
    float velocity; // px/sec, decays exponentially
    float target; // ease destination while has_target
    int has_target;
} PuiScrollSim;

void pui_scroll_by(PuiScrollSim* sim, float delta); // immediate; cancels animation
void pui_scroll_fling(PuiScrollSim* sim, float velocity);
void pui_scroll_to(PuiScrollSim* sim, float target);
int pui_scroll_settled(const PuiScrollSim* sim); // 1 = nothing animating (skip redraws)
float pui_scroll_tick(PuiScrollSim* sim, float dt, float max_scroll);

// ---------------------------------------------------------------------------
// Animation helpers
// ---------------------------------------------------------------------------

// Tiny fixed-duration ticker: start it, tick it once per frame with `dt`
// seconds, and shape the returned 0..1 progress with an easing function:
//   pui_anim_start(&a, 0.25f);
//   float t = pui_ease_out_cubic(pui_anim_tick(&a, dt));
//   position = pui_lerpf(from, to, t);
typedef struct {
    float elapsed;
    float duration;
} PuiAnim;

static inline void pui_anim_start(PuiAnim* a, float duration) {
    a->elapsed = 0.0f;
    a->duration = duration;
}

static inline int pui_anim_done(const PuiAnim* a) {
    return a->elapsed >= a->duration;
}

// Advances by dt and returns progress 0..1 (1 once finished or duration<=0).
static inline float pui_anim_tick(PuiAnim* a, float dt) {
    a->elapsed += dt;
    if (a->duration <= 0.0f || a->elapsed >= a->duration) {
        a->elapsed = a->duration;
        return 1.0f;
    }
    return a->elapsed / a->duration;
}

static inline float pui_lerpf(float from, float to, float t) {
    return from + (to - from) * t;
}

// Easing curves: map linear progress t (0..1) to shaped progress.
static inline float pui_ease_in_quad(float t) {
    return t * t;
}
static inline float pui_ease_out_quad(float t) {
    return t * (2.0f - t);
}
static inline float pui_ease_in_out_quad(float t) {
    return (t < 0.5f) ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
}
static inline float pui_ease_out_cubic(float t) {
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}
static inline float pui_ease_out_back(float t) { // slight overshoot past 1
    float u = t - 1.0f;
    return 1.0f + u * u * (2.70158f * u + 1.70158f);
}

static inline float pui_ease_in_cubic(float t) {
    return t * t * t;
}
static inline float pui_ease_in_quart(float t) {
    return t * t * t * t;
}
static inline float pui_ease_in_quint(float t) {
    return t * t * t * t * t;
}
static inline float pui_ease_in_sine(float t) {
    return 1.0f - cosf(t * 1.5707963f);
}
static inline float pui_ease_in_expo(float t) {
    return (t <= 0.0f) ? 0.0f : exp2f(10.0f * (t - 1.0f));
}
static inline float pui_ease_in_circ(float t) {
    return 1.0f - sqrtf((t < 1.0f) ? 1.0f - t * t : 0.0f);
}
static inline float pui_ease_in_back(float t) { // dips below 0 first
    return t * t * (2.70158f * t - 1.70158f);
}
static inline float pui_ease_in_elastic(float t) {
    if (t <= 0.0f || t >= 1.0f)
        return (t <= 0.0f) ? 0.0f : 1.0f;
    return -exp2f(10.0f * (t - 1.0f)) * sinf((t - 1.075f) * 20.943951f);
}
static inline float pui_ease_out_bounce(float t) {
    if (t < 1.0f / 2.75f)
        return 7.5625f * t * t;
    if (t < 2.0f / 2.75f) {
        t -= 1.5f / 2.75f;
        return 7.5625f * t * t + 0.75f;
    }
    if (t < 2.5f / 2.75f) {
        t -= 2.25f / 2.75f;
        return 7.5625f * t * t + 0.9375f;
    }
    t -= 2.625f / 2.75f;
    return 7.5625f * t * t + 0.984375f;
}

// Any curve above has an ease-in form; these derive the other three from it:
//   pui_ease_out(pui_ease_in_expo, t)      fast start, slow end
//   pui_ease_in_out(pui_ease_in_expo, t)   slow at both ends
//   pui_ease_out_in(pui_ease_in_expo, t)   slow in the middle
typedef float (*PuiEaseFn)(float t);

static inline float pui_ease_out(PuiEaseFn ease_in, float t) {
    return 1.0f - ease_in(1.0f - t);
}
static inline float pui_ease_in_out(PuiEaseFn ease_in, float t) {
    return (t < 0.5f) ? 0.5f * ease_in(2.0f * t) : 1.0f - 0.5f * ease_in(2.0f - 2.0f * t);
}
static inline float pui_ease_out_in(PuiEaseFn ease_in, float t) {
    return (t < 0.5f) ? 0.5f * pui_ease_out(ease_in, 2.0f * t)
                      : 0.5f + 0.5f * ease_in(2.0f * t - 1.0f);
}
static inline float pui_ease_in_bounce(float t) {
    return 1.0f - pui_ease_out_bounce(1.0f - t);
}

// ---------------------------------------------------------------------------
// Pipeline
// ---------------------------------------------------------------------------

// Stores the Playdate API pointer for widgets that need it during layout
// (Text measurement). Call once at kEventInit; pui_render_frame also sets it.
void pui_init(PlaydateAPI* pd);

// Computes and stores sizes for the whole subtree. Returns the root's size.
PuiSize pui_layout(PuiWidget* widget, PuiConstraints constraints);

// Paints the (already laid out) subtree with its top-left corner at (x, y).
void pui_paint(const PuiWidget* widget, PlaydateAPI* pd, float x, float y);

// Convenience: lays `root` out against the full screen and paints it at the
// origin. Tolerates a NULL root (draws nothing).
void pui_render_frame(PuiWidget* root, PlaydateAPI* pd);

// Renders a widget tree into a fresh LCDBitmap of the given size (laid out
// tightly against it, transparent background). The caller owns the bitmap
// (freeBitmap when done) — don't call it every frame. Bridges pui into the
// sprite system, screen-transition wipes, or any bitmap pipeline. Returns
// NULL on a NULL root or allocation failure.
LCDBitmap* pui_render_to_bitmap(PuiWidget* root, PlaydateAPI* pd, int width, int height);

#ifdef __cplusplus
}
#endif

#endif // PUI_H
