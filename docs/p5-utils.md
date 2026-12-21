# p5.js names in pdui

For people who know [p5.js](https://p5js.org/reference/) or Processing. All of
these are in `pdui.h`.

```c
static void face(PduiCanvas* c, void* userdata) {
    pdui_canvas_translate(c, c->width / 2, c->height / 2);
    pdui_canvas_rotate(c, *(float*)userdata);
    pdui_canvas_circle(c, 0, 0, 80); // white with a black outline, like p5
    pdui_canvas_fill(c, 1.0f);
    pdui_canvas_circle(c, -16, -10, 10);
    pdui_canvas_circle(c, 16, -10, 10);
}

pdui_canvas(arena, face, &angle); // a widget, for anywhere in the tree
```

## Drawing

| p5.js | pdui | Differences |
|---|---|---|
| `fill`, `noFill` | `pdui_canvas_fill`, `pdui_canvas_no_fill` | Takes a dither level: 0 is white, 1 is black |
| `stroke`, `strokeWeight`, `noStroke` | `pdui_canvas_stroke`, `pdui_canvas_no_stroke` | Color and width in one call |
| `push`, `pop` | `pdui_canvas_push`, `pdui_canvas_pop` | Up to 8 deep |
| `translate`, `rotate`, `scale` | `pdui_canvas_translate`, `_rotate`, `_scale` | Degrees, not radians |
| `point`, `line`, `rect`, `triangle` | `pdui_canvas_point`, `_line`, `_rect`, `_triangle` | |
| `circle`, `ellipse`, `arc` | `pdui_canvas_circle`, `_ellipse`, `_arc` | Degrees, not radians |
| `beginShape`, `vertex`, `endShape` | `pdui_canvas_polygon` | One call with all the points, up to 64 |
| `beginShape`, `endShape` for an open line | `pdui_canvas_path` | Any number of points, and can be drawn bit by bit |
| `text`, `image` | the `pdui_text` and `pdui_image` widgets | Put them over the canvas with `pdui_stack` |

Upright shapes are fastest. Rotated rectangles and ellipses are drawn as polygons.

## Numbers

| p5.js | pdui | Differences |
|---|---|---|
| `constrain` | `pdui_clampf`, `pdui_clampi` | |
| `map` | `pdui_mapf` | |
| `norm(v, a, b)` | `pdui_mapf(v, a, b, 0, 1)` | |
| `lerp` | `pdui_lerpf` | |
| `dist` | `pdui_distf` | |
| `radians` | `pdui_radians` | |
| `randomSeed`, `random` | `PduiRandom r = { seed }`, `pdui_randomf(&r, min, max)` | You keep the state, so a replay repeats exactly |
| `noise` | `pdui_noise2f` | A single octave. Add a few at different scales for detail |
| none | `pdui_ping_pongf` | Back and forth over a range, for bouncing |
| none | `pdui_wavef` | From 0 to 1 and back, smoothly |

`setup`, `draw`, `mouseX` and the like have no counterpart: use the SDK's
`kEventInit`, update callback and `getButtonState`.
