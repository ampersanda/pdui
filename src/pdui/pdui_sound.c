// Notes, scales, chords, instruments and the metronome.

#include "pdui_internal.h"

#define PDUI_SAMPLE_RATE 44100.0f

// How far ahead beats are handed out. Long enough to cover a slow frame.
#define PDUI_METRONOME_LOOKAHEAD 4410

// Semitones above the root. Rows end at `count`.
typedef struct {
    uint8_t count;
    uint8_t steps[12];
} PduiIntervals;

int pdui_note(const char* name) {
    static const uint8_t letters[] = { 9, 11, 0, 2, 4, 5, 7 }; // A to G, above C

    if (name == NULL || name[0] < 'A' || name[0] > 'G')
        return -1;
    int note = letters[*name++ - 'A'];

    if (*name == '#' || *name == 'b')
        note += (*name++ == '#') ? 1 : -1;
    int below = (*name == '-');
    name += below;

    if (*name < '0' || *name > '9' || name[1] != '\0')
        return -1;
    int octave = below ? -(*name - '0') : *name - '0';
    note += (octave + 1) * 12;

    return (note >= 0 && note <= 127) ? note : -1;
}

int pdui_scale_note(int root, PduiScale scale, int degree) {
    static const PduiIntervals scales[] = {
        [PDUI_SCALE_MAJOR] = { 7, { 0, 2, 4, 5, 7, 9, 11 } },
        [PDUI_SCALE_MINOR] = { 7, { 0, 2, 3, 5, 7, 8, 10 } },
        [PDUI_SCALE_MAJOR_PENTATONIC] = { 5, { 0, 2, 4, 7, 9 } },
        [PDUI_SCALE_MINOR_PENTATONIC] = { 5, { 0, 3, 5, 7, 10 } },
        [PDUI_SCALE_BLUES] = { 6, { 0, 3, 5, 6, 7, 10 } },
        [PDUI_SCALE_DORIAN] = { 7, { 0, 2, 3, 5, 7, 9, 10 } },
        [PDUI_SCALE_CHROMATIC] = { 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    const PduiIntervals* s = &scales[scale];
    int step = ((degree % s->count) + s->count) % s->count;

    return root + (degree - step) / s->count * 12 + s->steps[step];
}

int pdui_chord_notes(int notes[PDUI_CHORD_MAX], int root, PduiChord chord) {
    static const PduiIntervals chords[] = {
        [PDUI_CHORD_MAJOR] = { 3, { 0, 4, 7 } },
        [PDUI_CHORD_MINOR] = { 3, { 0, 3, 7 } },
        [PDUI_CHORD_DIMINISHED] = { 3, { 0, 3, 6 } },
        [PDUI_CHORD_AUGMENTED] = { 3, { 0, 4, 8 } },
        [PDUI_CHORD_SUS2] = { 3, { 0, 2, 7 } },
        [PDUI_CHORD_SUS4] = { 3, { 0, 5, 7 } },
        [PDUI_CHORD_MAJOR7] = { 4, { 0, 4, 7, 11 } },
        [PDUI_CHORD_MINOR7] = { 4, { 0, 3, 7, 10 } },
        [PDUI_CHORD_DOMINANT7] = { 4, { 0, 4, 7, 10 } },
    };
    const PduiIntervals* c = &chords[chord];
    for (int i = 0; i < c->count; i++)
        notes[i] = root + c->steps[i];

    return c->count;
}

PDSynthInstrument* pdui_instrument(PduiInstrumentStyle style) {
    if (pdui_pd == NULL)
        return NULL;
    const struct playdate_sound* sound = pdui_pd->sound;
    PDSynthInstrument* instrument = sound->instrument->newInstrument();

    if (instrument == NULL)
        return NULL;
    sound->channel->addSource(sound->getDefaultChannel(), (SoundSource*)instrument);
    for (int i = 0; i < ((style.voices > 0) ? style.voices : 4); i++) {
        PDSynth* voice = sound->synth->newSynth();

        if (voice == NULL)
            break;
        sound->synth->setWaveform(voice, style.waveform);
        sound->synth->setAttackTime(voice, style.attack);
        sound->synth->setDecayTime(voice, style.decay);
        sound->synth->setSustainLevel(voice, style.sustain);
        sound->synth->setReleaseTime(voice, style.release);
        sound->instrument->addVoice(instrument, voice, 0.0f, 127.0f, 0.0f);
    }

    return instrument;
}

void pdui_play_chord(PDSynthInstrument* instrument, int root, PduiChord chord, float volume,
    float seconds, uint32_t when) {
    if (pdui_pd == NULL || instrument == NULL)
        return;
    int notes[PDUI_CHORD_MAX];
    int count = pdui_chord_notes(notes, root, chord);
    for (int i = 0; i < count; i++)
        pdui_pd->sound->instrument->playMIDINote(
            instrument, (MIDINote)notes[i], volume, seconds, when);
}

int pdui_metronome_next(PduiMetronome* m, uint32_t* when) {
    if (pdui_pd == NULL || m->bpm <= 0.0f)
        return 0;
    uint32_t now = pdui_pd->sound->getCurrentTime();

    // The clock wraps after a day, so compare the difference.
    if (!m->running || (int32_t)(m->next - now) < 0) {
        m->running = 1; // starting, or back from a pause: skip what was missed
        m->next = now;
    }

    if ((int32_t)(m->next - now) > PDUI_METRONOME_LOOKAHEAD)
        return 0;
    *when = m->next;
    m->next += (uint32_t)(PDUI_SAMPLE_RATE * 60.0f / m->bpm + 0.5f);

    return 1;
}
