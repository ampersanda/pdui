// A film that explains the volume of a sphere. Built instead of the demo with
// -DPDUI_FILM=ON, and recorded with docs/film.py.
//
// Everything on the screen follows from `t`, so the film can stop and run
// backwards: turn the crank to move through it, A pauses, B starts over.

#include "pd_api.h"
#include "pdui.h"
#include "tape.h"
#ifdef PDUI_DUMP
#include "dump.h"
#endif

#include <string.h>

#define LENGTH 40.0f // seconds; docs/film.py reads it
#define LEAD 3.0f // seconds of empty screen after B, for the recording to start

#define RADIUS 56.0f
#define BASE 130.0f // y of the flat side of the half sphere
#define LEFT 100.0f // x of the half sphere
#define RIGHT 300.0f // x of the cylinder
#define TILT 0.3f // height of a level circle, over its width

static PlaydateAPI* pd; // from eventHandler
static LCDFont* font;
static LCDFont* big;
static LCDFont* small;
static float t; // seconds
static int paused;
static int sending; // the recorded sound, see tape.h
static PDSynthInstrument* pad; // the chords
static PDSynthInstrument* pluck; // the notes

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static float ease(float start, float seconds) {
    return pdui_ease_in_out_quad(pdui_progress(t, start, seconds));
}

static int during(float start, float stop) {
    return t >= start && t < stop;
}

// Part of an ellipse as a line, `drawn` from 0 to 1.
static void curve(
    PduiCanvas* c, float x, float y, float width, float height, float from, float to, float drawn) {
    enum { POINTS = 49 };
    float xy[2 * POINTS];
    for (int i = 0; i < POINTS; i++) {
        float angle = pdui_radians(pdui_lerpf(from, to, (float)i / (float)(POINTS - 1)));
        xy[2 * i] = x + cosf(angle) * width * 0.5f;
        xy[2 * i + 1] = y + sinf(angle) * height * 0.5f;
    }
    pdui_canvas_path(c, xy, POINTS, drawn);
}

// A level circle seen from above: the front as a line, the back as dots.
static void level_circle(PduiCanvas* c, float x, float y, float radius, float drawn) {
    curve(c, x, y, 2.0f * radius, 2.0f * radius * TILT, 180.0f, 0.0f, drawn);
    for (float angle = 188.0f; angle < 180.0f + 180.0f * drawn; angle += 8.0f)
        pdui_canvas_point(c, x + cosf(pdui_radians(angle)) * radius,
            y + sinf(pdui_radians(angle)) * radius * TILT);
}

static void segment(PduiCanvas* c, float x1, float y1, float x2, float y2, float drawn) {
    pdui_canvas_path(c, (float[]){ x1, y1, x2, y2 }, 2, drawn);
}

// ---------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------

static void draw_sphere(PduiCanvas* c) {
    float aside = ease(7.0f, 1.5f) - ease(32.0f, 1.5f); // 0 in the middle, 1 on the left
    float x = pdui_lerpf(200.0f, LEFT, aside);
    float y = pdui_lerpf(106.0f, BASE, aside);
    float size = 2.0f * pdui_lerpf(70.0f, RADIUS, aside);
    float drawn = ease(0.5f, 1.5f);
    float lower = 1.0f - ease(8.5f, 1.0f) + ease(33.5f, 1.0f); // the half that goes away
    curve(c, x, y, size, size, 180.0f, 360.0f, drawn * 2.0f);
    curve(c, x, y, size, size, 0.0f, 180.0f, (drawn * 2.0f - 1.0f) * lower);
    level_circle(c, x, y, size * 0.5f, ease(2.0f, 1.0f));

    if (during(3.0f, 7.0f) || t >= 34.5f)
        segment(c, x, y, x + size * 0.5f, y, ease(3.0f, 0.7f));
}

static void draw_cylinder(PduiCanvas* c) {
    float top = BASE - RADIUS;
    float sides = ease(10.5f, 0.8f);
    float cone = ease(13.5f, 1.0f);
    level_circle(c, RIGHT, BASE, RADIUS, ease(9.7f, 0.8f));
    segment(c, RIGHT - RADIUS, BASE, RIGHT - RADIUS, top, sides);
    segment(c, RIGHT + RADIUS, BASE, RIGHT + RADIUS, top, sides);
    curve(c, RIGHT, top, 2.0f * RADIUS, 2.0f * RADIUS * TILT, 0.0f, 360.0f, ease(11.3f, 0.8f));
    segment(c, RIGHT, BASE, RIGHT - RADIUS, top, cone);
    segment(c, RIGHT, BASE, RIGHT + RADIUS, top, cone);
}

// How high the cut is, from 0 to 1.
static float cut_height(void) {
    return 0.6f * ease(16.5f, 1.5f) + 0.3f * ease(23.0f, 1.0f) - 0.8f * ease(24.2f, 1.3f)
        + 0.5f * ease(25.7f, 1.0f);
}

// Cuts both shapes at the same height. Left a disc, right a ring around the cone.
static void draw_cuts(PduiCanvas* c) {
    float h = RADIUS * cut_height();
    float disc = 2.0f * sqrtf(RADIUS * RADIUS - h * h);
    float y = BASE - h;
    pdui_canvas_fill(c, 0.5f);
    pdui_canvas_ellipse(c, LEFT, y, disc, disc * TILT);
    pdui_canvas_ellipse(c, RIGHT, y, 2.0f * RADIUS, 2.0f * RADIUS * TILT);
    pdui_canvas_fill(c, 0.0f);
    pdui_canvas_ellipse(c, RIGHT, y, 2.0f * h, 2.0f * h * TILT);
}

static void draw_shapes(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_stroke(c, kColorBlack, 2.0f);
    draw_sphere(c);

    if (during(9.7f, 32.0f))
        draw_cylinder(c);
    pdui_canvas_stroke(c, kColorBlack, 1.0f);

    if (during(16.5f, 27.5f))
        draw_cuts(c);
}

// ---------------------------------------------------------------------------
// Words
// ---------------------------------------------------------------------------

// Each caption comes with a chord, played each second until the next one.
static const struct {
    float start, stop;
    const char* text;
    const char* root;
    PduiChord chord;
} captions[] = {
    { 0.5f, 7.0f, "How much space is there inside a sphere?", "C3", PDUI_CHORD_MAJOR7 },
    { 7.0f, 9.7f, "Cut the sphere in half", "A2", PDUI_CHORD_MINOR7 },
    { 9.7f, 11.7f, "Put a cylinder next to the half", "F2", PDUI_CHORD_MAJOR7 },
    { 11.7f, 13.5f, "Same width, same height", "F2", PDUI_CHORD_MAJOR7 },
    { 13.5f, 16.5f, "Carve a cone out of the cylinder", "G2", PDUI_CHORD_SUS4 },
    { 16.5f, 21.0f, "Cut both at height h", "A2", PDUI_CHORD_MINOR7 },
    { 21.0f, 23.0f, "The two slices have the same area", "F2", PDUI_CHORD_MAJOR },
    { 23.0f, 27.5f, "Move h up or down and the areas still match", "F2", PDUI_CHORD_MAJOR7 },
    { 27.5f, 32.0f, "Half the sphere equals the cylinder minus the cone", "G2",
        PDUI_CHORD_DOMINANT7 },
    { 32.0f, 34.5f, "Join the two halves", "F2", PDUI_CHORD_MAJOR },
    { 34.5f, LENGTH - 0.5f, "That is the volume of a sphere", "C3", PDUI_CHORD_MAJOR },
};

static const struct {
    float start, stop;
    float x; // the middle
    const char* tex;
} formulas[] = {
    { 18.2f, 27.5f, LEFT, "\\pi(r^2 - h^2)" },
    { 19.7f, 27.5f, RIGHT, "\\pi r^2 - \\pi h^2" },
    { 21.0f, 27.5f, 200.0f, "=" },
    { 28.0f, 32.0f, 200.0f, "\\pi r^3 - \\frac{1}{3}\\pi r^3 = \\frac{2}{3}\\pi r^3" },
    { 32.5f, 34.5f, 200.0f, "2 \\times \\frac{2}{3}\\pi r^3" },
    { 34.7f, LENGTH - 0.5f, 200.0f, "V = \\frac{4}{3}\\pi r^3" },
};

// A child in the middle of a box around `x`.
static PduiWidget* place(PduiArena* a, float x, float top, float height, PduiWidget* child) {
    return pdui_positioned(
        a, x - 200.0f, top, 200.0f - x, 240.0f - top - height, pdui_center(a, child));
}

static PduiWidget* film(PduiArena* a) {
    enum { CAPTIONS = sizeof(captions) / sizeof(captions[0]) };
    enum { FORMULAS = sizeof(formulas) / sizeof(formulas[0]) };
    PduiWidget* layers[CAPTIONS + FORMULAS + 2] = { 0 };
    int count = 0;

    if (during(0.0f, LENGTH - 0.5f))
        layers[count++] = pdui_positioned_fill(a, pdui_canvas(a, draw_shapes, NULL));

    if (during(3.7f, 7.0f) || during(35.3f, LENGTH - 0.5f))
        layers[count++] = place(a, 236.0f, 104.0f, 20.0f, pdui_text(a, "r", font));
    for (int i = 0; i < CAPTIONS; i++) {
        if (during(captions[i].start, captions[i].stop))
            layers[count++] = place(a, 200.0f, 6.0f, 22.0f, pdui_text(a, captions[i].text, font));
    }
    for (int i = 0; i < FORMULAS; i++) {
        if (during(formulas[i].start, formulas[i].stop))
            layers[count++] = place(a, formulas[i].x, 178.0f, 60.0f,
                pdui_math(
                    a, formulas[i].tex, big, small, pdui_progress(t, formulas[i].start, 1.0f)));
    }

    return pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT, layers, count);
}

// ---------------------------------------------------------------------------
// Sound
// ---------------------------------------------------------------------------

// Notes that climb while something is drawn, from `degree` up the scale.
static const struct {
    float start, seconds;
    int notes;
    int degree;
} runs[] = {
    { 0.5f, 1.5f, 8, 0 }, // the circle
    { 2.0f, 1.0f, 4, 5 }, // its equator
    { 3.0f, 0.7f, 3, 7 }, // the radius
    { 9.7f, 2.4f, 9, 0 }, // the cylinder
    { 13.5f, 1.0f, 4, 5 }, // the cone
    { 33.5f, 1.0f, 6, 3 }, // the lower half returns
    { 34.7f, 1.5f, 8, 3 }, // the answer
};

static void play_note(int degree, float volume, float seconds) {
    int note = pdui_scale_note(pdui_note("C4"), PDUI_SCALE_MAJOR_PENTATONIC, degree);
    pd->sound->instrument->playMIDINote(pluck, (MIDINote)note, volume, seconds, 0);
}

static int passed(float before, float cue) {
    return before < cue && t >= cue;
}

// Plays what lies between the last frame, at `before`, and this one.
static void play_sounds(float before) {
    static int last_step;

    for (size_t i = 0; i < sizeof(captions) / sizeof(captions[0]); i++) {
        for (float cue = captions[i].start; cue < captions[i].stop; cue += 1.0f) {
            if (passed(before, cue)) // short, because a pause cannot stop a long chord
                pdui_play_chord(
                    pad, pdui_note(captions[i].root), captions[i].chord, 0.16f, 0.9f, 0);
        }
    }
    for (size_t i = 0; i < sizeof(runs) / sizeof(runs[0]); i++) {
        for (int k = 0; k < runs[i].notes; k++) {
            if (passed(before, runs[i].start + runs[i].seconds * (float)k / (float)runs[i].notes))
                play_note(runs[i].degree + k, 0.3f, 0.12f);
        }
    }
    for (size_t i = 0; i < sizeof(formulas) / sizeof(formulas[0]) - 1; i++) { // a tick per letter
        for (int k = 0; k < 6; k++) {
            if (passed(before, formulas[i].start + 0.16f * (float)k))
                play_note(10, 0.12f, 0.03f);
        }
    }

    // The cut sounds as high as it is. Both shapes share the note, as they share the area.
    int step = (int)(cut_height() * 10.0f + 0.5f);

    if (step != last_step && during(16.5f, 27.5f))
        play_note(step, 0.3f, 0.15f);
    last_step = step;
}

static void on_message(const char* message) {
    sending = strcmp(message, "tape") == 0 && tape_is_full();
}

// ---------------------------------------------------------------------------
// Playback
// ---------------------------------------------------------------------------

static int update(void* userdata) {
    (void)userdata;
    static uint8_t buffer[8 * 1024];
    static PduiArena arena;
    static uint32_t last; // in sound time, because the elapsed time runs 1% fast
    uint32_t now = pd->sound->getCurrentTime();
    float dt = (last != 0) ? (float)(now - last) / 44100.0f : 0.0f;
    last = now;
    PDButtons pushed;
    pd->system->getButtonState(NULL, &pushed, NULL);
    float turned = pd->system->getCrankChange();
    float before = t;

    if (turned != 0.0f)
        t = pdui_clampf(t + turned / 90.0f, 0.0f, LENGTH - 0.6f); // a turn is 4 seconds
    else if (!paused)
        t += dt;

    if ((pushed & kButtonA) != 0)
        paused = !paused;

#ifdef PDUI_DUMP
    static int started; // presses B once, as docs/film.py does

    if (!started)
        pushed |= kButtonB;
    started = 1;
#endif

    if ((pushed & kButtonB) != 0) {
        t = -LEAD;
        paused = 0;
    }

    if (before < 0.0f && t >= 0.0f)
        tape_start(LENGTH);
    play_sounds(before);

    if (t >= LENGTH)
        t = 0.0f;

    if (sending)
        sending = !tape_send();
    pdui_arena_init(&arena, buffer, sizeof(buffer));
    pd->graphics->clear(kColorWhite);
    pdui_render_frame(film(&arena), pd);
#ifdef PDUI_DUMP
    static int finished;

    if (!finished && before < t && t >= 0.0f)
        dump_frame(pd, "film", t);

    if (!finished && tape_is_full()) {
        int count;
        const int16_t* samples = tape_samples(&count);
        dump_bytes(pd, "tape", samples, count * (int)sizeof(*samples));
        dump_done(pd);
        finished = 1;
    }
#endif

    return 1;
}

int eventHandler(PlaydateAPI* playdate, PDSystemEvent event, uint32_t arg) {
    (void)arg;

    if (event == kEventInit) {
        pd = playdate;
        const char* err = NULL;
        font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
        big = pd->graphics->loadFont("/System/Fonts/Roobert-20-Medium.pft", &err);
        small = pd->graphics->loadFont("/System/Fonts/Roobert-11-Medium.pft", &err);
        pdui_init(pd);
        pad = pdui_instrument((PduiInstrumentStyle){ .waveform = kWaveformTriangle,
            .attack = 0.4f,
            .sustain = 1.0f,
            .release = 0.6f,
            .voices = 8 }); // one chord fades while the next begins
        pluck = pdui_instrument((PduiInstrumentStyle){ .waveform = kWaveformSine,
            .attack = 0.005f,
            .decay = 0.2f,
            .sustain = 0.2f,
            .release = 0.3f,
            .voices = 6 });
        tape_init(pd, LENGTH);
        pd->system->setSerialMessageCallback(on_message);
        pd->display->setRefreshRate(50.0f);
        pd->system->setAutoLockDisabled(1); // a locked Playdate cannot be recorded
        pd->system->setUpdateCallback(update, NULL);
    }

    return 0;
}
