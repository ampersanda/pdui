// pdui: Flutter-style declarative UI in C for the Playdate.
//
// Describe the screen as a widget tree, rebuilt each frame from an arena
// that is reset in O(1). Layout passes constraints down and sizes up, then
// one paint pass draws the tree.
//
// Contracts shared by everything below:
//   - `arena` goes where Flutter has `context`: pass the same one to each
//     constructor. The arena is the memory for the widgets, not a place in
//     the tree.
//   - Constructors return NULL when the arena is full, and accept NULL
//     children, so running out of memory leaves widgets out, or skips the
//     whole frame, instead of crashing.
//   - Strings, fonts and bitmaps are borrowed, never copied or freed. They
//     must live until the frame is painted.
//   - A NULL font means the nearest pdui_default_text_style.
//   - State (scroll offsets, selection, focus) is yours; pass it in each frame.
//   - Zero-initialized style structs are valid defaults.
//
// Everything is single-precision: the Playdate emulates doubles in software,
// so keep the `f` suffix on literals.
//
// docs/generate.py builds the README table and docs/site from the comments on
// the constructors. The name in [brackets] is the Flutter equivalent, and the
// first sentence is the summary.

#ifndef PDUI_H
#define PDUI_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "pd_api.h"

#define PDUI_VERSION "0.1.0" // also shown on the docs site

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

// Leaves a dimension, edge or factor unspecified.
#define PDUI_UNSET (-1.0f)

#define PDUI_INFINITY ((float)INFINITY)

typedef struct {
    float width;
    float height;
} PduiSize;

typedef struct {
    float x;
    float y;
    float width;
    float height;
} PduiRect;

// A widget must pick a size within these bounds.
typedef struct {
    float min_width;
    float max_width;
    float min_height;
    float max_height;
} PduiConstraints;

PduiConstraints pdui_constraints_tight(float width, float height);
PduiConstraints pdui_constraints_loose(float max_width, float max_height);
PduiSize pdui_constraints_constrain(PduiConstraints c, PduiSize size);

static inline PduiConstraints pdui_constraints(
    float min_width, float max_width, float min_height, float max_height) {
    return (PduiConstraints){ min_width, max_width, min_height, max_height };
}

typedef struct {
    float left;
    float top;
    float right;
    float bottom;
} PduiEdgeInsets;

static inline PduiEdgeInsets pdui_edge_insets_all(float value) {
    return (PduiEdgeInsets){ value, value, value, value };
}

static inline PduiEdgeInsets pdui_edge_insets_symmetric(float horizontal, float vertical) {
    return (PduiEdgeInsets){ horizontal, vertical, horizontal, vertical };
}

// Position within spare space: 0 = left/top, 1 = right/bottom. Flutter's
// Alignment runs from -1 to 1 instead.
typedef struct {
    float x;
    float y;
} PduiAlignment;

#define PDUI_ALIGNMENT_TOP_LEFT ((PduiAlignment){ 0.0f, 0.0f })
#define PDUI_ALIGNMENT_TOP_CENTER ((PduiAlignment){ 0.5f, 0.0f })
#define PDUI_ALIGNMENT_TOP_RIGHT ((PduiAlignment){ 1.0f, 0.0f })
#define PDUI_ALIGNMENT_CENTER_LEFT ((PduiAlignment){ 0.0f, 0.5f })
#define PDUI_ALIGNMENT_CENTER ((PduiAlignment){ 0.5f, 0.5f })
#define PDUI_ALIGNMENT_CENTER_RIGHT ((PduiAlignment){ 1.0f, 0.5f })
#define PDUI_ALIGNMENT_BOTTOM_LEFT ((PduiAlignment){ 0.0f, 1.0f })
#define PDUI_ALIGNMENT_BOTTOM_CENTER ((PduiAlignment){ 0.5f, 1.0f })
#define PDUI_ALIGNMENT_BOTTOM_RIGHT ((PduiAlignment){ 1.0f, 1.0f })

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------

typedef struct {
    uint8_t* base;
    size_t capacity;
    size_t used;
} PduiArena;

// `buffer` is yours, typically a static array.
void pdui_arena_init(PduiArena* arena, void* buffer, size_t capacity);

// Frees everything at once. Call at the top of each frame.
void pdui_arena_reset(PduiArena* arena);

// Returns 8-byte-aligned memory, or NULL when the arena is full.
void* pdui_arena_alloc(PduiArena* arena, size_t size);

// Formats text that lives until the next reset. Returns "" when full.
const char* pdui_arena_printf(PduiArena* arena, const char* fmt, ...)
    __attribute__((format(printf, 2, 3)));

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

typedef struct PduiWidget PduiWidget;

// Call once at kEventInit, before building any widget.
void pdui_init(PlaydateAPI* pd);

// Lays `root` out against the screen and paints it. NULL draws nothing.
void pdui_render_frame(PduiWidget* root, PlaydateAPI* pd);

// Renders a tree into a new bitmap with a transparent background, for sprites
// and transitions. You free the bitmap. Returns NULL when out of memory.
LCDBitmap* pdui_render_to_bitmap(PduiWidget* root, PlaydateAPI* pd, int width, int height);

// The two halves of pdui_render_frame, for custom placement.
PduiSize pdui_layout(PduiWidget* widget, PduiConstraints constraints);
void pdui_paint(const PduiWidget* widget, PlaydateAPI* pd, float x, float y);

// Expands to the (children, count) pair that multi-child constructors take.
// NULL entries are dropped, so `flag ? widget : NULL` works, but the ones after
// it move up an index.
#define PDUI_CHILDREN(...)                                                                         \
    ((PduiWidget* const[]){ __VA_ARGS__ }),                                                        \
        (int)(sizeof((PduiWidget* const[]){ __VA_ARGS__ }) / sizeof(PduiWidget*))

// ---------------------------------------------------------------------------
// Boxes
// ---------------------------------------------------------------------------

// [SizedBox] Forces the child to a width and height, within what the parent
// allows. PDUI_UNSET leaves an axis alone.
PduiWidget* pdui_sized_box(PduiArena* arena, float width, float height, PduiWidget* child);

// [Padding] Insets the child.
PduiWidget* pdui_padding(PduiArena* arena, PduiEdgeInsets insets, PduiWidget* child);

// [Padding] Insets the child equally on all sides.
PduiWidget* pdui_padding_all(PduiArena* arena, float inset, PduiWidget* child);

// [FractionallySizedBox] Sizes the child to a fraction of the available
// space. The child sits at the top left.
PduiWidget* pdui_fractionally_sized_box(
    PduiArena* arena, float width_factor, float height_factor, PduiWidget* child);

// [ConstrainedBox] Adds constraints to the parent's. The parent wins
// conflicts.
PduiWidget* pdui_constrained_box(PduiArena* arena, PduiConstraints extra, PduiWidget* child);

// [AspectRatio] Takes the largest size with the given width / height.
PduiWidget* pdui_aspect_ratio(PduiArena* arena, float ratio, PduiWidget* child);

typedef enum {
    PDUI_FIT_CONTAIN, // fits entirely
    PDUI_FIT_COVER, // covers the box; the overflow is clipped
    PDUI_FIT_FILL, // stretches both axes
} PduiBoxFit;

// [FittedBox] Resizes the child to fit the available space, centered. Bitmaps
// scale, but text reflows. Lays the child out twice.
PduiWidget* pdui_fitted_box(PduiArena* arena, PduiBoxFit fit, PduiWidget* child);

// Zero-initialize.
typedef struct {
    float width; // current size
    float height;
    int init;
} PduiAnimatedBoxState;

// [AnimatedContainer] A SizedBox that eases toward the size you pass. `dt` is
// seconds since the last frame.
PduiWidget* pdui_animated_box(PduiArena* arena, PduiAnimatedBoxState* state, float width,
    float height, float dt, PduiWidget* child);

// Runs during layout, each frame.
typedef PduiWidget* (*PduiLayoutBuilderFn)(
    PduiArena* arena, PduiConstraints constraints, void* userdata);

// [LayoutBuilder] Builds the child once the constraints are known. Buttons
// inside take presses, but pdui_focus_apply and pdui_focus_move skip them.
PduiWidget* pdui_layout_builder(PduiArena* arena, PduiLayoutBuilderFn fn, void* userdata);

// [ColoredBox] Fills the bounds behind the child. Sizes to the child, or as
// small as possible without one.
PduiWidget* pdui_colored_box(PduiArena* arena, LCDColor color, PduiWidget* child);

// [Opacity] Fills with a dither pattern, from 0 (white) to 1 (black) in 17
// steps.
PduiWidget* pdui_dither_box(PduiArena* arena, float level, PduiWidget* child);

typedef struct {
    int has_fill; // needed because kColorBlack is 0
    LCDColor fill;
    float border_width; // 0 = no border
    LCDColor border_color;
    float corner_radius;
} PduiDecoration;

// [DecoratedBox] Draws a fill, a border and rounded corners behind the child.
// Sizes like pdui_colored_box.
PduiWidget* pdui_decorated_box(PduiArena* arena, PduiDecoration decoration, PduiWidget* child);

// [Divider] A horizontal line across the available width. A thickness of 0
// means 1 px.
PduiWidget* pdui_divider(PduiArena* arena, float thickness);

// [VerticalDivider] A vertical line down the available height.
PduiWidget* pdui_vertical_divider(PduiArena* arena, float thickness);

// ---------------------------------------------------------------------------
// Rows, columns and stacks
// ---------------------------------------------------------------------------

typedef enum {
    PDUI_AXIS_VERTICAL,
    PDUI_AXIS_HORIZONTAL,
} PduiAxis;

typedef enum {
    PDUI_MAIN_AXIS_ALIGNMENT_START,
    PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
    PDUI_MAIN_AXIS_ALIGNMENT_END,
    PDUI_MAIN_AXIS_ALIGNMENT_SPACE_BETWEEN,
    PDUI_MAIN_AXIS_ALIGNMENT_SPACE_AROUND,
    PDUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY,
} PduiMainAxisAlignment;

// The default is START. Flutter's is CENTER.
typedef enum {
    PDUI_CROSS_AXIS_ALIGNMENT_START,
    PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
    PDUI_CROSS_AXIS_ALIGNMENT_END,
    PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
} PduiCrossAxisAlignment;

typedef enum {
    PDUI_MAIN_AXIS_SIZE_MAX,
    PDUI_MAIN_AXIS_SIZE_MIN,
} PduiMainAxisSize;

typedef struct {
    PduiMainAxisAlignment main_axis_alignment;
    PduiCrossAxisAlignment cross_axis_alignment;
    PduiMainAxisSize main_axis_size;
    float spacing; // gap between children
} PduiFlexStyle;

// [Row] Lays children out left to right.
PduiWidget* pdui_row(PduiArena* arena, PduiFlexStyle style, PduiWidget* const* children, int count);

// [Column] Lays children out top to bottom.
PduiWidget* pdui_column(
    PduiArena* arena, PduiFlexStyle style, PduiWidget* const* children, int count);

// [Flex] A Row or Column, chosen by `axis`.
PduiWidget* pdui_flex(
    PduiArena* arena, PduiAxis axis, PduiFlexStyle style, PduiWidget* const* children, int count);

// [Expanded] Fills `flex` shares of the space left in a Row or Column. Acts
// like the child where the main axis is unbounded.
PduiWidget* pdui_expanded(PduiArena* arena, int flex, PduiWidget* child);

// [Flexible] Like pdui_expanded, but the child may be smaller than the child's share.
PduiWidget* pdui_flexible(PduiArena* arena, int flex, PduiWidget* child);

// [Spacer] Takes `flex` shares of empty space in a Row or Column.
PduiWidget* pdui_spacer(PduiArena* arena, int flex);

// [Wrap] Lays children out left to right, starting a new line when one does
// not fit. `spacing` is the gap within a line; `run_spacing` is the gap between lines.
PduiWidget* pdui_wrap(
    PduiArena* arena, float spacing, float run_spacing, PduiWidget* const* children, int count);

// [Align] Fills the available space and positions the child inside. Shrinks
// to the child on an unbounded axis.
PduiWidget* pdui_align(PduiArena* arena, PduiAlignment alignment, PduiWidget* child);

// [Center] Centers the child in the available space.
PduiWidget* pdui_center(PduiArena* arena, PduiWidget* child);

// [Stack] Layers children, first at the bottom. Sizes to the largest child
// that is not Positioned, or fills the space when all are.
PduiWidget* pdui_stack(
    PduiArena* arena, PduiAlignment alignment, PduiWidget* const* children, int count);

// [Positioned] Pins a Stack child by the distance from the edges. Setting
// both sides of an axis stretches the child; PDUI_UNSET leaves a side free.
PduiWidget* pdui_positioned(
    PduiArena* arena, float left, float top, float right, float bottom, PduiWidget* child);

// [Positioned.fill] Stretches a child over the whole Stack.
PduiWidget* pdui_positioned_fill(PduiArena* arena, PduiWidget* child);

// [IndexedStack] Shows one child at a time. All children are laid out. Only
// the visible one takes focus and presses.
PduiWidget* pdui_indexed_stack(
    PduiArena* arena, int index, PduiAlignment alignment, PduiWidget* const* children, int count);

// [PageView] Pages that slide sideways. `position` is in pages, so 1.5 is
// halfway between pages 1 and 2. The nearest page takes focus and presses.
PduiWidget* pdui_page_view(
    PduiArena* arena, float position, PduiWidget* const* children, int count);

// [showDialog] Displays `dialog` over `body` and gives the dialog all focus
// and presses. A NULL dialog shows only the body. A pattern with gaps
// in the mask, as the scrim, keeps the body visible underneath.
PduiWidget* pdui_overlay(PduiArena* arena, PduiWidget* body, PduiWidget* dialog,
    PduiAlignment alignment, LCDColor scrim, int has_scrim);

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

typedef struct {
    PDTextAlignment align; // center and right fill the available width
    int tracking; // extra px between letters
    int leading; // extra px between lines
} PduiTextStyle;

// [Text] One line of text.
PduiWidget* pdui_text(PduiArena* arena, const char* text, LCDFont* font);

// [Text + TextStyle] One line of text with alignment and letter spacing.
PduiWidget* pdui_text_styled(
    PduiArena* arena, const char* text, LCDFont* font, PduiTextStyle style);

// [Text(overflow: ellipsis)] One line of text, cut with "..." when too long.
PduiWidget* pdui_text_ellipsis(PduiArena* arena, const char* text, LCDFont* font);

// [Math.tex from flutter_math_fork] A formula in black, from a part of LaTeX.
// docs/latex.md lists the commands. Spaces stay as typed, except one after a
// letter such as \pi. `small` is the font of the raised and lowered parts. Both
// fonts are required. `written` goes from 0 to 1 to write the formula from left
// to right.
PduiWidget* pdui_math(
    PduiArena* arena, const char* tex, LCDFont* font, LCDFont* small, float written);

// [Text(softWrap: true)] Text wrapped to the available width. Keeps '\n' and
// breaks words wider than a line.
PduiWidget* pdui_paragraph(PduiArena* arena, const char* text, LCDFont* font);

// [Text(textAlign:)] Wrapped text with alignment, letter and line spacing.
PduiWidget* pdui_paragraph_styled(
    PduiArena* arena, const char* text, LCDFont* font, PduiTextStyle style);

// [none] One line that scrolls sideways when too long to fit. To move the text,
// raise `shift` each frame.
PduiWidget* pdui_marquee(PduiArena* arena, const char* text, LCDFont* font, float shift);

// [DefaultTextStyle] Sets the font for text further down the tree that has none.
PduiWidget* pdui_default_text_style(PduiArena* arena, LCDFont* font, PduiWidget* child);

// ---------------------------------------------------------------------------
// Images
// ---------------------------------------------------------------------------

// [Image] A bitmap at the bitmap's own size, or scaled when the parent forces another.
PduiWidget* pdui_image(PduiArena* arena, LCDBitmap* bitmap);

// [Transform.flip] A bitmap mirrored on either axis.
PduiWidget* pdui_image_flipped(PduiArena* arena, LCDBitmap* bitmap, LCDBitmapFlip flip);

// [DecorationImage(repeat:)] Repeats a bitmap behind the child. Sizes like
// pdui_colored_box.
PduiWidget* pdui_tiled_image(PduiArena* arena, LCDBitmap* bitmap, PduiWidget* child);

// [DecorationImage(centerSlice:)] Stretches a bitmap behind the child while
// keeping the corners intact. `slice` is the border in bitmap px and also
// insets the child.
PduiWidget* pdui_nine_patch(
    PduiArena* arena, LCDBitmap* bitmap, PduiEdgeInsets slice, PduiWidget* child);

// [Image (animated GIF)] Loops through the frames of a bitmap table. `time`
// is in seconds on a clock you choose.
PduiWidget* pdui_animated_image(PduiArena* arena, LCDBitmapTable* table, float time, float fps);

// [flame_tiled package] A tilemap, scrolled and clipped. Sizes to the whole
// map where there is room.
PduiWidget* pdui_tilemap(PduiArena* arena, LCDTileMap* map, float scroll_x, float scroll_y);

// [video_player package] The frame of a .pdv video at `time` seconds. Decodes
// while building, so leave the video out when hidden. Returns NULL if decoding fails.
PduiWidget* pdui_video(PduiArena* arena, LCDVideoPlayer* player, float time, int loop);

// [video_player package] Advances and shows a video stream. Create the widget
// once per frame. Returns NULL until data arrives.
PduiWidget* pdui_video_stream(PduiArena* arena, LCDStreamPlayer* stream);

#define PDUI_QR_MAX_SIZE 57
#define PDUI_QR_MAX_TEXT 271

typedef struct {
    int size; // modules per side; 0 = empty
    uint8_t modules[(PDUI_QR_MAX_SIZE * PDUI_QR_MAX_SIZE + 7) / 8]; // 1 = black, row-major
} PduiQrCode;

// Encodes up to PDUI_QR_MAX_TEXT bytes. Returns 0 when the text is longer. Too
// slow to run each frame.
int pdui_qr_encode(PduiQrCode* qr, const char* text);

// [qr_flutter package] The largest square QR code that fits, with the white
// border scanners need. Blank when the box is too small.
PduiWidget* pdui_qr_code(PduiArena* arena, const PduiQrCode* qr);

// ---------------------------------------------------------------------------
// Painting effects
// ---------------------------------------------------------------------------

// `bounds` is in px of the drawing target, usually the screen. Drawing is
// clipped to it.
typedef void (*PduiCustomPaintFn)(PlaydateAPI* pd, PduiRect bounds, void* userdata);

// [CustomPaint] Calls your function to draw anything. Fills the available
// space and takes the minimum on an unbounded axis.
PduiWidget* pdui_custom_paint(PduiArena* arena, PduiCustomPaintFn fn, void* userdata);

typedef struct PduiCanvas PduiCanvas;
typedef void (*PduiCanvasFn)(PduiCanvas* canvas, void* userdata);

// [CustomPaint + Canvas] Draws like a p5.js sketch, from (0, 0) at the top
// left. The pdui_canvas_* functions do the drawing. Sizes
// like pdui_custom_paint.
PduiWidget* pdui_canvas(PduiArena* arena, PduiCanvasFn fn, void* userdata);

// [ClipRect] Clips the child to the widget bounds.
PduiWidget* pdui_clip_rect(PduiArena* arena, PduiWidget* child);

// [none] Inverts the child's pixels to highlight a selection.
PduiWidget* pdui_invert_box(PduiArena* arena, PduiWidget* child);

// [ColorFiltered] Paints text and bitmaps with a draw mode, such as
// kDrawModeFillWhite for white text. Filled shapes are unaffected.
PduiWidget* pdui_draw_mode(PduiArena* arena, LCDBitmapDrawMode mode, PduiWidget* child);

// [ShaderMask] Shows the child only where `stencil` is white. With `tile`, the
// stencil repeats. The stencil width must be a multiple of 32. Allocates a bitmap
// the size of the child each frame.
PduiWidget* pdui_stencil(PduiArena* arena, LCDBitmap* stencil, int tile, PduiWidget* child);

// [Visibility] Hides the child. With `maintain_size` the child keeps the
// space but takes no focus or presses.
PduiWidget* pdui_visibility(PduiArena* arena, int visible, int maintain_size, PduiWidget* child);

// [Transform.translate] Draws the child `dx`, `dy` px away. Not clipped.
PduiWidget* pdui_offset_box(PduiArena* arena, float dx, float dy, PduiWidget* child);

// [Transform.rotate / .scale] Rotates the child clockwise in degrees and
// scales the child around the center. Not clipped. Allocates a bitmap the size of
// the child each frame, except at (0, 1, 1).
PduiWidget* pdui_transform(
    PduiArena* arena, float angle, float scale_x, float scale_y, PduiWidget* child);

// Zero-initialize.
typedef struct {
    LCDBitmap* bitmap;
    int version;
    int width;
    int height;
} PduiRepaintCache;

// [RepaintBoundary] Paints the child once into `cache`, then reuses the
// bitmap. Repaints when `version` or the size changes.
PduiWidget* pdui_repaint_boundary(
    PduiArena* arena, PduiRepaintCache* cache, int version, PduiWidget* child);

// Frees the bitmap. The cache can be used again.
void pdui_repaint_cache_free(PduiRepaintCache* cache, PlaydateAPI* pd);

// ---------------------------------------------------------------------------
// Scrolling
//
// Each scrollable takes the offset in px that you keep between frames. After
// pdui_render_frame, clamp it to its *_max_scroll, or use *_reveal_offset for
// the smallest change that shows an item:
//
//     offset += pd->system->getCrankChange();
//     PduiWidget* list = pdui_list_view(&arena, style, offset, items, count);
//     pdui_render_frame(list, pd);
//     offset = fminf(fmaxf(offset, 0.0f), pdui_list_view_max_scroll(list));
//
// The *_builder widgets and pdui_section_view only build visible items, so
// they handle thousands. Their items take presses, but pdui_focus_apply and
// pdui_focus_move skip them: set `focused` in the builder.
// ---------------------------------------------------------------------------

typedef enum {
    PDUI_SCROLLBAR_AUTO, // shown when the content overflows
    PDUI_SCROLLBAR_HIDDEN,
} PduiScrollbarMode;

// Replaces the built-in scrollbar.
typedef void (*PduiScrollbarDraw)(PlaydateAPI* pd, PduiRect track, PduiRect thumb, void* userdata);

// Returns NULL to leave an item out.
typedef PduiWidget* (*PduiItemBuilder)(PduiArena* arena, int index, void* userdata);

typedef struct {
    PduiAxis axis;
    float spacing;
    PduiScrollbarMode scrollbar;
    PduiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
} PduiListViewStyle;

// [ListView] A scrolling list of items of any size.
PduiWidget* pdui_list_view(PduiArena* arena, PduiListViewStyle style, float offset,
    PduiWidget* const* children, int count);
float pdui_list_view_max_scroll(const PduiWidget* list_view);
float pdui_list_view_reveal_offset(const PduiWidget* list_view, int index);

// [ListView.builder] A scrolling list that only builds visible items. Each
// item is `item_extent` px long.
PduiWidget* pdui_list_view_builder(PduiArena* arena, PduiListViewStyle style, float item_extent,
    int item_count, float offset, PduiItemBuilder builder, void* userdata);
float pdui_list_view_builder_max_scroll(const PduiWidget* lvb);
float pdui_list_view_builder_reveal_offset(const PduiWidget* lvb, int index);

typedef struct {
    int cross_count; // columns, or rows when horizontal; 0 = 1
    float main_spacing; // gap along the scroll direction
    float cross_spacing;
    float aspect_ratio; // cell width / height; 0 = 1
    PduiScrollbarMode scrollbar;
    PduiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
    PduiAxis axis; // horizontal fills top to bottom, then right
} PduiGridViewStyle;

// [GridView.count] A scrolling grid.
PduiWidget* pdui_grid_view(PduiArena* arena, PduiGridViewStyle style, float offset,
    PduiWidget* const* children, int count);
float pdui_grid_view_max_scroll(const PduiWidget* grid_view);
float pdui_grid_view_reveal_offset(const PduiWidget* grid_view, int index);

// [GridView.builder] A scrolling grid that only builds visible items.
PduiWidget* pdui_grid_view_builder(PduiArena* arena, PduiGridViewStyle style, int item_count,
    float offset, PduiItemBuilder builder, void* userdata);
float pdui_grid_view_builder_max_scroll(const PduiWidget* gvb);
float pdui_grid_view_builder_reveal_offset(const PduiWidget* gvb, int index);

typedef struct {
    int cross_count; // columns; 0 = 1
    float item_extent; // row height, required
    float header_extent; // 0 = no headers
    float main_spacing; // gap after each row and header
    float cross_spacing;
    int pin_headers; // keep the current header at the top
    PduiScrollbarMode scrollbar;
    PduiScrollbarDraw scrollbar_draw;
    void* scrollbar_userdata;
} PduiSectionViewStyle;

typedef PduiWidget* (*PduiSectionItemBuilder)(
    PduiArena* arena, int section, int index, void* userdata);

// [SliverMainAxisGroup + PinnedHeaderSliver] A vertical list or grid split
// into sections with headers, which only builds what is visible. `counts`
// holds the items per section. `header` receives the section number. Give
// pinned headers an opaque background, since rows scroll under them.
PduiWidget* pdui_section_view(PduiArena* arena, PduiSectionViewStyle style, const int* counts,
    int section_count, float offset, PduiItemBuilder header, PduiSectionItemBuilder item,
    void* userdata);
float pdui_section_view_max_scroll(const PduiWidget* section_view);

// Keeps the item clear of a pinned header. The first row also reveals its
// header.
float pdui_section_view_reveal_offset(const PduiWidget* section_view, int section, int index);

// [SingleChildScrollView] Scrolls one child, such as a Column.
PduiWidget* pdui_single_child_scroll_view(
    PduiArena* arena, PduiAxis axis, float offset, PduiWidget* child);
float pdui_scroll_view_max_scroll(const PduiWidget* scroll_view);

// Optional momentum and easing for an offset. Zero-initialize, call
// pdui_scroll_tick once per frame, and pass `offset` to the widget.
typedef struct {
    float offset;
    float velocity; // px per second
    float target;
    int has_target;
} PduiScrollSim;

void pdui_scroll_by(PduiScrollSim* sim, float delta); // stops any motion
void pdui_scroll_fling(PduiScrollSim* sim, float velocity);
void pdui_scroll_to(PduiScrollSim* sim, float target);
int pdui_scroll_settled(const PduiScrollSim* sim);
float pdui_scroll_tick(PduiScrollSim* sim, float dt, float max_scroll);

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

typedef void (*PduiOnPress)(void* userdata);

// [GestureDetector] Reacts to A while focused. Draws a focus ring behind
// the child, so pad an opaque child by 2 px. See pdui_focus_apply and
// pdui_dispatch_press.
PduiWidget* pdui_button(
    PduiArena* arena, int focused, PduiOnPress on_press, void* userdata, PduiWidget* child);

// [Checkbox] A Button with a checkbox and a label. Flip `checked` in
// `on_toggle`.
PduiWidget* pdui_checkbox(PduiArena* arena, int checked, int focused, PduiOnPress on_toggle,
    void* userdata, PduiWidget* label);

// [Radio] A Button with a radio mark and a label.
PduiWidget* pdui_radio(PduiArena* arena, int selected, int focused, PduiOnPress on_select,
    void* userdata, PduiWidget* label);

typedef void (*PduiOnSelect)(int index, void* userdata);

// [TabBar] A row of Buttons with the active one underlined. Show the matching
// page with pdui_indexed_stack. Takes the font from pdui_default_text_style.
PduiWidget* pdui_tab_bar(PduiArena* arena, const char* const* labels, int count, int active,
    PduiOnSelect on_select, void* userdata);

// [Slider] A bar with a round thumb at `value`, from 0 to 1. You move the
// value and manage the focus; pdui_focus_apply only visits Buttons.
PduiWidget* pdui_slider(PduiArena* arena, float value, int focused);

// [LinearProgressIndicator] A bar filled to `value`, from 0 to 1.
PduiWidget* pdui_progress_bar(PduiArena* arena, float value);

// [CircularProgressIndicator] A rotating ring, 20 px wide. `time` is in
// seconds.
PduiWidget* pdui_spinner(PduiArena* arena, float time);

// [DropdownButton] A settings row showing the current option between arrows.
// You manage the focus, as with pdui_slider.
PduiWidget* pdui_option_selector(PduiArena* arena, const char* label, int focused, LCDFont* font);

// Moves an option index by left/right presses, wrapping around.
int pdui_option_selector_step(int index, int count, PDButtons pushed);

// ---------------------------------------------------------------------------
// Focus and buttons
// ---------------------------------------------------------------------------

// Focuses the index-th reachable Button and no other. Returns how many
// are reachable: hidden pages and the body behind a dialog are not. Call it
// after building the tree and before pdui_render_frame.
int pdui_focus_apply(PduiWidget* root, int index);

// Returns the index of the nearest Button in the direction pressed, or `index`
// when there is none. Call it after pdui_render_frame, and pass the result to
// pdui_focus_apply on the next frame.
int pdui_focus_move(PduiWidget* root, int index, PDButtons dir);

// Runs the focused Button's callback when `pushed` contains A. Returns 1 if
// one ran. Call it after pdui_render_frame.
int pdui_dispatch_press(const PduiWidget* root, PDButtons pushed);

// Zero-initialize one per button.
typedef struct {
    int frames;
} PduiRepeat;

// Key repeat for a held button: returns 1 on the frames that count as a press.
// Timed for 50 fps.
int pdui_repeat_step(PduiRepeat* r, int held);

// Zero-initialize one per control.
typedef struct {
    float degrees;
} PduiCrankTicks;

// Turns crank motion into signed steps. Call it each frame with
// getCrankChange().
int pdui_crank_ticks(PduiCrankTicks* state, float crank_change, int ticks_per_revolution);

// ---------------------------------------------------------------------------
// Text entry
//
// The C API has no system keyboard, so pdui draws one.
// ---------------------------------------------------------------------------

typedef struct {
    char* text; // your buffer, always NUL-terminated
    size_t capacity; // bytes, including the NUL
    size_t len;
    int row; // highlighted key
    int col;
    int shift;
} PduiKeyboardState;

typedef enum {
    PDUI_KEYBOARD_IDLE,
    PDUI_KEYBOARD_CHANGED, // the text was edited
    PDUI_KEYBOARD_SUBMIT, // ok was pressed
} PduiKeyboardEvent;

// Text already in `buffer` can be edited.
void pdui_keyboard_init(PduiKeyboardState* state, char* buffer, size_t capacity);

// Applies one frame of presses: the d-pad moves, A types, B deletes. Give the
// keyboard all input while it is open.
PduiKeyboardEvent pdui_keyboard_handle(PduiKeyboardState* state, PDButtons pushed);

// [none] An on-screen keyboard with letters, digits and symbols, 119 px tall.
PduiWidget* pdui_keyboard(PduiArena* arena, const PduiKeyboardState* state, LCDFont* font);

typedef struct {
    PduiKeyboardState kb;
    int editing; // the keyboard is open
    PduiRepeat rep_left;
    PduiRepeat rep_right;
    PduiRepeat rep_up;
    PduiRepeat rep_down;
} PduiTextFieldState;

void pdui_text_field_init(PduiTextFieldState* state, char* buffer, size_t capacity);

// Call each frame before building the tree. While `editing`, and on the
// frame this returns SUBMIT, ignore the buttons yourself: the A that closes
// the keyboard would reopen it.
PduiKeyboardEvent pdui_text_field_handle(
    PduiTextFieldState* state, PDButtons current, PDButtons pushed);

// [TextField] A Button showing the text, or `placeholder` when empty. Pressing
// the field opens the keyboard.
PduiWidget* pdui_text_field(PduiArena* arena, PduiTextFieldState* state, const char* placeholder,
    int focused, LCDFont* font);

// [none] The keyboard for a TextField. Returns NULL while closed, so the
// keyboard can stay the last child of a Stack.
PduiWidget* pdui_text_field_keyboard(
    PduiArena* arena, const PduiTextFieldState* state, LCDFont* font);

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

// 1 when the player has turned on Reduce Flashing.
int pdui_reduce_flashing(void);

// Whether something blinking is visible now. Always 1 with Reduce Flashing on.
int pdui_blink_on(float time, float on_seconds, float off_seconds);

// Must outlive the menu item.
typedef struct {
    PDMenuItem* item;
    int* value;
} PduiMenuBinding;

// Add a system menu item that keeps *value up to date. Return 0 when the menu
// is full (three items).
int pdui_menu_bind_checkmark(PduiMenuBinding* binding, const char* title, int* value);
int pdui_menu_bind_options(
    PduiMenuBinding* binding, const char* title, const char** options, int count, int* value);

// Shows a tree beside the system menu. Call it on kEventPause. The menu
// covers the right half, and unpainted areas are transparent.
void pdui_set_menu_image(PduiWidget* root, int x_offset);

// Looks `key` up in the game's .strings file. Returns `key` when missing.
const char* pdui_tr(PduiArena* arena, const char* key);

// [none] A "use the crank" bubble for the right edge of the screen. Display
// the bubble while isCrankDocked(). A NULL label shows only the crank. Takes the font from
// pdui_default_text_style.
PduiWidget* pdui_crank_indicator(PduiArena* arena, const char* label, float time);

// [none] The local time, in 12- or 24-hour format as set on the device.
PduiWidget* pdui_clock(PduiArena* arena, LCDFont* font);

// [battery_plus package] A battery icon with the charge level.
PduiWidget* pdui_battery(PduiArena* arena);

// [connectivity_plus package] A Wi-Fi icon, struck through when offline.
PduiWidget* pdui_wifi(PduiArena* arena);

// [games_services package] Rows of rank, name and score, with `player`
// highlighted. NULL scores show a spinner.
PduiWidget* pdui_leaderboard(
    PduiArena* arena, const PDScoresList* scores, const char* player, float time, LCDFont* font);

// ---------------------------------------------------------------------------
// Async
//
// Data that arrives later. The tree is rebuilt each frame, so a new value
// shows without any call to rebuild. docs/async.md has examples.
// ---------------------------------------------------------------------------

typedef enum {
    PDUI_ASYNC_WAITING, // the state of a zeroed snapshot
    PDUI_ASYNC_DATA,
    PDUI_ASYNC_ERROR,
} PduiAsyncState;

typedef struct {
    PduiAsyncState state;
    const void* data; // the last value, also while waiting for the next or after an error
    const char* error; // NULL unless `state` is PDUI_ASYNC_ERROR
} PduiSnapshot;

// Call these when a result arrives, any number of times. The pointers are kept,
// so the data and the message must live on.
void pdui_snapshot_set(PduiSnapshot* snapshot, const void* data);
void pdui_snapshot_fail(PduiSnapshot* snapshot, const char* error);

typedef PduiWidget* (*PduiAsyncBuilderFn)(
    PduiArena* arena, const PduiSnapshot* snapshot, void* userdata);

// [FutureBuilder / StreamBuilder] Builds the child from the latest snapshot.
// `fn` checks `snapshot->state` and returns a widget for waiting, data or
// error. A NULL snapshot counts as waiting.
PduiWidget* pdui_async_builder(
    PduiArena* arena, const PduiSnapshot* snapshot, PduiAsyncBuilderFn fn, void* userdata);

typedef enum {
    PDUI_PERMISSION_UNKNOWN, // not asked yet
    PDUI_PERMISSION_ASKING, // the player has not answered yet
    PDUI_PERMISSION_GRANTED,
    PDUI_PERMISSION_DENIED,
} PduiPermission;

// [permission_handler package] Asks the player for access to a server over
// HTTPS and keeps `permission` up to date. A parent domain covers all of the
// subdomains. NULL covers all servers. The Playdate shows `purpose` in the
// question and remembers the answer. `permission` must live until then.
void pdui_request_network(PduiPermission* permission, const char* server, const char* purpose);

// [permission_handler package] Asks the player for access to the microphone
// and keeps `permission` up to date, like pdui_request_network.
void pdui_request_microphone(PduiPermission* permission, const char* purpose);

typedef struct {
    const char* purpose; // shown when the Playdate asks for permission; may be NULL
    int max_size; // bytes; a longer response is an error. 0 = 64 KB
    PduiSnapshot snapshot; // `data` is the response as a string
    int size; // of `snapshot.data`, in bytes
    // Private.
    const char* server;
    const char* path;
    HTTPConnection* connection;
    char* data;
    char* body;
    int received;
    int loading;
    char message[32];
} PduiFetch;

// [http package] Gets https://server/path into `fetch->snapshot`, asking for
// permission first when needed. Call once, not each frame. Calling again
// starts over. The old data stays until the new data arrives. Up to four
// can load at once. `fetch`, `server` and `path` must live until the end.
void pdui_fetch(PduiFetch* fetch, const char* server, const char* path);

// Stops a request and frees the data.
void pdui_fetch_free(PduiFetch* fetch);

// ---------------------------------------------------------------------------
// Canvas
//
// The p5.js drawing functions, for a PduiCanvasFn. Shapes start out filled
// white with a 1 px black outline. Angles are in degrees, clockwise.
// ---------------------------------------------------------------------------

#define PDUI_CANVAS_STACK 8 // nested pushes
#define PDUI_CANVAS_MAX_POINTS 64 // per polygon

typedef struct {
    float xx, xy, yx, yy, dx, dy; // x' = xx * x + yx * y + dx
    LCDPattern fill;
    LCDColor stroke;
    float stroke_width;
    int has_fill;
    int has_stroke;
} PduiCanvasState;

struct PduiCanvas {
    float width;
    float height;
    PlaydateAPI* pd;
    PduiCanvasState state;
    PduiCanvasState saved[PDUI_CANVAS_STACK];
    int depth;
};

// `level` is a dither from 0 (white) to 1 (black).
void pdui_canvas_fill(PduiCanvas* c, float level);
void pdui_canvas_no_fill(PduiCanvas* c);
void pdui_canvas_stroke(PduiCanvas* c, LCDColor color, float width);
void pdui_canvas_no_stroke(PduiCanvas* c);

// Save and restore the style and the transform.
void pdui_canvas_push(PduiCanvas* c);
void pdui_canvas_pop(PduiCanvas* c);
void pdui_canvas_translate(PduiCanvas* c, float x, float y);
void pdui_canvas_rotate(PduiCanvas* c, float degrees);
void pdui_canvas_scale(PduiCanvas* c, float x, float y);

void pdui_canvas_point(PduiCanvas* c, float x, float y);
void pdui_canvas_line(PduiCanvas* c, float x1, float y1, float x2, float y2);
void pdui_canvas_rect(PduiCanvas* c, float x, float y, float width, float height);
void pdui_canvas_triangle(
    PduiCanvas* c, float x1, float y1, float x2, float y2, float x3, float y3);
// Circles, ellipses and arcs are placed by their center, and sized by diameter.
void pdui_canvas_circle(PduiCanvas* c, float x, float y, float diameter);
void pdui_canvas_ellipse(PduiCanvas* c, float x, float y, float width, float height);
// A pie slice from `start` to `stop`. 0 points right. Only the curve is stroked.
void pdui_canvas_arc(
    PduiCanvas* c, float x, float y, float width, float height, float start, float stop);
// A closed shape from `count` x, y pairs. Points past PDUI_CANVAS_MAX_POINTS
// are left out:
//   pdui_canvas_polygon(c, (float[]){ 0, 0, 20, 0, 10, 15 }, 3);
void pdui_canvas_polygon(PduiCanvas* c, const float* xy, int count);
// An open line through `count` x, y pairs, without a limit on the points.
// `drawn` goes from 0 to 1 to draw the line bit by bit.
void pdui_canvas_path(PduiCanvas* c, const float* xy, int count, float drawn);

// Draws a formula with its middle at x, y, to label a drawing. See pdui_math.
// The transform moves the formula, but does not turn or scale it.
void pdui_canvas_math(
    PduiCanvas* c, const char* tex, float x, float y, LCDFont* font, LCDFont* small, float written);

// ---------------------------------------------------------------------------
// Numbers
//
// docs/p5-utils.md lists the p5.js name of each.
// ---------------------------------------------------------------------------

static inline float pdui_clampf(float value, float low, float high) {
    return (value < low) ? low : (value > high) ? high : value;
}

static inline int pdui_clampi(int value, int low, int high) {
    return (value < low) ? low : (value > high) ? high : value;
}

// Moves `value` from the range a..b to c..d. Goes past the ends when `value`
// does. Returns c when a == b.
static inline float pdui_mapf(float value, float a, float b, float c, float d) {
    return (a == b) ? c : c + (d - c) * (value - a) / (b - a);
}

static inline float pdui_distf(float x1, float y1, float x2, float y2) {
    return sqrtf((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));
}

static inline float pdui_radians(float degrees) {
    return degrees * 0.017453293f;
}

// Travels back and forth over 0..range as `distance` grows.
static inline float pdui_ping_pongf(float distance, float range) {
    if (range <= 0.0f)
        return 0.0f;

    return range - fabsf(fmodf(fabsf(distance), 2.0f * range) - range);
}

// Eases from 0 to 1 and back, once per `period`.
static inline float pdui_wavef(float time, float period) {
    return 0.5f - 0.5f * cosf(time * 6.2831853f / period);
}

// Repeatable random numbers. The first `state` is the seed: PduiRandom r = { 42 };
typedef struct {
    uint32_t state;
} PduiRandom;

// From `min` up to, but not including, `max`.
float pdui_randomf(PduiRandom* r, float min, float max);

// Smooth noise from 0 to 1. Nearby points get similar values.
float pdui_noise2f(float x, float y);

// ---------------------------------------------------------------------------
// Sound
//
// Notes, scales, chords and a metronome in the style of Overtone, played by
// the SDK's synths. Notes are MIDI numbers, and 60 is C4. docs/sound.md has
// examples.
// ---------------------------------------------------------------------------

// The MIDI number of a note. Reads names like "C4", "F#3" and "Bb-1". Returns -1 for anything else.
int pdui_note(const char* name);

typedef enum {
    PDUI_SCALE_MAJOR,
    PDUI_SCALE_MINOR,
    PDUI_SCALE_MAJOR_PENTATONIC,
    PDUI_SCALE_MINOR_PENTATONIC,
    PDUI_SCALE_BLUES,
    PDUI_SCALE_DORIAN,
    PDUI_SCALE_CHROMATIC,
} PduiScale;

// The note `degree` steps up the scale. 0 is the root. Any degree works: past
// the end continues an octave up, while negative ones go down.
int pdui_scale_note(int root, PduiScale scale, int degree);

#define PDUI_CHORD_MAX 4 // notes

typedef enum {
    PDUI_CHORD_MAJOR,
    PDUI_CHORD_MINOR,
    PDUI_CHORD_DIMINISHED,
    PDUI_CHORD_AUGMENTED,
    PDUI_CHORD_SUS2,
    PDUI_CHORD_SUS4,
    PDUI_CHORD_MAJOR7,
    PDUI_CHORD_MINOR7,
    PDUI_CHORD_DOMINANT7,
} PduiChord;

// Fills `notes` with the MIDI numbers of a chord and returns how many there are.
int pdui_chord_notes(int notes[PDUI_CHORD_MAX], int root, PduiChord chord);

typedef struct {
    SoundWaveform waveform;
    float attack; // seconds
    float decay; // seconds, from full volume to `sustain`
    float sustain; // 0 to 1
    float release; // seconds
    int voices; // notes at once; 0 = 4
} PduiInstrumentStyle;

// Makes an instrument with dedicated synths, on the default channel. Create
// each one once, at startup. Returns NULL when out of memory.
PDSynthInstrument* pdui_instrument(PduiInstrumentStyle style);

// Plays a chord. `volume` is from 0 to 1. `when` is in SDK sound time: 0 = now.
void pdui_play_chord(PDSynthInstrument* instrument, int root, PduiChord chord, float volume,
    float seconds, uint32_t when);

// Keeps time by the sound clock, so beats stay even when frames do not. Set
// `bpm`, which may change at any time.
typedef struct {
    float bpm;
    uint32_t next;
    int running;
} PduiMetronome;

// Hands out the beats of a metronome. Call in a loop each frame. Returns 1 for
// each beat that is due soon, with the time to play the beat in `when`:
//   uint32_t when;
//   while (pdui_metronome_next(&metronome, &when))
//       pdui_play_chord(piano, 60, PDUI_CHORD_MAJOR, 0.5f, 0.2f, when);
int pdui_metronome_next(PduiMetronome* m, uint32_t* when);

// ---------------------------------------------------------------------------
// Animation helpers
// ---------------------------------------------------------------------------

// A fixed-duration timer. Tick it once per frame:
//   pdui_anim_start(&a, 0.25f);
//   float t = pdui_ease_out_cubic(pdui_anim_tick(&a, dt));
//   position = pdui_lerpf(from, to, t);
typedef struct {
    float elapsed;
    float duration;
} PduiAnim;

static inline void pdui_anim_start(PduiAnim* a, float duration) {
    a->elapsed = 0.0f;
    a->duration = duration;
}

static inline int pdui_anim_done(const PduiAnim* a) {
    return a->elapsed >= a->duration;
}

// Returns progress from 0 to 1.
static inline float pdui_anim_tick(PduiAnim* a, float dt) {
    a->elapsed += dt;

    if (a->duration <= 0.0f || a->elapsed >= a->duration) {
        a->elapsed = a->duration;
        return 1.0f;
    }

    return a->elapsed / a->duration;
}

// The progress, from 0 to 1, of a step that begins at `start` and takes `seconds`.
// Makes a scene that depends only on `time`, so it can pause and run backwards:
//   radius = pdui_lerpf(0, 60, pdui_ease_in_out_quad(pdui_progress(time, 2, 1)));
static inline float pdui_progress(float time, float start, float seconds) {
    if (time <= start)
        return 0.0f;

    return (time - start >= seconds) ? 1.0f : (time - start) / seconds;
}

static inline float pdui_lerpf(float from, float to, float t) {
    return from + (to - from) * t;
}

// Easing curves, from 0 to 1.
static inline float pdui_ease_in_quad(float t) {
    return t * t;
}
static inline float pdui_ease_out_quad(float t) {
    return t * (2.0f - t);
}
static inline float pdui_ease_in_out_quad(float t) {
    return (t < 0.5f) ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
}
static inline float pdui_ease_out_cubic(float t) {
    float u = 1.0f - t;

    return 1.0f - u * u * u;
}
static inline float pdui_ease_out_back(float t) { // overshoots
    float u = t - 1.0f;

    return 1.0f + u * u * (2.70158f * u + 1.70158f);
}

static inline float pdui_ease_in_cubic(float t) {
    return t * t * t;
}
static inline float pdui_ease_in_quart(float t) {
    return t * t * t * t;
}
static inline float pdui_ease_in_quint(float t) {
    return t * t * t * t * t;
}
static inline float pdui_ease_in_sine(float t) {
    return 1.0f - cosf(t * 1.5707963f);
}
static inline float pdui_ease_in_expo(float t) {
    return (t <= 0.0f) ? 0.0f : exp2f(10.0f * (t - 1.0f));
}
static inline float pdui_ease_in_circ(float t) {
    return 1.0f - sqrtf((t < 1.0f) ? 1.0f - t * t : 0.0f);
}
static inline float pdui_ease_in_back(float t) { // dips below 0
    return t * t * (2.70158f * t - 1.70158f);
}
static inline float pdui_ease_in_elastic(float t) {
    if (t <= 0.0f || t >= 1.0f)
        return (t <= 0.0f) ? 0.0f : 1.0f;

    return -exp2f(10.0f * (t - 1.0f)) * sinf((t - 1.075f) * 20.943951f);
}
static inline float pdui_ease_out_bounce(float t) {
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

// Derive the other forms of any pdui_ease_in_* curve:
//   pdui_ease_out(pdui_ease_in_expo, t)      fast start, slow end
//   pdui_ease_in_out(pdui_ease_in_expo, t)   slow at both ends
//   pdui_ease_out_in(pdui_ease_in_expo, t)   slow in the middle
typedef float (*PduiEaseFn)(float t);

static inline float pdui_ease_out(PduiEaseFn ease_in, float t) {
    return 1.0f - ease_in(1.0f - t);
}
static inline float pdui_ease_in_out(PduiEaseFn ease_in, float t) {
    return (t < 0.5f) ? 0.5f * ease_in(2.0f * t) : 1.0f - 0.5f * ease_in(2.0f - 2.0f * t);
}
static inline float pdui_ease_out_in(PduiEaseFn ease_in, float t) {
    return (t < 0.5f) ? 0.5f * pdui_ease_out(ease_in, 2.0f * t)
                      : 0.5f + 0.5f * ease_in(2.0f * t - 1.0f);
}
static inline float pdui_ease_in_bounce(float t) {
    return 1.0f - pdui_ease_out_bounce(1.0f - t);
}

#ifdef __cplusplus
}
#endif

#endif // PDUI_H
