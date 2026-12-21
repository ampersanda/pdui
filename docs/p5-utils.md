# Proposal: p5.js-style helpers

Nothing has been implemented yet. The goal is to make `pdui_custom_paint` and game
code as quick to write as a [p5.js](https://p5js.org/reference/) or Processing
sketch. p5 behavior was checked against its reference.

**Recommendation:** since the demo already writes most of step 1 by hand, add it
now. Add step 2 if you want to draw sketches. Step 3 can wait until a game
requires it.

## Step 1: numbers

Small `static inline` functions in `pdui.h`, beside `pdui_lerpf`.

| p5.js | Proposed | Notes |
|---|---|---|
| `constrain(n, low, high)` | `pdui_clampf`, `pdui_clampi` | `pdui_clampf` exists, but only inside the library. The demo writes it by hand in three files |
| `map(v, a, b, c, d)` | `pdui_mapf(v, a, b, c, d)` | Not clamped, like p5. Returns `c` when `a == b`, where p5 divides by zero |
| `norm(v, a, b)` | none | `pdui_mapf(v, a, b, 0, 1)` |
| `lerp(a, b, t)` | `pdui_lerpf` | Exists |
| `dist(x1, y1, x2, y2)` | `pdui_distf` | |
| `radians(deg)` | `pdui_radians(deg)` | For the crank. `page_scene.c` has the constant typed in |
| none | `pdui_ping_pongf(distance, range)` | Back and forth over `[0, range]`. `standby.c` has it as `bounce` |
| none | `pdui_wavef(time, period)` | 0 to 1 and back, smoothly. `catalog.c` has it as `wave` |

```c
float x = pdui_ping_pongf(time * 70.0f, 288.0f);       // the standby logo
float level = pdui_mapf(crank_angle, 0, 360, 0, 1);    // crank to dither level
```

## Step 2: a canvas

`pdui_custom_paint` gives you screen coordinates and the raw SDK, so each shape
needs `bounds.x +`, integer casts, and a color argument. A canvas begins at
(0, 0) and remembers the style, like p5.

```c
static void face(PduiCanvas* c, void* userdata) {
    pdui_canvas_translate(c, c->width / 2, c->height / 2);
    pdui_canvas_rotate(c, *(float*)userdata);
    pdui_canvas_fill(c, 0.25f);          // dither level: 0 white, 1 black
    pdui_canvas_stroke(c, kColorBlack, 2);
    pdui_canvas_circle(c, 0, 0, 80);     // center and diameter, like p5
    pdui_canvas_fill(c, 1.0f);
    pdui_canvas_circle(c, -16, -10, 10);
    pdui_canvas_circle(c, 16, -10, 10);
}

pdui_canvas(arena, face, &angle);
```

| p5.js | Proposed | Built on |
|---|---|---|
| `fill`, `noFill` | `pdui_canvas_fill`, `_no_fill` | dither patterns |
| `stroke`, `strokeWeight`, `noStroke` | `pdui_canvas_stroke`, `_no_stroke` | line width |
| `line`, `point` | `_line`, `_point` | `drawLine`, `setPixel` |
| `rect`, `circle`, `ellipse`, `arc`, `triangle` | same names | `fillRect`, `fillEllipse`, `fillTriangle` |
| `beginShape`, `vertex`, `endShape` | `_polygon(c, points, count)` | `fillPolygon`: C has array literals, so one call is enough |
| `push`, `pop`, `translate`, `rotate`, `scale` | same names | a 2x3 matrix, fixed stack of 8 |

- Functions take the canvas, with no hidden "current canvas". The long
  prefix avoids `pdui_text`, `pdui_image` and `pdui_wrap`, which are widgets.
- Rectangles and ellipses turn into polygons when rotated. The SDK cannot rotate them.
- Text and bitmaps do not rotate. `pdui_transform` already does that.

## Step 3: randomness

| p5.js | Proposed | Notes |
|---|---|---|
| `randomSeed`, `random(min, max)` | `PduiRandom`, `pdui_randomf(&r, min, max)` | You own the state, so replays repeat exactly |
| `noise(x, y)` | `pdui_noise2f(x, y)` | Smooth, 0 to 1. Needs timing on the device before it runs per pixel |

## Not proposed

| p5.js | Why |
|---|---|
| `setup`, `draw`, `frameRate` | the SDK's `kEventInit`, update callback and `setRefreshRate` |
| `keyIsDown`, `mouseX` | `getButtonState`, `pdui_repeat_step`, `pdui_crank_ticks` |
| `text`, `image`, `textAlign` | already widgets |
| `color`, `lerpColor`, `blendMode` | the screen is 1-bit |
| `createVector` | two floats are enough so far |
| WebGL, DOM, shaders | not on a Playdate. The demo's `p3d.c` draws 3D |
