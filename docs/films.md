# Explanation films

Films that explain an idea with moving shapes and formulas, in the style of
[Manim](https://www.manim.community), but in C and playable on a Playdate.
[`example/film.c`](../example/film.c) explains the volume of a sphere:

![The film cuts a sphere in half. Next to the half stands a cylinder with a cone carved out. Cut both at the same height and the areas match, so both have the volume two thirds pi r cubed. Two halves make four thirds pi r cubed.](films/sphere.gif)

[`films/sphere.mp4`](films/sphere.mp4) has sound. Each part has its own chord, and
the note of the cut is as high as the cut itself.

On the Playdate, turn the crank to move through the film. A pauses, and B
starts over.

## Manim names in pdui

| Manim | pdui |
|---|---|
| `Create` | `pdui_canvas_path`, with `drawn` from 0 to 1 |
| `MathTex`, `Write` | `pdui_math`, with `written` from 0 to 1. [Which LaTeX works](latex.md) |
| `run_time`, `rate_func` | `pdui_progress` for the time, inside a `pdui_ease_*` curve |
| `MoveToTarget`, `ValueTracker` | `pdui_lerpf` between two numbers |
| `FadeIn` | `pdui_dither_box`, or showing the widget from a certain time |
| `Text` | `pdui_text` |
| Labels on a drawing | `pdui_canvas_math` |
| `add_sound` | `pdui_instrument`, `pdui_play_chord` and the rest of [sound](sound.md) |
| `Circle`, `Line`, `Polygon` | `pdui_canvas_circle`, `_line`, `_polygon` |
| `VGroup.arrange` | `pdui_row`, `pdui_column` |

There is no counterpart yet for `Transform` between two different shapes,
`Axes` with a graph, a 3D camera, matrices or colors.

## Make one

Each film is a function of the time. Each frame works out where everything is at
`t`, and nothing is remembered between frames. That is why the crank can turn it back.

```c
static void draw(PduiCanvas* c, void* userdata) {
    float t = *(const float*)userdata;
    float size = pdui_lerpf(20, 80, pdui_ease_in_out_quad(pdui_progress(t, 1, 2)));
    pdui_canvas_circle(c, 200, 120, size); // grows from second 1 to 3
}
```

`docs/film.py` records the film on a connected Playdate, as a GIF and as an MP4
of 1600 x 960. The game keeps its own sound in memory with `example/tape.c` and
sends it over USB afterwards:

```sh
cmake -S . -B build-film -DPDUI_FILM=ON -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$PLAYDATE_SDK_PATH/C_API/buildsupport/arm.cmake
cmake --build build-film
PLAYDATE_MCP="bb /path/to/playdate-device-mcp/server.bb" python3 docs/film.py
```
