# Sound

Helpers for notes, scales, chords and timing, in the style of
[Overtone](https://overtone.github.io). The SDK's own synths make the sound.

```c
static PDSynthInstrument* piano;
static PduiMetronome metronome = { .bpm = 120 };
static int beat;

// Once, after pdui_init:
piano = pdui_instrument((PduiInstrumentStyle){
    .waveform = kWaveformTriangle, .attack = 0.01f, .decay = 0.3f, .sustain = 0.3f, .release = 0.4f });

// Every frame:
static const char* const roots[] = { "C4", "G3", "A3", "F3" };
static const PduiChord chords[] = {
    PDUI_CHORD_MAJOR, PDUI_CHORD_MAJOR, PDUI_CHORD_MINOR, PDUI_CHORD_MAJOR };
uint32_t when;
while (pdui_metronome_next(&metronome, &when)) {
    int i = beat++ / 4 % 4;
    pdui_play_chord(piano, pdui_note(roots[i]), chords[i], 0.4f, 0.4f, when);
}
```

| Overtone | pdui |
|---|---|
| `(note :C4)` | `pdui_note("C4")` |
| `(chord :C4 :major)` | `pdui_chord_notes(notes, 60, PDUI_CHORD_MAJOR)` |
| `(scale :C4 :minor)`, `degrees->pitches` | `pdui_scale_note(60, PDUI_SCALE_MINOR, degree)` |
| `definst` | `pdui_instrument` |
| `(metronome 120)`, `at`, `apply-by` | `PduiMetronome`, `pdui_metronome_next` |
| `midi->hz` | the SDK's `pd_noteToFrequency` |

For one note, call the SDK: `pd->sound->instrument->playMIDINote(piano, note, volume, seconds, when)`.

The metronome hands out beats up to 0.1 s early, with the exact time to play
each. That keeps the rhythm even when a frame runs late.

The demo's *synth* page (`example/page_synth.c`) is a step sequencer built from
these, with a filter on the crank.
