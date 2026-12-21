// A step sequencer with a synth, in the spirit of Overtone.
// The d-pad moves over the grid and the buttons above it, A toggles a note or
// changes a setting, and the crank turns the filter. Walking off the left or
// right edge turns the page.

#include "demo.h"

#include <string.h>

#define STEPS 16 // sixteenth notes in a bar
#define NOTES 8 // rows, highest first
#define CELL_HEIGHT 14.0f

enum { WAVE, SCALE, TEMPO, SETTINGS };

static const struct {
    const char* name;
    SoundWaveform waveform;
} waves[] = {
    { "saw", kWaveformSawtooth },
    { "square", kWaveformSquare },
    { "triangle", kWaveformTriangle },
    { "sine", kWaveformSine },
    { "vosim", kWaveformPOVosim },
};
#define WAVES ((int)(sizeof(waves) / sizeof(waves[0])))

static const struct {
    const char* name;
    PduiScale scale;
    PduiChord chord; // held under each bar
} scales[] = {
    { "minor pent.", PDUI_SCALE_MINOR_PENTATONIC, PDUI_CHORD_MINOR7 },
    { "major pent.", PDUI_SCALE_MAJOR_PENTATONIC, PDUI_CHORD_MAJOR },
    { "blues", PDUI_SCALE_BLUES, PDUI_CHORD_DOMINANT7 },
    { "dorian", PDUI_SCALE_DORIAN, PDUI_CHORD_MINOR7 },
};
#define SCALES ((int)(sizeof(scales) / sizeof(scales[0])))

static const int tempos[] = { 90, 120, 140 };
#define TEMPOS ((int)(sizeof(tempos) / sizeof(tempos[0])))

static const int counts[SETTINGS] = { WAVES, SCALES, TEMPOS };
static int settings[SETTINGS];

static uint8_t grid[NOTES][STEPS] = {
    [0] = { [14] = 1 },
    [2] = { [6] = 1, [11] = 1 },
    [3] = { [4] = 1, [12] = 1 },
    [5] = { [3] = 1, [10] = 1 },
    [7] = { [0] = 1, [8] = 1 },
};
static int row = -1; // -1 = the settings
static int column;

static PDSynthInstrument* leads[WAVES];
static PDSynthInstrument* pad;
static TwoPoleFilter* filter;
static float cutoff = 0.7f; // 0 to 1
static PduiMetronome metronome;
static int next_step;
static uint32_t played_at[STEPS]; // in sound time

#define SCOPE 192 // samples
static float scope[SCOPE]; // the latest sound, -1 to 1

// Runs in the audio interrupt, and changes nothing: it only looks.
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static int listen(SoundEffect* e, int32_t* left, int32_t* right, int count, int active) {
    (void)e, (void)right;
    for (int i = 0; i < count && i < SCOPE; i++)
        scope[i] = active ? (float)left[i] / 16777216.0f : 0.0f; // from Q8.24

    return active;
}

static float cutoff_hz(void) { // even steps for the ear
    return 200.0f * exp2f(cutoff * 5.5f);
}

static uint32_t step_length(void) { // in sound time
    return (uint32_t)(44100.0f * 60.0f / metronome.bpm);
}

static void play(Demo* d, int at_row, uint32_t when) {
    int note = pdui_scale_note(pdui_note("A3"), scales[settings[SCALE]].scale, NOTES - 1 - at_row);
    d->pd->sound->instrument->playMIDINote(
        leads[settings[WAVE]], (MIDINote)note, 0.5f, 0.12f, when);
}

static void init(Demo* d) {
    const struct playdate_sound* sound = d->pd->sound;
    SoundChannel* channel = sound->channel->newChannel();
    sound->addChannel(channel);
    filter = sound->effect->twopolefilter->newFilter();
    sound->effect->twopolefilter->setType(filter, kFilterTypeLowPass);
    sound->effect->twopolefilter->setResonance(filter, 0.4f);
    sound->channel->addEffect(channel, (SoundEffect*)filter);
    sound->channel->addEffect(channel, sound->effect->newEffect(listen, NULL));

    for (int i = 0; i < WAVES; i++) {
        leads[i] = pdui_instrument((PduiInstrumentStyle){
            .waveform = waves[i].waveform,
            .attack = 0.005f,
            .decay = 0.12f,
            .sustain = 0.4f,
            .release = 0.25f,
        });
        sound->channel->removeSource(sound->getDefaultChannel(), (SoundSource*)leads[i]);
        sound->channel->addSource(channel, (SoundSource*)leads[i]);
    }
    pad = pdui_instrument((PduiInstrumentStyle){
        .waveform = kWaveformTriangle, .attack = 0.3f, .sustain = 1.0f, .release = 0.6f });
}

static void input(Demo* d) {
    if ((d->pushed & kButtonUp) && row >= 0)
        row--;

    if ((d->pushed & kButtonDown) && row < NOTES - 1)
        row++;
    column = pdui_clampi(column, 0, ((row < 0) ? SETTINGS : STEPS) - 1);
    int last = ((row < 0) ? SETTINGS : STEPS) - 1;

    if ((d->pushed & kButtonLeft) && column > 0) {
        column--;
        d->pushed &= ~kButtonLeft;
    }

    if ((d->pushed & kButtonRight) && column < last) {
        column++;
        d->pushed &= ~kButtonRight;
    }

    if ((d->pushed & kButtonA) && row >= 0) {
        grid[row][column] ^= 1;

        if (grid[row][column])
            play(d, row, 0);
    }
    cutoff = demo_clamp_scroll(d, cutoff + d->crank / 720.0f, 1.0f);
    d->pd->sound->effect->twopolefilter->setFrequency(filter, cutoff_hz());

    metronome.bpm = (float)tempos[settings[TEMPO]] * 4.0f; // counts sixteenths
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when)) {
        for (int i = 0; i < NOTES; i++) {
            if (grid[i][next_step])
                play(d, i, when);
        }

        if (next_step == 0)
            pdui_play_chord(pad, pdui_note("A2"), scales[settings[SCALE]].chord, 0.12f,
                (float)(step_length() * (STEPS - 2)) / 44100.0f, when);
        played_at[next_step] = when;
        next_step = (next_step + 1) % STEPS;
    }
}

static void change_setting(void* userdata) {
    int i = (int)(uintptr_t)userdata;
    settings[i] = (settings[i] + 1) % counts[i];
}

static PduiWidget* build_setting(PduiArena* a, int i, const char* value) {
    return pdui_expanded(a, 1,
        pdui_button(a, row < 0 && column == i, change_setting, (void*)(uintptr_t)i,
            pdui_padding_all(a, 3.0f, pdui_center(a, pdui_text(a, value, NULL)))));
}

static void paint_grid(PduiCanvas* c, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    uint32_t now = d->pd->sound->getCurrentTime();
    float w = floorf(c->width / STEPS);
    float h = floorf(c->height / NOTES);
    for (int x = 0; x < STEPS; x++) {
        int playing = metronome.running && now - played_at[x] < step_length();
        for (int y = 0; y < NOTES; y++) {
            float level = playing ? 0.5f : (x % 4 == 0) ? 0.15f : 0.0f; // marks the beats
            pdui_canvas_fill(c, grid[y][x] ? 1.0f : level);
            pdui_canvas_rect(c, (float)x * w, (float)y * h, w - 2.0f, h - 2.0f);
        }
    }

    if (row < 0)
        return;
    pdui_canvas_no_fill(c);
    pdui_canvas_translate(c, (float)column * w, (float)row * h);
    pdui_canvas_stroke(c, kColorWhite, 1.0f); // shows on a black cell too
    pdui_canvas_rect(c, 2.0f, 2.0f, w - 6.0f, h - 6.0f);
    pdui_canvas_stroke(c, kColorBlack, 2.0f);
    pdui_canvas_rect(c, 0.0f, 0.0f, w - 2.0f, h - 2.0f);
}

static void paint_scope(PduiCanvas* c, void* userdata) {
    (void)userdata;
    float step = c->width / (SCOPE - 1);
    float middle = c->height / 2.0f;
    float last = middle;
    for (int i = 0; i < SCOPE; i++) {
        float y = middle - pdui_clampf(scope[i] * 2.0f, -1.0f, 1.0f) * (middle - 1.0f);

        if (i > 0)
            pdui_canvas_line(c, (float)(i - 1) * step, last, (float)i * step, y);
        last = y;
    }
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH, .spacing = 6.0f },
            PDUI_CHILDREN(pdui_row(a, (PduiFlexStyle){ 0 },
                              PDUI_CHILDREN(pdui_text(a, "Sequencer", NULL), pdui_spacer(a, 1),
                                  pdui_text(a, d->title, NULL))),
                pdui_row(a, (PduiFlexStyle){ .spacing = 6.0f },
                    PDUI_CHILDREN(build_setting(a, WAVE, waves[settings[WAVE]].name),
                        build_setting(a, SCALE, scales[settings[SCALE]].name),
                        build_setting(
                            a, TEMPO, pdui_arena_printf(a, "%d bpm", tempos[settings[TEMPO]])))),
                pdui_sized_box(a, PDUI_UNSET, NOTES * CELL_HEIGHT, pdui_canvas(a, paint_grid, d)),
                pdui_row(a,
                    (PduiFlexStyle){
                        .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER, .spacing = 8.0f },
                    PDUI_CHILDREN(
                        pdui_text(a, pdui_arena_printf(a, "filter %d Hz", (int)cutoff_hz()), NULL),
                        pdui_expanded(a, 1,
                            pdui_sized_box(
                                a, PDUI_UNSET, 36.0f, pdui_canvas(a, paint_scope, NULL))))))));
}

const DemoPage page_synth = { .name = "synth", .init = init, .input = input, .build = build };
