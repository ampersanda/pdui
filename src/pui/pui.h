// pui: Flutter-style declarative UI in C for the Playdate.
//
// Describe the screen as a widget tree, rebuilt every frame from an arena
// that is reset in O(1). Layout passes constraints down and sizes up, then
// one paint pass draws the tree.
//
// Contracts shared by everything below:
//   - Constructors return NULL when the arena is full, and accept NULL
//     children, so running out of memory leaves widgets out, or skips the
//     whole frame, instead of crashing.
//   - Strings, fonts and bitmaps are borrowed, never copied or freed. They
//     must live until the frame is painted.
//   - A NULL font means the nearest pui_default_text_style.
//   - State (scroll offsets, selection, focus) is yours; pass it in each frame.
//   - Zero-initialized style structs are valid defaults.
//
// Everything is single-precision: the Playdate emulates doubles in software,
// so keep the `f` suffix on literals.
//
// docs/generate.py builds the README table and docs/site from the comments on
// the constructors. The name in [brackets] is the Flutter equivalent, and the
// first sentence is the summary.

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

// Leaves a dimension, edge or factor unspecified.
#define PUI_UNSET (-1.0f)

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

// A widget must pick a size within these bounds.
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

// Position within spare space: 0 = left/top, 1 = right/bottom. Flutter's
// Alignment runs from -1 to 1 instead.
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

// `buffer` is yours, typically a static array.
void pui_arena_init(PuiArena* arena, void* buffer, size_t capacity);

// Frees everything at once. Call at the top of every frame.
void pui_arena_reset(PuiArena* arena);

// Returns 8-byte-aligned memory, or NULL when the arena is full.
void* pui_arena_alloc(PuiArena* arena, size_t size);

// Formats text that lives until the next reset. Returns "" when full.
const char* pui_arena_printf(PuiArena* arena, const char* fmt, ...)
    __attribute__((format(printf, 2, 3)));

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

typedef struct PuiWidget PuiWidget;

// Call once at kEventInit, before building any widget.
void pui_init(PlaydateAPI* pd);

// Lays `root` out against the screen and paints it. NULL draws nothing.
void pui_render_frame(PuiWidget* root, PlaydateAPI* pd);

// Renders a tree into a new bitmap with a transparent background, for sprites
// and transitions. You free the bitmap. Returns NULL when out of memory.
LCDBitmap* pui_render_to_bitmap(PuiWidget* root, PlaydateAPI* pd, int width, int height);

// The two halves of pui_render_frame, for custom placement.
PuiSize pui_layout(PuiWidget* widget, PuiConstraints constraints);
void pui_paint(const PuiWidget* widget, PlaydateAPI* pd, float x, float y);

// Expands to the (children, count) pair that multi-child constructors take.
// NULL entries are dropped, so `flag ? widget : NULL` works, but the ones after
// it move up an index.
#define PUI_CHILDREN(...)                                                                          \
    ((PuiWidget* const[]){ __VA_ARGS__ }),                                                         \
        (int)(sizeof((PuiWidget* const[]){ __VA_ARGS__ }) / sizeof(PuiWidget*))

// ---------------------------------------------------------------------------
// Boxes
// ---------------------------------------------------------------------------

// [SizedBox] Forces its child to a width and height, within what the parent
// allows. PUI_UNSET leaves an axis alone.
PuiWidget* pui_sized_box(PuiArena* arena, float width, float height, PuiWidget* child);

// [Padding] Insets its child.
PuiWidget* pui_padding(PuiArena* arena, PuiEdgeInsets insets, PuiWidget* child);

// [Padding] Insets its child equally on all sides.
PuiWidget* pui_padding_all(PuiArena* arena, float inset, PuiWidget* child);

// [FractionallySizedBox] Sizes its child to a fraction of the available
// space. The child sits at the top left.
PuiWidget* pui_fractionally_sized_box(
    PuiArena* arena, float width_factor, float height_factor, PuiWidget* child);

// [ConstrainedBox] Adds constraints to the parent's. The parent wins
// conflicts.
PuiWidget* pui_constrained_box(PuiArena* arena, PuiConstraints extra, PuiWidget* child);

// [AspectRatio] Takes the largest size with the given width / height.
PuiWidget* pui_aspect_ratio(PuiArena* arena, float ratio, PuiWidget* child);

typedef enum {
    PUI_FIT_CONTAIN, // fits entirely
    PUI_FIT_COVER, // covers the box; the overflow is clipped
    PUI_FIT_FILL, // stretches both axes
} PuiBoxFit;

// [FittedBox] Resizes its child to fit the available space, centered. Bitmaps
// scale, but text reflows. Lays the child out twice.
PuiWidget* pui_fitted_box(PuiArena* arena, PuiBoxFit fit, PuiWidget* child);

// Zero-initialize.
typedef struct {
    float width; // current size
    float height;
    int init;
} PuiAnimatedBoxState;

// [AnimatedContainer] A SizedBox that eases toward the size you pass. `dt` is
// seconds since the last frame.
PuiWidget* pui_animated_box(PuiArena* arena, PuiAnimatedBoxState* state, float width, float height,
    float dt, PuiWidget* child);

// Runs during layout, every frame.
typedef PuiWidget* (*PuiLayoutBuilderFn)(
    PuiArena* arena, PuiConstraints constraints, void* userdata);

// [LayoutBuilder] Builds its child once the constraints are known. Buttons
// inside take presses, but pui_focus_apply and pui_focus_move skip them.
PuiWidget* pui_layout_builder(PuiArena* arena, PuiLayoutBuilderFn fn, void* userdata);

// [ColoredBox] Fills its bounds behind its child. Sizes to the child, or as
// small as possible without one.
PuiWidget* pui_colored_box(PuiArena* arena, LCDColor color, PuiWidget* child);

// [Opacity] Fills with a dither pattern, from 0 (white) to 1 (black) in 17
// steps.
PuiWidget* pui_dither_box(PuiArena* arena, float level, PuiWidget* child);

typedef struct {
    int has_fill; // needed because kColorBlack is 0
    LCDColor fill;
    float border_width; // 0 = no border
    LCDColor border_color;
    float corner_radius;
} PuiDecoration;

// [DecoratedBox] Draws a fill, a border and rounded corners behind its child.
// Sizes like pui_colored_box.
PuiWidget* pui_decorated_box(PuiArena* arena, PuiDecoration decoration, PuiWidget* child);

// [Divider] A horizontal line across the available width. A thickness of 0
// means 1 px.
PuiWidget* pui_divider(PuiArena* arena, float thickness);

// [VerticalDivider] A vertical line down the available height.
PuiWidget* pui_vertical_divider(PuiArena* arena, float thickness);

// ---------------------------------------------------------------------------
// Rows, columns and stacks
// ---------------------------------------------------------------------------

typedef enum {
    PUI_AXIS_VERTICAL,
    PUI_AXIS_HORIZONTAL,
} PuiAxis;

typedef enum {
    PUI_MAIN_AXIS_ALIGNMENT_START,
    PUI_MAIN_AXIS_ALIGNMENT_CENTER,
    PUI_MAIN_AXIS_ALIGNMENT_END,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND,
    PUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY,
} PuiMainAxisAlignment;

// The default is START. Flutter's is CENTER.
typedef enum {
    PUI_CROSS_AXIS_ALIGNMENT_START,
    PUI_CROSS_AXIS_ALIGNMENT_CENTER,
    PUI_CROSS_AXIS_ALIGNMENT_END,
    PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
} PuiCrossAxisAlignment;

typedef enum {
    PUI_MAIN_AXIS_SIZE_MAX,
    PUI_MAIN_AXIS_SIZE_MIN,
} PuiMainAxisSize;

typedef struct {
    PuiMainAxisAlignment main_axis_alignment;
    PuiCrossAxisAlignment cross_axis_alignment;
    PuiMainAxisSize main_axis_size;
    float spacing; // gap between children
} PuiFlexStyle;

// [Row] Lays children out left to right.
PuiWidget* pui_row(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count);

// [Column] Lays children out top to bottom.
PuiWidget* pui_column(PuiArena* arena, PuiFlexStyle style, PuiWidget* const* children, int count);

// [Flex] A Row or Column, chosen by `axis`.
PuiWidget* pui_flex(
    PuiArena* arena, PuiAxis axis, PuiFlexStyle style, PuiWidget* const* children, int count);

// [Expanded] Fills `flex` shares of the space left in a Row or Column. Where
// the main axis is unbounded, it acts like its child.
PuiWidget* pui_expanded(PuiArena* arena, int flex, PuiWidget* child);

// [Flexible] Like pui_expanded, but the child may be smaller than its share.
PuiWidget* pui_flexible(PuiArena* arena, int flex, PuiWidget* child);

// [Spacer] Takes `flex` shares of empty space in a Row or Column.
PuiWidget* pui_spacer(PuiArena* arena, int flex);

// [Wrap] Lays children out left to right, starting a new line when one does
// not fit. `spacing` is the gap within a line, `run_spacing` between lines.
PuiWidget* pui_wrap(
    PuiArena* arena, float spacing, float run_spacing, PuiWidget* const* children, int count);

// [Align] Fills the available space and positions its child inside. Shrinks
// to the child on an unbounded axis.
PuiWidget* pui_align(PuiArena* arena, PuiAlignment alignment, PuiWidget* child);

// [Center] Centers its child in the available space.
PuiWidget* pui_center(PuiArena* arena, PuiWidget* child);

// [Stack] Layers children, first at the bottom. Sizes to the largest child
// that is not Positioned, or fills the space when all are.
PuiWidget* pui_stack(
    PuiArena* arena, PuiAlignment alignment, PuiWidget* const* children, int count);

// [Positioned] Pins a Stack child by its distance from the edges. Setting
// both sides of an axis stretches it; PUI_UNSET leaves a side free.
PuiWidget* pui_positioned(
    PuiArena* arena, float left, float top, float right, float bottom, PuiWidget* child);

// [Positioned.fill] Stretches a child over its whole Stack.
PuiWidget* pui_positioned_fill(PuiArena* arena, PuiWidget* child);

// [IndexedStack] Shows one child at a time. All children are laid out, and
// only the visible one takes focus and presses.
PuiWidget* pui_indexed_stack(
    PuiArena* arena, int index, PuiAlignment alignment, PuiWidget* const* children, int count);

// [PageView] Pages that slide sideways. `position` is in pages, so 1.5 is
// halfway between pages 1 and 2. The nearest page takes focus and presses.
PuiWidget* pui_page_view(PuiArena* arena, float position, PuiWidget* const* children, int count);

// [showDialog] Shows `dialog` over `body`, where it takes all focus and
// presses. A NULL dialog shows only the body. Pass a dither pattern as the
// scrim to keep the body visible underneath.
PuiWidget* pui_overlay(PuiArena* arena, PuiWidget* body, PuiWidget* dialog, PuiAlignment alignment,
    LCDColor scrim, int has_scrim);

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

typedef struct {
    PDTextAlignment align; // center and right fill the available width
    int tracking; // extra px between letters
    int leading; // extra px between lines
} PuiTextStyle;

// [Text] One line of text.
PuiWidget* pui_text(PuiArena* arena, const char* text, LCDFont* font);

// [Text + TextStyle] One line of text with alignment and letter spacing.
PuiWidget* pui_text_styled(PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style);

// [Text(overflow: ellipsis)] One line of text, cut with "..." when too long.
PuiWidget* pui_text_ellipsis(PuiArena* arena, const char* text, LCDFont* font);

// [Text(softWrap: true)] Text wrapped to the available width. Keeps '\n', and
// breaks words wider than a line.
PuiWidget* pui_paragraph(PuiArena* arena, const char* text, LCDFont* font);

// [Text(textAlign:)] Wrapped text with alignment, letter and line spacing.
PuiWidget* pui_paragraph_styled(
    PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style);

// [none] One line that scrolls sideways when it is too long. Increase `shift`
// each frame to move it.
PuiWidget* pui_marquee(PuiArena* arena, const char* text, LCDFont* font, float shift);

// [DefaultTextStyle] Sets the font for text below it that has none.
PuiWidget* pui_default_text_style(PuiArena* arena, LCDFont* font, PuiWidget* child);

// ---------------------------------------------------------------------------
// Images
// ---------------------------------------------------------------------------

// [Image] A bitmap at its own size, or scaled when the parent forces another.
PuiWidget* pui_image(PuiArena* arena, LCDBitmap* bitmap);

// [Transform.flip] A bitmap mirrored on either axis.
PuiWidget* pui_image_flipped(PuiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip);

// [DecorationImage(repeat:)] Repeats a bitmap behind its child. Sizes like
// pui_colored_box.
PuiWidget* pui_tiled_image(PuiArena* arena, LCDBitmap* bitmap, PuiWidget* child);

// [DecorationImage(centerSlice:)] Stretches a bitmap behind its child while
// keeping the corners intact. `slice` is the border in bitmap px, and also
// insets the child.
PuiWidget* pui_nine_patch(
    PuiArena* arena, LCDBitmap* bitmap, PuiEdgeInsets slice, PuiWidget* child);

// [Image (animated GIF)] Loops through the frames of a bitmap table. `time`
// is in seconds on a clock you choose.
PuiWidget* pui_animated_image(PuiArena* arena, LCDBitmapTable* table, float time, float fps);

// [flame_tiled package] A tilemap, scrolled and clipped. Sizes to the whole
// map where there is room.
PuiWidget* pui_tilemap(PuiArena* arena, LCDTileMap* map, float scroll_x, float scroll_y);

// [video_player package] The frame of a .pdv video at `time` seconds. Decodes
// while building, so leave it out when hidden. Returns NULL if decoding fails.
PuiWidget* pui_video(PuiArena* arena, LCDVideoPlayer* player, float time, int loop);

// [video_player package] Advances and shows a video stream. Build it once per
// frame. Returns NULL until data arrives.
PuiWidget* pui_video_stream(PuiArena* arena, LCDStreamPlayer* stream);

#define PUI_QR_MAX_SIZE 57
#define PUI_QR_MAX_TEXT 271

typedef struct {
    int size; // modules per side; 0 = empty
    uint8_t modules[(PUI_QR_MAX_SIZE * PUI_QR_MAX_SIZE + 7) / 8]; // 1 = black, row-major
} PuiQrCode;

// Encodes up to PUI_QR_MAX_TEXT bytes. Returns 0 when the text is longer. Too
// slow to run every frame.
int pui_qr_encode(PuiQrCode* qr, const char* text);

// [qr_flutter package] The largest square QR code that fits, with the white
// border scanners need. Blank when the box is too small.
PuiWidget* pui_qr_code(PuiArena* arena, const PuiQrCode* qr);

// ---------------------------------------------------------------------------
// Painting effects
// ---------------------------------------------------------------------------

// `bounds` is in px of the drawing target, usually the screen. Drawing is
// clipped to it.
typedef void (*PuiCustomPaintFn)(PlaydateAPI* pd, PuiRect bounds, void* userdata);

// [CustomPaint] Calls your function to draw anything. Fills the available
// space, and takes the minimum on an unbounded axis.
PuiWidget* pui_custom_paint(PuiArena* arena, PuiCustomPaintFn fn, void* userdata);

// [ClipRect] Clips its child to its bounds.
PuiWidget* pui_clip_rect(PuiArena* arena, PuiWidget* child);

// [none] Inverts its child's pixels, to highlight a selection.
PuiWidget* pui_invert_box(PuiArena* arena, PuiWidget* child);

// [ColorFiltered] Paints text and bitmaps with a draw mode, such as
// kDrawModeFillWhite for white text. Filled shapes are unaffected.
PuiWidget* pui_draw_mode(PuiArena* arena, LCDBitmapDrawMode mode, PuiWidget* child);

// [ShaderMask] Shows its child only where `stencil` is white. With `tile` the
// stencil repeats, and its width must be a multiple of 32. Allocates a bitmap
// the size of the child every frame.
PuiWidget* pui_stencil(PuiArena* arena, LCDBitmap* stencil, int tile, PuiWidget* child);

// [Visibility] Hides its child. With `maintain_size` the child keeps its
// space but takes no focus or presses.
PuiWidget* pui_visibility(PuiArena* arena, int visible, int maintain_size, PuiWidget* child);

// [Transform.translate] Draws its child `dx`, `dy` px away. Not clipped.
PuiWidget* pui_offset_box(PuiArena* arena, float dx, float dy, PuiWidget* child);

// [Transform.rotate / .scale] Rotates its child clockwise in degrees and
// scales it, about its center. Not clipped. Allocates a bitmap the size of
// the child every frame, except at (0, 1, 1).
PuiWidget* pui_transform(
    PuiArena* arena, float angle, float scale_x, float scale_y, PuiWidget* child);

// Zero-initialize.
typedef struct {
    LCDBitmap* bitmap;
    int version;
    int width;
    int height;
} PuiRepaintCache;

// [RepaintBoundary] Paints its child once into `cache`, then reuses the
// bitmap. Repaints when `version` or the size changes.
PuiWidget* pui_repaint_boundary(
    PuiArena* arena, PuiRepaintCache* cache, int version, PuiWidget* child);

// Frees the bitmap. The cache can be used again.
void pui_repaint_cache_free(PuiRepaintCache* cache, PlaydateAPI* pd);

// ---------------------------------------------------------------------------
// Scrolling
//
// Every scrollable takes the offset in px that you keep between frames. After
// pui_render_frame, clamp it to its *_max_scroll, or use *_reveal_offset for
// the smallest change that shows an item:
//
//     offset += pd->system->getCrankChange();
//     PuiWidget* list = pui_list_view(&arena, style, offset, items, count);
//     pui_render_frame(list, pd);
//     offset = fminf(fmaxf(offset, 0.0f), pui_list_view_max_scroll(list));
//
// The *_builder widgets and pui_section_view only build visible items, so
// they handle thousands. Their items take presses, but pui_focus_apply and
// pui_focus_move skip them: set `focused` in the builder.
// ---------------------------------------------------------------------------

typedef enum {
    PUI_SCROLLBAR_AUTO, // shown when the content overflows
    PUI_SCROLLBAR_HIDDEN,
} PuiScrollbarMode;

// Replaces the built-in scrollbar.
typedef void (*PuiScrollbarDraw)(PlaydateAPI* pd, PuiRect track, PuiRect thumb, void* userdata);

// Returns NULL to leave an item out.
typedef PuiWidget* (*PuiItemBuilder)(PuiArena* arena, int index, void* userdata);

typedef struct {
    PuiAxis axis;
    float spacing;
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
} PuiListViewStyle;

// [ListView] A scrolling list of items of any size.
PuiWidget* pui_list_view(
    PuiArena* arena, PuiListViewStyle style, float offset, PuiWidget* const* children, int count);
float pui_list_view_max_scroll(const PuiWidget* list_view);
float pui_list_view_reveal_offset(const PuiWidget* list_view, int index);

// [ListView.builder] A scrolling list that only builds visible items. Every
// item is `item_extent` px long.
PuiWidget* pui_list_view_builder(PuiArena* arena, PuiListViewStyle style, float item_extent,
    int item_count, float offset, PuiItemBuilder builder, void* userdata);
float pui_list_view_builder_max_scroll(const PuiWidget* lvb);
float pui_list_view_builder_reveal_offset(const PuiWidget* lvb, int index);

typedef struct {
    int cross_count; // columns, or rows when horizontal; 0 = 1
    float main_spacing; // gap along the scroll direction
    float cross_spacing;
    float aspect_ratio; // cell width / height; 0 = 1
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
    PuiAxis axis; // horizontal fills top to bottom, then right
} PuiGridViewStyle;

// [GridView.count] A scrolling grid.
PuiWidget* pui_grid_view(
    PuiArena* arena, PuiGridViewStyle style, float offset, PuiWidget* const* children, int count);
float pui_grid_view_max_scroll(const PuiWidget* grid_view);
float pui_grid_view_reveal_offset(const PuiWidget* grid_view, int index);

// [GridView.builder] A scrolling grid that only builds visible items.
PuiWidget* pui_grid_view_builder(PuiArena* arena, PuiGridViewStyle style, int item_count,
    float offset, PuiItemBuilder builder, void* userdata);
float pui_grid_view_builder_max_scroll(const PuiWidget* gvb);
float pui_grid_view_builder_reveal_offset(const PuiWidget* gvb, int index);

typedef struct {
    int cross_count; // columns; 0 = 1
    float item_extent; // row height, required
    float header_extent; // 0 = no headers
    float main_spacing; // gap after each row and header
    float cross_spacing;
    int pin_headers; // keep the current header at the top
    PuiScrollbarMode scrollbar;
    PuiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
} PuiSectionViewStyle;

typedef PuiWidget* (*PuiSectionItemBuilder)(
    PuiArena* arena, int section, int index, void* userdata);

// [SliverMainAxisGroup + PinnedHeaderSliver] A vertical list or grid split
// into sections with headers, which only builds what is visible. `counts`
// holds the items per section, and `header` receives the section number. Give
// pinned headers an opaque background, since rows scroll under them.
PuiWidget* pui_section_view(PuiArena* arena, PuiSectionViewStyle style, const int* counts,
    int section_count, float offset, PuiItemBuilder header, PuiSectionItemBuilder item,
    void* userdata);
float pui_section_view_max_scroll(const PuiWidget* section_view);

// Keeps the item clear of a pinned header. The first row also reveals its
// header.
float pui_section_view_reveal_offset(const PuiWidget* section_view, int section, int index);

// [SingleChildScrollView] Scrolls one child, such as a Column.
PuiWidget* pui_single_child_scroll_view(
    PuiArena* arena, PuiAxis axis, float offset, PuiWidget* child);
float pui_scroll_view_max_scroll(const PuiWidget* scroll_view);

// Optional momentum and easing for an offset. Zero-initialize, call
// pui_scroll_tick once per frame, and pass `offset` to the widget.
typedef struct {
    float offset;
    float velocity; // px per second
    float target;
    int has_target;
} PuiScrollSim;

void pui_scroll_by(PuiScrollSim* sim, float delta); // stops any motion
void pui_scroll_fling(PuiScrollSim* sim, float velocity);
void pui_scroll_to(PuiScrollSim* sim, float target);
int pui_scroll_settled(const PuiScrollSim* sim);
float pui_scroll_tick(PuiScrollSim* sim, float dt, float max_scroll);

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

typedef void (*PuiOnPress)(void* userdata);

// [GestureDetector] Reacts to A while focused, and draws a focus ring behind
// its child, so pad an opaque child by 2 px. See pui_focus_apply and
// pui_dispatch_press.
PuiWidget* pui_button(
    PuiArena* arena, int focused, PuiOnPress on_press, void* userdata, PuiWidget* child);

// [Checkbox] A Button with a checkbox and a label. Flip `checked` in
// `on_toggle`.
PuiWidget* pui_checkbox(PuiArena* arena, int checked, int focused, PuiOnPress on_toggle,
    void* userdata, PuiWidget* label);

// [Radio] A Button with a radio mark and a label.
PuiWidget* pui_radio(PuiArena* arena, int selected, int focused, PuiOnPress on_select,
    void* userdata, PuiWidget* label);

typedef void (*PuiOnSelect)(int index, void* userdata);

// [TabBar] A row of Buttons with the active one underlined. Show the matching
// page with pui_indexed_stack. Takes its font from pui_default_text_style.
PuiWidget* pui_tab_bar(PuiArena* arena, const char* const* labels, int count, int active,
    PuiOnSelect on_select, void* userdata);

// [Slider] A bar with a round thumb at `value`, from 0 to 1. You move the
// value and manage its focus; pui_focus_apply only visits Buttons.
PuiWidget* pui_slider(PuiArena* arena, float value, int focused);

// [LinearProgressIndicator] A bar filled to `value`, from 0 to 1.
PuiWidget* pui_progress_bar(PuiArena* arena, float value);

// [CircularProgressIndicator] A rotating ring, 20 px wide. `time` is in
// seconds.
PuiWidget* pui_spinner(PuiArena* arena, float time);

// [DropdownButton] A settings row showing the current option between arrows.
// You manage its focus, as with pui_slider.
PuiWidget* pui_option_selector(PuiArena* arena, const char* label, int focused, LCDFont* font);

// Moves an option index by left/right presses, wrapping around.
int pui_option_selector_step(int index, int count, PDButtons pushed);

// ---------------------------------------------------------------------------
// Focus and buttons
// ---------------------------------------------------------------------------

// Focuses the index-th reachable Button and no other. Returns how many
// are reachable: hidden pages and the body behind a dialog are not. Call it
// after building the tree and before pui_render_frame.
int pui_focus_apply(PuiWidget* root, int index);

// Returns the index of the nearest Button in the direction pressed, or `index`
// when there is none. Call it after pui_render_frame, and pass the result to
// pui_focus_apply on the next frame.
int pui_focus_move(PuiWidget* root, int index, PDButtons dir);

// Runs the focused Button's callback when `pushed` contains A. Returns 1 if
// one ran. Call it after pui_render_frame.
int pui_dispatch_press(const PuiWidget* root, PDButtons pushed);

// Zero-initialize one per button.
typedef struct {
    int frames;
} PuiRepeat;

// Key repeat for a held button: returns 1 on the frames that count as a press.
// Timed for 50 fps.
int pui_repeat_step(PuiRepeat* r, int held);

// Zero-initialize one per control.
typedef struct {
    float degrees;
} PuiCrankTicks;

// Turns crank motion into signed steps. Call it every frame with
// getCrankChange().
int pui_crank_ticks(PuiCrankTicks* state, float crank_change, int ticks_per_revolution);

// ---------------------------------------------------------------------------
// Text entry
//
// The C API has no system keyboard, so pui draws one.
// ---------------------------------------------------------------------------

typedef struct {
    char* text; // your buffer, always NUL-terminated
    size_t capacity; // bytes, including the NUL
    size_t len;
    int row; // highlighted key
    int col;
    int shift;
} PuiKeyboardState;

typedef enum {
    PUI_KEYBOARD_IDLE,
    PUI_KEYBOARD_CHANGED, // the text was edited
    PUI_KEYBOARD_SUBMIT, // ok was pressed
} PuiKeyboardEvent;

// Text already in `buffer` can be edited.
void pui_keyboard_init(PuiKeyboardState* state, char* buffer, size_t capacity);

// Applies one frame of presses: the d-pad moves, A types, B deletes. Give the
// keyboard all input while it is open.
PuiKeyboardEvent pui_keyboard_handle(PuiKeyboardState* state, PDButtons pushed);

// [none] An on-screen keyboard with letters, digits and symbols, 119 px tall.
PuiWidget* pui_keyboard(PuiArena* arena, const PuiKeyboardState* state, LCDFont* font);

typedef struct {
    PuiKeyboardState kb;
    int editing; // the keyboard is open
    PuiRepeat rep_left;
    PuiRepeat rep_right;
    PuiRepeat rep_up;
    PuiRepeat rep_down;
} PuiTextFieldState;

void pui_text_field_init(PuiTextFieldState* state, char* buffer, size_t capacity);

// Call every frame before building the tree. While `editing`, and on the
// frame this returns SUBMIT, ignore the buttons yourself: the A that closes
// the keyboard would reopen it.
PuiKeyboardEvent pui_text_field_handle(
    PuiTextFieldState* state, PDButtons current, PDButtons pushed);

// [TextField] A Button showing the text, or `placeholder` when empty. Pressing
// it opens the keyboard.
PuiWidget* pui_text_field(
    PuiArena* arena, PuiTextFieldState* state, const char* placeholder, int focused, LCDFont* font);

// [none] The keyboard for a TextField. Returns NULL while closed, so it can
// stay the last child of a Stack.
PuiWidget* pui_text_field_keyboard(PuiArena* arena, const PuiTextFieldState* state, LCDFont* font);

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

// 1 when the player has turned on Reduce Flashing.
int pui_reduce_flashing(void);

// Whether something blinking is visible now. Always 1 with Reduce Flashing on.
int pui_blink_on(float time, float on_seconds, float off_seconds);

// Must outlive the menu item.
typedef struct {
    PDMenuItem* item;
    int* value;
} PuiMenuBinding;

// Add a system menu item that keeps *value up to date. Return 0 when the menu
// is full (three items).
int pui_menu_bind_checkmark(PuiMenuBinding* binding, const char* title, int* value);
int pui_menu_bind_options(
    PuiMenuBinding* binding, const char* title, const char** options, int count, int* value);

// Shows a tree beside the system menu. Call it on kEventPause. The menu
// covers the right half, and unpainted areas are transparent.
void pui_set_menu_image(PuiWidget* root, int x_offset);

// Looks `key` up in the game's .strings file. Returns `key` when missing.
const char* pui_tr(PuiArena* arena, const char* key);

// [none] A "use the crank" bubble for the right edge of the screen. Show it
// while isCrankDocked(). A NULL label shows only the crank. Takes its font from
// pui_default_text_style.
PuiWidget* pui_crank_indicator(PuiArena* arena, const char* label, float time);

// [none] The local time, in 12- or 24-hour format as set on the device.
PuiWidget* pui_clock(PuiArena* arena, LCDFont* font);

// [battery_plus package] A battery icon with the charge level.
PuiWidget* pui_battery(PuiArena* arena);

// [connectivity_plus package] A Wi-Fi icon, struck through when offline.
PuiWidget* pui_wifi(PuiArena* arena);

// [games_services package] Rows of rank, name and score, with `player`
// highlighted. NULL scores show a spinner.
PuiWidget* pui_leaderboard(
    PuiArena* arena, const PDScoresList* scores, const char* player, float time, LCDFont* font);

// ---------------------------------------------------------------------------
// Animation helpers
// ---------------------------------------------------------------------------

// A fixed-duration timer. Tick it once per frame:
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

// Returns progress from 0 to 1.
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

// Easing curves, from 0 to 1.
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
static inline float pui_ease_out_back(float t) { // overshoots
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
static inline float pui_ease_in_back(float t) { // dips below 0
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

// Derive the other forms of any pui_ease_in_* curve:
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

#ifdef __cplusplus
}
#endif

#endif // PUI_H
