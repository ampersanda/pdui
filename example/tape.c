#include "tape.h"

#include "pdui.h"

#include <string.h>

#define RATE 44100
#define LINE 128 // audio samples in a printed line
#define LINES_PER_FRAME 8

static PlaydateAPI* pd;
static int16_t* tape;
static int capacity; // audio samples
static uint32_t started; // in SDK sound time, which counts audio samples
static volatile int length; // audio samples to record; 0 = not recording
static int printed;

// Runs in the audio interrupt, but not while the channel is silent. So each part
// goes where the clock says, and the silence stays zero.
// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static int record(SoundEffect* e, int32_t* left, int32_t* right, int count, int active) {
    (void)e, (void)right;
    int at = (int)(pd->sound->getCurrentTime() - started);
    for (int i = 0; active && i < count && at >= 0 && at + i < length; i++)
        tape[at + i] = (int16_t)pdui_clampi(left[i] / 512, INT16_MIN, INT16_MAX); // from Q8.24

    return active;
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

void tape_init(PlaydateAPI* api, float seconds) {
    pd = api;
    capacity = (int)(seconds * RATE);
    tape = pd->system->realloc(NULL, (size_t)capacity * sizeof(*tape));

    if (tape == NULL)
        capacity = 0;
    pd->sound->channel->addEffect(
        pd->sound->getDefaultChannel(), pd->sound->effect->newEffect(record, NULL));
}

void tape_start(float seconds) {
    length = 0; // stops the interrupt while the rest changes
    printed = 0;
    int samples = pdui_clampi((int)(seconds * RATE), 0, capacity);

    if (samples > 0)
        memset(tape, 0, (size_t)samples * sizeof(*tape));
    started = pd->sound->getCurrentTime();
    length = samples;
}

int tape_is_full(void) {
    return length > 0 && (int)(pd->sound->getCurrentTime() - started) >= length;
}

int tape_send(void) {
    for (int i = 0; i < LINES_PER_FRAME && printed < length; i++)
        print_line();

    if (printed < length)
        return 0;
    pd->system->logToConsole("tape end %d", length);
    length = 0;

    return 1;
}

#ifdef PDUI_DUMP
const int16_t* tape_samples(int* count) {
    *count = length;

    return tape;
}
#endif
