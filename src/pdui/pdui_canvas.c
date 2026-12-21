// The p5.js-style canvas, random numbers and noise.

#include "pdui_internal.h"

// ---------------------------------------------------------------------------
// Widget
// ---------------------------------------------------------------------------

typedef struct {
    PduiCanvasFn fn;
    void* userdata;
} PduiSketch;

static void pdui_paint_canvas(PlaydateAPI* pd, PduiRect bounds, void* userdata) {
    const PduiSketch* sketch = (const PduiSketch*)userdata;
    PduiCanvas canvas = {
        .width = bounds.width,
        .height = bounds.height,
        .pd = pd,
        .state = {
            .xx = 1.0f,
            .yy = 1.0f,
            .dx = bounds.x,
            .dy = bounds.y,
            .stroke = kColorBlack,
            .stroke_width = 1.0f,
            .has_stroke = 1,
        },
    };
    pdui_canvas_fill(&canvas, 0.0f);
    pd->graphics->setLineCapStyle(kLineCapStyleRound); // closes polygon corners
    sketch->fn(&canvas, sketch->userdata);
    pd->graphics->setLineCapStyle(kLineCapStyleButt); // the SDK default; it has no getter
}

PduiWidget* pdui_canvas(PduiArena* arena, PduiCanvasFn fn, void* userdata) {
    PduiSketch* sketch = (PduiSketch*)pdui_arena_alloc(arena, sizeof(PduiSketch));

    if (sketch == NULL || fn == NULL)
        return NULL;
    *sketch = (PduiSketch){ fn, userdata };

    return pdui_custom_paint(arena, pdui_paint_canvas, sketch);
}

// ---------------------------------------------------------------------------
// Style and transform
// ---------------------------------------------------------------------------

void pdui_canvas_fill(PduiCanvas* c, float level) {
    pdui_dither_pattern(c->state.fill, level);
    c->state.has_fill = 1;
}

void pdui_canvas_no_fill(PduiCanvas* c) {
    c->state.has_fill = 0;
}

void pdui_canvas_stroke(PduiCanvas* c, LCDColor color, float width) {
    c->state.stroke = color;
    c->state.stroke_width = width;
    c->state.has_stroke = width > 0.0f;
}

void pdui_canvas_no_stroke(PduiCanvas* c) {
    c->state.has_stroke = 0;
}

// Pushes past the end of the stack still count, so each pop matches its push.
void pdui_canvas_push(PduiCanvas* c) {
    if (c->depth < PDUI_CANVAS_STACK)
        c->saved[c->depth] = c->state;
    c->depth++;
}

void pdui_canvas_pop(PduiCanvas* c) {
    if (c->depth == 0)
        return;
    c->depth--;

    if (c->depth < PDUI_CANVAS_STACK)
        c->state = c->saved[c->depth];
}

void pdui_canvas_translate(PduiCanvas* c, float x, float y) {
    PduiCanvasState* s = &c->state;
    s->dx += s->xx * x + s->yx * y;
    s->dy += s->xy * x + s->yy * y;
}

void pdui_canvas_rotate(PduiCanvas* c, float degrees) {
    PduiCanvasState* s = &c->state;
    float co = cosf(pdui_radians(degrees));
    float si = sinf(pdui_radians(degrees));
    float xx = s->xx, xy = s->xy;
    s->xx = co * xx + si * s->yx;
    s->xy = co * xy + si * s->yy;
    s->yx = co * s->yx - si * xx;
    s->yy = co * s->yy - si * xy;
}

void pdui_canvas_scale(PduiCanvas* c, float x, float y) {
    PduiCanvasState* s = &c->state;
    s->xx *= x;
    s->xy *= x;
    s->yx *= y;
    s->yy *= y;
}

// ---------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------

typedef struct {
    int x;
    int y;
} PduiPixel;

static PduiPixel pdui_canvas_map(const PduiCanvas* c, float x, float y) {
    const PduiCanvasState* s = &c->state;

    return (PduiPixel){ pdui_px(s->xx * x + s->yx * y + s->dx),
        pdui_px(s->xy * x + s->yy * y + s->dy) };
}

static int pdui_canvas_line_width(const PduiCanvas* c) {
    const PduiCanvasState* s = &c->state;
    float scale = sqrtf(fabsf(s->xx * s->yy - s->xy * s->yx));
    int width = (int)(s->stroke_width * scale + 0.5f);

    return (width > 1) ? width : 1;
}

// The SDK draws boxes and ellipses upright only. Returns 0 when this one is not.
static int pdui_canvas_box(
    const PduiCanvas* c, float x, float y, float width, float height, PduiPixels* out) {
    const PduiCanvasState* s = &c->state;

    if (s->xy != 0.0f || s->yx != 0.0f)
        return 0;
    PduiPixel a = pdui_canvas_map(c, x, y);
    PduiPixel b = pdui_canvas_map(c, x + width, y + height);
    *out = (PduiPixels){ (a.x < b.x) ? a.x : b.x, (a.y < b.y) ? a.y : b.y,
        (a.x < b.x) ? b.x - a.x : a.x - b.x, (a.y < b.y) ? b.y - a.y : a.y - b.y };

    return 1;
}

// SDK outlines go inside their box, and p5.js centers them on the edge.
static PduiPixels pdui_canvas_outline(PduiPixels box, int line) {
    int out = line / 2;

    return (PduiPixels){ box.x - out, box.y - out, box.width + 2 * out, box.height + 2 * out };
}

void pdui_canvas_point(PduiCanvas* c, float x, float y) {
    if (!c->state.has_stroke)
        return;
    PduiPixel p = pdui_canvas_map(c, x, y);
    int size = pdui_canvas_line_width(c);

    if (size == 1)
        c->pd->graphics->setPixel(p.x, p.y, c->state.stroke);
    else
        c->pd->graphics->fillEllipse(
            p.x - size / 2, p.y - size / 2, size, size, 0.0f, 0.0f, c->state.stroke);
}

void pdui_canvas_line(PduiCanvas* c, float x1, float y1, float x2, float y2) {
    if (!c->state.has_stroke)
        return;
    PduiPixel a = pdui_canvas_map(c, x1, y1);
    PduiPixel b = pdui_canvas_map(c, x2, y2);
    c->pd->graphics->drawLine(a.x, a.y, b.x, b.y, pdui_canvas_line_width(c), c->state.stroke);
}

void pdui_canvas_polygon(PduiCanvas* c, const float* xy, int count) {
    int points[2 * PDUI_CANVAS_MAX_POINTS];
    count = (count < PDUI_CANVAS_MAX_POINTS) ? count : PDUI_CANVAS_MAX_POINTS;

    if (count < 3)
        return;
    for (int i = 0; i < count; i++) {
        PduiPixel p = pdui_canvas_map(c, xy[2 * i], xy[2 * i + 1]);
        points[2 * i] = p.x;
        points[2 * i + 1] = p.y;
    }

    if (c->state.has_fill)
        c->pd->graphics->fillPolygon(
            count, points, (LCDColor)(uintptr_t)c->state.fill, kPolygonFillNonZero);

    if (!c->state.has_stroke)
        return;
    int line = pdui_canvas_line_width(c);
    for (int i = 0, from = count - 1; i < count; from = i++)
        c->pd->graphics->drawLine(points[2 * from], points[2 * from + 1], points[2 * i],
            points[2 * i + 1], line, c->state.stroke);
}

void pdui_canvas_path(PduiCanvas* c, const float* xy, int count, float drawn) {
    float left = 0.0f; // px still to draw
    for (int i = 1; i < count; i++)
        left += pdui_distf(xy[2 * i - 2], xy[2 * i - 1], xy[2 * i], xy[2 * i + 1]);
    left *= pdui_clampf(drawn, 0.0f, 1.0f);
    for (int i = 1; i < count && left > 0.0f; i++) {
        const float* a = xy + 2 * (size_t)i - 2;
        float length = pdui_distf(a[0], a[1], a[2], a[3]);
        float part = (length > left) ? left / length : 1.0f;
        pdui_canvas_line(
            c, a[0], a[1], pdui_lerpf(a[0], a[2], part), pdui_lerpf(a[1], a[3], part));
        left -= length;
    }
}

void pdui_canvas_triangle(
    PduiCanvas* c, float x1, float y1, float x2, float y2, float x3, float y3) {
    pdui_canvas_polygon(c, (float[]){ x1, y1, x2, y2, x3, y3 }, 3);
}

void pdui_canvas_rect(PduiCanvas* c, float x, float y, float width, float height) {
    PduiPixels r;

    if (!pdui_canvas_box(c, x, y, width, height, &r)) {
        pdui_canvas_polygon(
            c, (float[]){ x, y, x + width, y, x + width, y + height, x, y + height }, 4);
        return;
    }

    if (c->state.has_fill)
        c->pd->graphics->fillRect(r.x, r.y, r.width, r.height, (LCDColor)(uintptr_t)c->state.fill);

    if (c->state.has_stroke) {
        int line = pdui_canvas_line_width(c);
        r = pdui_canvas_outline(r, line);

        if (line == 1) // much faster
            c->pd->graphics->drawRect(r.x, r.y, r.width, r.height, c->state.stroke);
        else
            c->pd->graphics->drawRoundRect(r.x, r.y, r.width, r.height, 0, line, c->state.stroke);
    }
}

void pdui_canvas_arc(
    PduiCanvas* c, float x, float y, float width, float height, float start, float stop) {
    float sweep = stop - start;

    if (sweep <= 0.0f)
        return;
    int whole = sweep >= 360.0f;
    PduiPixels r;
    // A mirrored slice would open the other way, so it takes the slow path.
    int mirrored = c->state.xx < 0.0f || c->state.yy < 0.0f;

    if ((whole || !mirrored)
        && pdui_canvas_box(c, x - width * 0.5f, y - height * 0.5f, width, height, &r)) {
        // The SDK measures from the top, and draws the whole ellipse when both are equal.
        float from = whole ? 0.0f : fmodf(fmodf(start + 90.0f, 360.0f) + 360.0f, 360.0f);
        float to = whole ? 0.0f : from + sweep;

        if (c->state.has_fill)
            c->pd->graphics->fillEllipse(
                r.x, r.y, r.width, r.height, from, to, (LCDColor)(uintptr_t)c->state.fill);

        if (c->state.has_stroke) {
            int line = pdui_canvas_line_width(c);
            r = pdui_canvas_outline(r, line);
            c->pd->graphics->drawEllipse(
                r.x, r.y, r.width, r.height, line, from, to, c->state.stroke);
        }
        return;
    }

    enum { STEPS = 32 };
    float xy[2 * (STEPS + 2)] = { x, y }; // the center, then the curve
    for (int i = 0; i <= STEPS; i++) {
        float angle
            = pdui_radians(start + pdui_clampf(sweep, 0.0f, 360.0f) * (float)i / (float)STEPS);
        xy[2 * i + 2] = x + cosf(angle) * width * 0.5f;
        xy[2 * i + 3] = y + sinf(angle) * height * 0.5f;
    }

    if (whole) {
        pdui_canvas_polygon(c, xy + 2, STEPS);
        return;
    }
    int has_stroke = c->state.has_stroke;
    c->state.has_stroke = 0;
    pdui_canvas_polygon(c, xy, STEPS + 2);
    c->state.has_stroke = has_stroke;
    for (int i = 1; i <= STEPS; i++)
        pdui_canvas_line(c, xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3]);
}

void pdui_canvas_ellipse(PduiCanvas* c, float x, float y, float width, float height) {
    pdui_canvas_arc(c, x, y, width, height, 0.0f, 360.0f);
}

void pdui_canvas_circle(PduiCanvas* c, float x, float y, float diameter) {
    pdui_canvas_ellipse(c, x, y, diameter, diameter);
}

// ---------------------------------------------------------------------------
// Random numbers and noise
// ---------------------------------------------------------------------------

static uint32_t pdui_scramble(uint32_t v) { // the MurmurHash3 finalizer
    v = (v ^ (v >> 16)) * 0x85EBCA6Bu;
    v = (v ^ (v >> 13)) * 0xC2B2AE35u;

    return v ^ (v >> 16);
}

static float pdui_unit(uint32_t v) { // the top 24 bits, all a float can hold
    return (float)(v >> 8) * (1.0f / 16777216.0f);
}

float pdui_randomf(PduiRandom* r, float min, float max) {
    r->state += 0x9E3779B9u;
    float value = min + (max - min) * pdui_unit(pdui_scramble(r->state));

    return (value == max) ? min : value; // rounding can reach max
}

static float pdui_lattice(int x, int y) {
    return pdui_unit(pdui_scramble((uint32_t)x * 0x9E3779B1u + pdui_scramble((uint32_t)y + 1u)));
}

float pdui_noise2f(float x, float y) {
    int column = (int)floorf(x), row = (int)floorf(y);
    float tx = x - (float)column, ty = y - (float)row;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    float top = pdui_lerpf(pdui_lattice(column, row), pdui_lattice(column + 1, row), tx);
    float bottom = pdui_lerpf(pdui_lattice(column, row + 1), pdui_lattice(column + 1, row + 1), tx);

    return pdui_lerpf(top, bottom, ty);
}
