# playdate-ui-toolkit (pui)

Flutter-style declarative UI toolkit for the Playdate, in C.

## Concept

Like Flutter, the widget tree is an immutable *description* rebuilt every
frame; layout follows the box protocol (**constraints flow down, sizes flow
up**), then a single paint pass draws the tree.

```c
PuiWidget* root =
    pui_sized_box(&arena, 240.0f, 200.0f,
        pui_colored_box(&arena, kColorBlack,
            pui_sized_box(&arena, 80.0f, 80.0f,
                pui_colored_box(&arena, kColorWhite, NULL))));

pui_render_frame(root, pd);
```

## Widgets

| Widget | Flutter equivalent | Behavior |
| --- | --- | --- |
| `pui_sized_box(arena, w, h, child)` | `SizedBox` | Tightens constraints to `w`/`h` (clamped by the parent). `PUI_UNSET` leaves an axis alone. |
| `pui_colored_box(arena, color, child)` | `ColoredBox` | Fills its bounds with an `LCDColor`, sizes to its child (or smallest allowed size without one). |
| `pui_padding(arena, insets, child)` | `Padding` | Deflates constraints by `PuiEdgeInsets`, offsets the child by `(left, top)`, sizes to child + insets. `pui_padding_all()` is the uniform shorthand; `pui_edge_insets_symmetric()` builds h/v insets. |
| `pui_fractionally_sized_box(arena, wf, hf, child)` | `FractionallySizedBox` | Gives the child a tight constraint of `factor * available extent` per set axis (`PUI_UNSET` passes through). Child is top-left anchored (wrap in `pui_align` to position it). |
| `pui_row(arena, style, children, count)` | `Row` | Lays children out horizontally; unbounded main axis for children, `PuiFlexStyle` controls main/cross alignment, main-axis size, and `spacing`. Pair with `pui_expanded` / `pui_flexible` for flex factors. |
| `pui_column(arena, style, children, count)` | `Column` | Same as `pui_row`, vertical axis. |
| `pui_wrap(arena, spacing, run_spacing, children, count)` | `Wrap` | Horizontal flow; items wrap into a new run when the incoming max width is exceeded. Runs are top-left aligned. |
| `pui_flex(arena, axis, style, children, count)` | `Flex` | Generalized Row/Column with an explicit `PuiAxis`. |
| `pui_expanded(arena, flex, child)` | `Expanded` | Inside a Row/Column: claims `flex` shares of the leftover main-axis space and fills them exactly. Needs a bounded main axis (treated as a plain child otherwise). |
| `pui_flexible(arena, flex, child)` | `Flexible` | Like `pui_expanded`, but the share is only an upper bound — the child may be smaller. |
| `pui_align(arena, alignment, child)` | `Align` | Expands to the incoming max on bounded axes (shrink-wraps on unbounded), positions the loosely-constrained child by `PuiAlignment` (0 = start, 0.5 = center, 1 = end per axis — not Flutter's -1..1). |
| `pui_center(arena, child)` | `Center` | `pui_align` with `PUI_ALIGNMENT_CENTER`. |
| `pui_text(arena, text, font)` | `Text` | Single line, measured with `getTextWidth`/`getFontHeight`. The string is not copied and must outlive the frame; for wrapping use `pui_paragraph`, for truncation `pui_text_ellipsis`. Needs `pui_init(pd)` once at startup. |
| `pui_stack(arena, alignment, children, count)` | `Stack` | Children overlap, painted in order (first = bottom). Non-positioned children get loose constraints and sit at `alignment`; sizes to the biggest of them (expands when all are positioned). |
| `pui_positioned(arena, l, t, r, b, child)` | `Positioned` | Pins edges inside a Stack (`PUI_UNSET` = free side); both sides set on an axis makes the extent tight. `pui_positioned_fill()` stretches over the whole Stack. Pass-through outside a Stack. |
| `pui_constrained_box(arena, extra, child)` | `ConstrainedBox` | Enforces `extra` constraints within the incoming ones (parent wins conflicts). `pui_constraints(...)` builds the struct; `PUI_INFINITY` = unbounded max. |
| `pui_decorated_box(arena, decoration, child)` | `DecoratedBox` | Draws `PuiDecoration` — optional fill, border (`border_width`/`border_color`), `corner_radius` — behind its child; sizes like ColoredBox. |
| `pui_list_view(arena, style, offset, children, count)` | `ListView` | Scrolling list along `style.axis` (vertical default): items get a tight cross axis/unbounded main axis; viewport clips and culls off-screen items; built-in scrollbar auto-shows on overflow (`PuiScrollbarMode`, custom `PuiScrollbarDraw`). Scroll offset is caller state — clamp with `pui_list_view_max_scroll()`; for d-pad selection use `pui_list_view_reveal_offset()`. |
| `pui_grid_view(arena, style, offset, children, count)` | `GridView.count` | Vertically scrolling grid with `cross_count` fixed columns; cell size from viewport width and `aspect_ratio`. Same offset/scrollbar/culling model as ListView (`pui_grid_view_max_scroll` / `_reveal_offset`). |
| `pui_button(arena, focused, on_press, userdata, child)` | `GestureDetector` (focus + A) | The interaction base — Playdate has no touch, so gestures = focus + buttons. Draws a focus ring when `focused`; `pui_dispatch_press(root, pushed)` fires the focused button's callback on A. IndexedStack routes presses to the visible page only. |
| `pui_image(arena, bitmap)` | `Image` | Draws an `LCDBitmap*` at natural size (`drawScaledBitmap` when constraints force another size). Bitmap not owned. |
| `pui_default_text_style(arena, font, child)` | `DefaultTextStyle` | Ambient font for descendant `pui_text(…, NULL)`; resolved at layout, nests correctly. |
| `pui_layout_builder(arena, fn, userdata)` | `LayoutBuilder` | Defers building a subtree until constraints are known; the builder callback runs every frame during layout. |
| `pui_repaint_boundary(arena, cache, version, child)` | `RepaintBoundary` | Caches its child's *paint* into an offscreen bitmap; re-renders only when `version` (or the child's size) changes, else blits — turning a whole subtree into one `drawBitmap`. `cache` is caller-owned persistent state (`PuiRepaintCache`, zero-init); free with `pui_repaint_cache_free()`. The biggest per-frame CPU lever for static content. |
| `pui_clip_rect(arena, child)` | `ClipRect` | Clips child painting to its bounds. Clips nest (internal intersecting clip stack). Always rectangular — no ClipRRect on Playdate; use a DecoratedBox border for rounded looks. |
| `pui_aspect_ratio(arena, ratio, child)` | `AspectRatio` | Largest size within constraints at `width/height = ratio`; child gets it tightly. |
| `pui_indexed_stack(arena, index, alignment, children, count)` | `IndexedStack` | Lays out all children, paints only `index`. Cheap page switcher; presses dispatch only to the visible child. |
| `pui_spacer(arena, flex)` | `Spacer` | Empty `Expanded`: eats leftover Row/Column space. |
| `pui_paragraph(arena, text, font)` | `Text` (softWrap) | Multiline text: greedy word wrap against the incoming max width, `\n` respected. Same string-not-copied contract as `pui_text`. |
| `pui_marquee(arena, text, font, shift)` | (Playdate idiom) | Auto-scrolling one-line label for text wider than its box; loops horizontally by `shift` (caller-advanced), clips, draws static when it fits. |
| `pui_dither_box(arena, level, child)` | `Opacity` (1-bit) | Fills with a Bayer ordered-dither pattern, `level` 0..1 (white→black, 17 steps). Sugar over `pui_colored_box` with an `LCDPattern`. |
| `pui_list_view_builder(arena, style, item_extent, item_count, offset, builder, userdata)` | `ListView.builder` | Virtualized list: only viewport-intersecting items are built and laid out, so `item_count` can be thousands. Needs a fixed per-item extent. |
| `pui_nine_patch(arena, bitmap, slice, child)` | (nine-patch) | Bitmap panel with fixed corners: `slice` marks the borders in bitmap px — corners unscaled, edges/center stretch. Insets its child like Padding. |
| `pui_page_view(arena, position, children, count)` | `PageView` | Horizontally sliding pages; each gets the full viewport, placed at `(i - position) * width`. Animate `position` per frame; input goes to the nearest page. |
| `pui_indexed_stack` / `pui_overlay` | `IndexedStack` / dialog layer | (Overlay) paints `body`, then a scrim + `dialog` at `alignment`; while up, the dialog captures all presses and focus. |
| `pui_button(arena, focused, on_press, userdata, child)` | `GestureDetector` | Interaction base (focus + A). Draws a focus ring; `pui_dispatch_press` fires the focused callback. |
| `pui_checkbox` / `pui_radio` | `Checkbox` / `Radio` | Button wrapping `[glyph, gap, label]`; state is caller-owned. |
| `pui_image(arena, bitmap)` | `Image` | Draws an `LCDBitmap` (natural size, or scaled to fit constraints). |
| `pui_default_text_style(arena, font, child)` | `DefaultTextStyle` | Ambient font for descendant `pui_text(…, NULL)`. |
| `pui_layout_builder(arena, fn, userdata)` | `LayoutBuilder` | Builds a subtree once constraints are known; runs every frame during layout. |
| `pui_invert_box(arena, child)` | (1-bit idiom) | Paints its child, then XOR-inverts its own bounds — the classic 1-bit selection highlight (wrap the selected list row; black and white flip). |
| `pui_visibility(arena, visible, maintain_size, child)` | `Visibility` | Visible → returns the child as-is. Hidden + `maintain_size` → laid out (keeps its slot) but never painted; its buttons drop out of focus/press. Hidden without → returns `NULL` (child is gone). |
| `pui_fitted_box(arena, fit, child)` | `FittedBox` | Scales the child into the box per `PuiBoxFit` (`CONTAIN`/`COVER`/`FILL`): measured unconstrained, re-laid-out at the fitted size, centered; COVER overflow is clipped. Resizes rather than pixel-scales (bitmaps scale, text reflows); child is laid out twice. |
| `pui_divider(arena, thickness)` / `pui_vertical_divider` | `Divider` / `VerticalDivider` | Thin black rule filling the incoming width (in a Column) or height (in a Row); `thickness <= 0` means 1px. |
| `pui_slider(arena, value, focused)` | `Slider` | Track + round thumb at `value` 0..1. Purely visual, state caller-owned: move the value on crank/d-pad, pass it back. `focused` fills the thumb (slider focus is caller-managed). Fills the incoming width, 16px tall. |
| `pui_progress_bar(arena, value)` | `LinearProgressIndicator` | Determinate bar, `value` 0..1: rounded 1px outline, black fill growing left→right. Fills the incoming width, 8px tall. |
| `pui_custom_paint(arena, fn, userdata)` | `CustomPaint` | Escape hatch into raw drawing: layout hands `fn` its absolute bounds every frame (clipped); draw anything with `pd->graphics` — canvases, charts, particles, software 3D (the demo's spinning cube). Fills the incoming max on bounded axes. |
| `pui_text_ellipsis(arena, text, font)` | `Text` (ellipsis) | Single line that truncates with "..." when the incoming max width is too small; the cut respects UTF-8 boundaries. Same contract as `pui_text`. |
| `pui_offset_box(arena, dx, dy, child)` | `Transform.translate` | Translates the child's *painting* by (dx, dy) px; layout, size, and focus geometry are unaffected. Drive from a `PuiAnim` for shakes/slide-ins. Not clipped — wrap in ClipRect to contain it. |
| `pui_grid_view_builder(arena, style, item_count, offset, builder, userdata)` | `GridView.builder` | Virtualized grid: only viewport-intersecting rows are built and laid out, so `item_count` can be thousands. Cell size from viewport width + `aspect_ratio`; same offset/scrollbar model (`pui_grid_view_builder_max_scroll` / `_reveal_offset`). |
| `pui_tab_bar(arena, labels, count, active, on_select, userdata)` | `TabBar` | Row of Buttons with a 2px underline under `active`; pressing a tab calls `on_select(index, userdata)` — flip your own state and pair with an IndexedStack. |
| `pui_option_selector(arena, label, focused, font)` | `DropdownButton` (Playdate idiom) | `< value >` settings row showing the current option — no dropdowns on a d-pad device. Index is caller state: step it with `pui_option_selector_step` (wraps) on left/right while focused. Fills the incoming width; focus ring like Button. |
| `pui_keyboard(arena, state, font)` | (Switch-style keyboard) | On-screen keyboard — the C API has no system one. Dark panel, digit row + qwerty + shift/space/del/ok, highlighted key inverted. Modal: feed all input to `pui_keyboard_handle` (d-pad moves, A types, B = backspace, ok = SUBMIT). Shift is a sticky symbol layer, not just caps: uppercase letters plus `!@#$%^&*()` on the digit row, `_ ; : '` on the rest — the caps preview what A will type. `PuiKeyboardState` wraps a caller text buffer (`pui_keyboard_init`). 120px tall — pin to a Stack's bottom. |
| `pui_single_child_scroll_view(arena, axis, offset, child)` | `SingleChildScrollView` | Free-form scrollable: one child on an unbounded main axis (scroll a whole Column/form), viewport fills the incoming max, clips, auto scrollbar on overflow. Offset is caller state — clamp with `pui_scroll_view_max_scroll()` after layout. For long same-shaped item lists prefer ListView. |
| `pui_transform(arena, angle, scale_x, scale_y, child)` | `Transform.rotate` / `.scale` | Rotates (degrees, about the center) and scales the child's *painting*; layout, size, and focus geometry are unaffected. Identity paints through free; anything else renders the child to a temporary bitmap each frame (`drawRotatedBitmap`) — keep transformed subtrees small. Not clipped to the box. |
| `pui_animated_box(arena, state, width, height, dt, child)` | `AnimatedContainer` (size) | Implicitly animated SizedBox: pass the *target* extents each frame and the box eases toward them — change the target and it glides. `PuiAnimatedBoxState` is caller-owned (zero-init); `PUI_UNSET` leaves an axis alone. Compose with DecoratedBox for animated panels. |
| `pui_text_field(arena, state, placeholder, focused, font)` | `TextField` | Bordered field showing the buffer's text (ellipsized), a `_` cursor while editing, or `placeholder` when empty; pressing it opens the modal keyboard. `PuiTextFieldState` (`pui_text_field_init`) bundles the keyboard state + d-pad repeaters; drive it with one `pui_text_field_handle(state, current, pushed)` call per frame and place `pui_text_field_keyboard(...)` in a Stack (NULL when closed). While editing, skip your own dispatch/focus — the keyboard owns input until ok submits. |
| `pui_text_styled(arena, text, font, style)` | `Text` + `TextStyle` | `pui_text` with a `PuiTextStyle`: left/center/right `align` and letter `tracking`. Center/right fill the incoming width. |
| `pui_paragraph_styled(arena, text, font, style)` | `Text(textAlign:)` | `pui_paragraph` with the same style, plus extra line spacing (`leading`). |
| `pui_image_flipped(arena, bitmap, flip)` | `Transform.flip` | `pui_image` mirrored on either axis, at any size. |
| `pui_tiled_image(arena, bitmap, child)` | `DecorationImage(repeat:)` | Repeats a bitmap across the box, behind its child. Sizes like ColoredBox. |
| `pui_draw_mode(arena, mode, child)` | `ColorFiltered` | Paints text and bitmaps with an `LCDBitmapDrawMode`, e.g. `kDrawModeFillWhite` for white text on black. Restores the old mode. |
| `pui_stencil(arena, stencil, tile, child)` | `ShaderMask` | Shows its child only where the stencil bitmap is white. Goes through a temporary bitmap each frame, so keep it small. |
| `pui_section_view(arena, style, counts, section_count, offset, header, item, userdata)` | `SliverMainAxisGroup` + `PinnedHeaderSliver` | Virtualized list or grid split into sections, with optional pinned headers. Scroll with `pui_section_view_max_scroll` / `_reveal_offset`. |
| `pui_animated_image(arena, table, time, fps)` | `Image` (animated GIF) | Loops through an `LCDBitmapTable`. |
| `pui_spinner(arena, time)` | `CircularProgressIndicator` | Rotating three-quarter ring, 20x20. |
| `pui_tilemap(arena, map, scroll_x, scroll_y)` | (flame_tiled package) | A scrolled, clipped window onto an `LCDTileMap`. |
| `pui_video(arena, player, time, loop)` | `VideoPlayer` (video_player package) | Shows a `.pdv` at `time` seconds. Decodes while the tree is built, so leave it out when hidden. |
| `pui_video_stream(arena, stream)` | `VideoPlayer.networkUrl` (video_player package) | Advances and shows an `LCDStreamPlayer`; NULL until data arrives. |
| `pui_qr_code(arena, qr)` | (qr_flutter package) | Draws a `PuiQrCode` made once with `pui_qr_encode(&qr, text)` (up to 271 bytes), with the white border scanners need. |
| `pui_crank_indicator(arena, label, time)` | (CoreLibs crankIndicator) | "Use the crank" bubble. Show it while `isCrankDocked()`. |
| `pui_clock(arena, font)` | (Playdate idiom) | Local time, honoring the 24-hour setting. |
| `pui_battery(arena)` | (battery_plus package) | Battery icon with charge level and charging bolt. |
| `pui_wifi(arena)` | (connectivity_plus package) | Wi-Fi icon, struck through when not connected. |
| `pui_leaderboard(arena, scores, player, time, font)` | (games_services package) | Rank/name/score rows from a `PDScoresList`; a spinner while it is NULL. Inverts the row matching `player`. |

Scrollables clamp with `pui_*_max_scroll()` / reveal a selection with
`pui_*_reveal_offset()` after layout. Focus traversal:
`pui_focus_apply(root, index)` stamps the index-th button in visual order
(IndexedStack/PageView/Overlay walk only the reachable branch), and
`pui_focus_move(root, index, dir)` picks the geometrically nearest button in
a d-pad direction (call after layout, feed the result back to
`pui_focus_apply` next frame — no index bookkeeping in grids/forms). D-pad
key-repeat: `pui_repeat_step(&rep, held)` gives the Playdate-keyboard feel
(initial delay, then acceleration). Scroll feel: `PuiScrollSim` +
`pui_scroll_tick(&sim, dt, max)` adds momentum (`pui_scroll_fling`), direct
crank drag (`pui_scroll_by`), and eased scroll-to-target (`pui_scroll_to`,
pairs with `pui_*_reveal_offset`). Animation: `PuiAnim` +
`pui_anim_tick(&a, dt)` gives 0..1 progress to shape with `pui_ease_*`
curves and `pui_lerpf` (e.g. easing a PageView's `position`); wrap any
`pui_ease_in_*` in `pui_ease_out` / `pui_ease_in_out` / `pui_ease_out_in` for
its other forms. Crank: `pui_crank_ticks(&state, change, per_rev)` turns motion
into steps. Blinking: `pui_blink_on(time, on, off)` stays on when the player
has Reduce Flashing set. System menu: `pui_menu_bind_checkmark` /
`pui_menu_bind_options` tie an item to an int you own, and
`pui_set_menu_image(root, x)` draws the picture beside it. Translations:
`pui_tr(arena, key)` reads the game's `.strings` files. Bitmap
bridge: `pui_render_to_bitmap(root, pd, w, h)` renders a tree into a fresh
caller-owned `LCDBitmap` (sprite-system interop, transition wipes) — not a
per-frame call.

Multi-child constructors take `(children, count)`; use `PUI_CHILDREN(a, b, c)` to
pass an inline list. `NULL` children are dropped, so conditional children
(`flag ? w : NULL`) work.

Defaults differ from Flutter in one place: `cross_axis_alignment` zero-defaults
to `START` (not `CENTER`), so a zero-initialized `PuiFlexStyle` is predictable.

## Performance design

- **Arena allocation** — widgets come from a bump arena (`pui_arena_*`).
  Building a widget costs one aligned pointer increment; `pui_arena_reset()`
  at the top of the frame is O(1) and there is never a `free()`. No heap
  traffic, no fragmentation, tree nodes are contiguous in memory.
- **Tagged unions, not vtables** — dispatch is a `switch` on `PuiWidgetKind`;
  no function-pointer indirection, and the whole widget fits in one small
  struct.
- **Single-precision floats only** — the Playdate's Cortex-M7F has a
  float-only FPU; doubles are software-emulated and slow. All literals carry
  the `f` suffix and the build's `-Wdouble-promotion` keeps it honest.
- **Two passes per frame** — one layout recursion, one paint recursion.
  Constructors and constraint math are branch-light and inline-friendly.

Out-of-memory is safe: constructors return `NULL` when the arena is
exhausted, accept `NULL` children, and `pui_render_frame(NULL, pd)` skips the
frame — size the arena generously (a `PuiWidget` is about 92 bytes on
device, 136 in the Simulator).

## Repo layout

- `src/pui/` — the library: public header `pui.h`, internal shared header
  `pui_internal.h`, and the module sources `pui_core.c`, `pui_boxes.c`,
  `pui_flex.c`, `pui_text.c`, `pui_stack.c`, `pui_scroll.c`, `pui_input.c`,
  `pui_keyboard.c`, `pui_media.c`, `pui_system.c`, `pui_qr.c`.
- `example/main.c` — demo app (ten pages exercising every widget).
- `example/p3d.{h,c}` — a palm-sized three.js used by the demo's 3D page:
  Scene/Mesh/Geometry/Material/Camera over a software pipeline (euler
  rotation, perspective projection, backface culling, painter's-algorithm
  depth sort, dither flat shading).
- `example/netimg.{h,c}` — Image.network for the demo: async fetch over the
  SDK's HTTP API into a caller-owned state machine (permission → loading →
  bitmap/error), decoding a raw 1-bit "P1B" payload
  (`scripts/gen_netimg.py` generates one; serve it with
  `python3 -m http.server 8383` and press *fetch* on page 6's fx tab).
- `docs/` — generator (`generate.py`) + generated API reference (`site/`).
- `docs/sdk-gaps.md` — Playdate SDK features mapped to Flutter names and pui.
- `scripts/lint.sh` — clang-format + clang-tidy.
- `scripts/test.sh` — builds and runs `tests/test_pui.c` on your computer, no
  Simulator needed.

## Using pui in another project

pui is a plain C source library — no build artifact, you compile its sources
into your game.

**1. Copy the sources.** Drop the whole `src/pui/` directory into your
project (13 files: `pui.h`, `pui_internal.h`, and the eleven `pui_*.c`). Only
`pui.h` is public; include it from your code.

**2. Add them to your build.** With the standard Playdate CMake setup, list
the sources and the include dir:

```cmake
file(GLOB PUI_SOURCES src/pui/*.c)
# ... add ${PUI_SOURCES} to your add_executable / add_library call ...
target_include_directories(${PLAYDATE_GAME_NAME} PRIVATE src/pui)
```

(A plain Makefile works too — just add `src/pui/*.c` to your sources and
`-Isrc/pui` to the compile flags. The library needs only the Playdate C_API
and libm; no other dependencies.)

**3. Wire it into your update loop.** One static arena buffer, reset each
frame; build the tree, render it. Minimal `main.c`:

```c
#include "pd_api.h"
#include "pui.h"

#define ARENA_CAPACITY ((size_t)16 * 1024)   // ~170 widgets; size to taste
static uint8_t arena_buffer[ARENA_CAPACITY];
static PuiArena arena;
static LCDFont* font;

static int update(void* userdata) {
    PlaydateAPI* pd = userdata;
    pd->graphics->clear(kColorWhite);
    pui_arena_reset(&arena);              // O(1): free the whole tree

    PuiWidget* root =
        pui_center(&arena,
            pui_padding_all(&arena, 8.0f,
                pui_decorated_box(&arena,
                    (PuiDecoration){ .border_width = 2.0f,
                                     .border_color = kColorBlack,
                                     .corner_radius = 4.0f },
                    pui_padding_all(&arena, 6.0f,
                        pui_text(&arena, "Hello, pui", font)))));

    pui_render_frame(root, pd);           // layout + paint
    return 1;                             // 1 = we drew this frame
}

int eventHandler(PlaydateAPI* pd, PDSystemEvent event, uint32_t arg) {
    (void)arg;
    if (event == kEventInit) {
        const char* err = NULL;
        font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
        pui_init(pd);                     // needed before Text/Image measuring
        pui_arena_init(&arena, arena_buffer, ARENA_CAPACITY);
        pd->system->setUpdateCallback(update, pd);
    }
    return 0;
}
```

**Rules of the road:**

- Rebuild the whole tree every frame from the arena — never keep a widget
  pointer across frames (the arena is reset). *Persistent* state (scroll
  offsets, selection indices, `PuiRepaintCache`) lives in your own variables
  and is passed back in each frame.
- Strings and bitmaps are **not copied** — `pui_text(...)` / `pui_image(...)`
  borrow the pointer, so it must stay alive until `pui_render_frame` returns
  (a `static`/global buffer or a string literal is fine).
- Input is your loop's job: read `getButtonState`, move your selection/scroll
  ints, then call `pui_focus_apply` / `pui_dispatch_press` on the built tree
  (see `example/main.c`).
- If the arena runs out mid-build, constructors return `NULL`, which
  propagates safely to the root and skips the frame — bump `ARENA_CAPACITY`
  if you see dropped frames.

The full [API reference](docs/site/index.html) (open `docs/site/index.html`)
lists every widget; regenerate it with `python3 docs/generate.py`.

## Build (this repo's demo)

Requires the [Playdate SDK](https://play.date/dev/) with `PLAYDATE_SDK_PATH`
set.

```sh
# Simulator
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
open pui_demo.pdx

# Device
cmake -B build-device -DCMAKE_TOOLCHAIN_FILE=$PLAYDATE_SDK_PATH/C_API/buildsupport/arm.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-device
```
