// The sound samples: one per sound function, for the clips on the docs site.
// Part of the catalog. Send a function's name over USB, and the Playdate plays
// the sample, then prints what was heard as hex. docs/record.py does both.

#include "sounds.h"

#include "pdui.h"
#include "tape.h"

#include <string.h>

static PlaydateAPI* pd; // from eventHandler
static PDSynthInstrument* piano; // see pdui_instrument

typedef void (*Sample)(void); // called each frame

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

static void s_metronome_next(void) { // a click on each beat, higher on the first of four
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
// Playing on request
// ---------------------------------------------------------------------------

#define TAIL 0.7f // seconds for the last note to fade
#define LONGEST 6.0f // seconds, more than any sample

static int playing = -1;
static float left; // seconds of the sample

static void on_message(const char* name) {
    for (int i = 0; i < ENTRIES; i++) {
        if (strcmp(name, entries[i].name) == 0 && playing < 0) {
            playing = i;
            left = entries[i].seconds;
            pd->system->resetElapsedTime();
            tape_start(entries[i].seconds + TAIL);
        }
    }
}

void sounds_update(void) {
    if (playing < 0)
        return;
    left -= pd->system->getElapsedTime();
    pd->system->resetElapsedTime();

    if (left > 0.0f)
        entries[playing].play();

    if (tape_is_full() && tape_send())
        playing = -1;
}

void sounds_init(PlaydateAPI* api) {
    pd = api;
    tape_init(pd, LONGEST);
    piano = pdui_instrument((PduiInstrumentStyle){ .waveform = kWaveformTriangle,
        .attack = 0.01f,
        .decay = 0.3f,
        .sustain = 0.3f,
        .release = 0.4f });
    pd->system->setSerialMessageCallback(on_message);
}
