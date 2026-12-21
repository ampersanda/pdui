// The sound samples: one per sound function, for the clips on the docs site.
// Part of the catalog. Send a function's name over USB, and the Playdate plays
// the sample, then prints what was heard as hex. docs/record.py does both.

#include "sounds.h"

#include "pdui.h"

#include <string.h>

static PlaydateAPI* pd; // from eventHandler
static PDSynthInstrument* piano; // see pdui_instrument

typedef void (*Sample)(void); // called every frame

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void play(int note, float seconds, uint32_t when) {
    pd->sound->instrument->playMIDINote(piano, (MIDINote)note, 0.5f, seconds, when);
}

// ---------------------------------------------------------------------------
// Samples
// ---------------------------------------------------------------------------

static void s_note(void) {
    static const char* const tune[] = { "C4", "E4", "G4", "C5", "Bb4", "G4", "E4", "C4" };
    static PduiMetronome metronome = { .bpm = 240.0f };
    static int beat;
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when))
        play(pdui_note(tune[beat++ % 8]), 0.2f, when);
}

static void s_scale_note(void) {
    static PduiMetronome metronome = { .bpm = 300.0f };
    static int degree;
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when))
        play(pdui_scale_note(pdui_note("A3"), PDUI_SCALE_MINOR_PENTATONIC, degree++), 0.15f, when);
}

static void s_chord_notes(void) { // an arpeggio: the notes of a chord, one by one
    static PduiMetronome metronome = { .bpm = 480.0f };
    static int beat;
    int notes[PDUI_CHORD_MAX];
    int count = pdui_chord_notes(notes, pdui_note("C4"), PDUI_CHORD_MAJOR7);
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when))
        play(notes[beat++ % count], 0.1f, when);
}

static void s_instrument(void) { // a plucked bass, then a slow pad
    static PDSynthInstrument* bass;
    static PDSynthInstrument* pad;

    if (bass == NULL) {
        bass = pdui_instrument((PduiInstrumentStyle){
            .waveform = kWaveformSawtooth, .decay = 0.2f, .sustain = 0.1f, .release = 0.1f });
        pad = pdui_instrument((PduiInstrumentStyle){
            .waveform = kWaveformSine, .attack = 0.5f, .sustain = 1.0f, .release = 0.8f });
    }
    static PduiMetronome metronome = { .bpm = 240.0f };
    static int beat;
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when)) {
        if (beat < 6)
            pd->sound->instrument->playMIDINote(bass, (MIDINote)pdui_note("A2"), 0.5f, 0.2f, when);
        else if (beat == 6)
            pdui_play_chord(pad, pdui_note("A3"), PDUI_CHORD_MINOR7, 0.25f, 1.5f, when);
        beat++;
    }
}

static void s_play_chord(void) {
    static const char* const roots[] = { "C4", "G3", "A3", "F3" };
    static const PduiChord chords[]
        = { PDUI_CHORD_MAJOR, PDUI_CHORD_MAJOR, PDUI_CHORD_MINOR, PDUI_CHORD_MAJOR };
    static PduiMetronome metronome = { .bpm = 80.0f };
    static int beat;
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when)) {
        int i = beat++ % 4;
        pdui_play_chord(piano, pdui_note(roots[i]), chords[i], 0.3f, 0.6f, when);
    }
}

static void s_metronome_next(void) { // a click on every beat, higher on the first of four
    static PduiMetronome metronome = { .bpm = 120.0f };
    static int beat;
    uint32_t when;
    while (pdui_metronome_next(&metronome, &when))
        play(pdui_note(beat++ % 4 == 0 ? "C6" : "C5"), 0.03f, when);
}

static const struct {
    const char* name;
    Sample play;
    float seconds;
} entries[] = {
    { "pdui_note", s_note, 1.8f },
    { "pdui_scale_note", s_scale_note, 2.1f },
    { "pdui_chord_notes", s_chord_notes, 1.8f },
    { "pdui_instrument", s_instrument, 3.2f },
    { "pdui_play_chord", s_play_chord, 2.8f },
    { "pdui_metronome_next", s_metronome_next, 3.8f },
};
#define ENTRIES ((int)(sizeof(entries) / sizeof(entries[0])))

// ---------------------------------------------------------------------------
// Recorder
// ---------------------------------------------------------------------------

#define RATE 44100
#define TAIL (RATE * 7 / 10) // for the last note to fade
#define TAPE (RATE * 6) // longer than any sample
#define LINE 128 // audio samples in a printed line
#define LINES_PER_FRAME 8

static int16_t* tape;
static volatile int recorded; // audio samples so far
static volatile int length; // audio samples to record; 0 = not recording
static int printed;
static int playing = -1;

// Runs in the audio interrupt.
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static int record(SoundEffect* e, int32_t* left, int32_t* right, int count, int active) {
    (void)e, (void)right;
    for (int i = 0; i < count && recorded < length; i++) {
        int32_t level = active ? left[i] / 512 : 0; // Q8.24 to 16 bits
        tape[recorded++] = (int16_t)pdui_clampi(level, INT16_MIN, INT16_MAX);
    }

    return active;
}

static void on_message(const char* name) {
    for (int i = 0; i < ENTRIES; i++) {
        if (strcmp(name, entries[i].name) == 0 && playing < 0) {
            playing = i;
            printed = 0;
            recorded = 0;
            length = (int)(entries[i].seconds * RATE) + TAIL;
        }
    }
}

static void print_line(void) {
    static const char digits[] = "0123456789abcdef";
    char line[LINE * 4 + 1];
    int used = 0;
    for (int i = 0; i < LINE && printed < length; i++, printed++) {
        uint16_t bits = (uint16_t)tape[printed];
        for (int shift = 12; shift >= 0; shift -= 4)
            line[used++] = digits[(bits >> shift) & 15];
    }
    line[used] = '\0';
    pd->system->logToConsole("tape %d %s", printed, line);
}

void sounds_update(void) {
    if (playing < 0)
        return;

    if (recorded < length - TAIL)
        entries[playing].play();

    if (recorded < length)
        return;
    for (int i = 0; i < LINES_PER_FRAME && printed < length; i++)
        print_line();

    if (printed == length) {
        pd->system->logToConsole("tape end %d", length);
        length = 0;
        playing = -1;
    }
}

void sounds_init(PlaydateAPI* api) {
    pd = api;
    tape = pd->system->realloc(NULL, TAPE * sizeof(*tape));

    if (tape == NULL)
        return;
    piano = pdui_instrument((PduiInstrumentStyle){ .waveform = kWaveformTriangle,
        .attack = 0.01f,
        .decay = 0.3f,
        .sustain = 0.3f,
        .release = 0.4f });
    pd->sound->channel->addEffect(
        pd->sound->getDefaultChannel(), pd->sound->effect->newEffect(record, NULL));
    pd->system->setSerialMessageCallback(on_message);
}
