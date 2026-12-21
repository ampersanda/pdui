// pdui_test: widget tests that run on your computer, like flutter_test.
//
// Add src/pdui_test/*.c to a test program, not to the game. A fake Playdate
// stands in for the device: every character is 8 x 10 px, and drawing goes
// nowhere. docs/testing.md has examples. Needs clang or gcc.

#ifndef PDUI_TEST_H
#define PDUI_TEST_H

#include "pdui_internal.h" // for the widget kinds

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

// Defines a test, and adds the test to the ones that pdui_run_tests runs. Each
// starts with a fresh fake Playdate.
#define PDUI_TEST(name)                                                                            \
    static void name(void);                                                                        \
    __attribute__((constructor)) static void name##_add(void) {                                    \
        pdui_test_add(#name, name);                                                                \
    }                                                                                              \
    static void name(void)

typedef void (*PduiTestFn)(void);
void pdui_test_add(const char* name, PduiTestFn fn);

// Runs the tests whose name contains `only`, or all for NULL. Returns the exit
// code for main: 0 when everything passed.
int pdui_run_tests(const char* only);

#define PDUI_CHECK(condition)                                                                      \
    do {                                                                                           \
        if (!(condition))                                                                          \
            pdui_test_fail(__FILE__, __LINE__, "%s", #condition);                                  \
    } while (0)

void pdui_test_fail(const char* file, int line, const char* format, ...)
    __attribute__((format(printf, 3, 4)));

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------

typedef PduiWidget* (*PduiTestBuildFn)(PduiArena* arena, void* userdata);

// Runs one frame of 20 ms: builds the tree, applies focus, then lays out and
// paints on the whole screen. Focus starts on the first button. A tree that
// already has a focused button keeps that one.
void pdui_pump(PduiTestBuildFn build, void* userdata);

// Runs `seconds` of frames, for animations and timers.
void pdui_pump_for(PduiTestBuildFn build, void* userdata, float seconds);

// Lays out and paints a single widget in at most `width` x `height`, and returns
// the size. Allocate the widget from pdui_test_arena.
PduiSize pdui_pump_widget(PduiWidget* widget, float width, float height);
extern PduiArena pdui_test_arena;

// Empties the arena and forgets the drawn text, to pump another widget.
void pdui_test_clear(void);

// ---------------------------------------------------------------------------
// Finders
//
// These search the last frame. Hidden widgets, pages and stack children are
// left out, but the body behind a dialog and rows scrolled away are not.
// ---------------------------------------------------------------------------

typedef struct {
    int count;
    PduiRect rect; // of the first match, in screen px
    PduiWidget* button; // around the first match, or NULL
    char what[64]; // for the failure message
} PduiFinder;

PduiFinder pdui_find_text(const char* text); // the whole text
PduiFinder pdui_find_text_containing(const char* part);
PduiFinder pdui_find_kind(PduiWidgetKind kind); // such as PDUI_WIDGET_SLIDER

#define PDUI_FINDS_NOTHING 0
#define PDUI_FINDS_ONE 1
#define PDUI_FINDS_SOME (-1)

// Fails unless the finder has `expected` matches: one of the above, or a number.
#define pdui_expect(finder, expected) pdui_expect_at(__FILE__, __LINE__, finder, expected)
void pdui_expect_at(const char* file, int line, PduiFinder finder, int expected);

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

// Presses buttons, such as kButtonA. A runs the focused button, and the d-pad
// moves the focus. The next frame also sees them in getButtonState.
void pdui_press(PDButtons buttons);

// Focuses the button around the first match and presses A. Fails when there is
// no such button, or when a dialog covers the button.
#define pdui_tap(finder) pdui_tap_at(__FILE__, __LINE__, finder)
void pdui_tap_at(const char* file, int line, PduiFinder finder);

void pdui_turn_crank(float degrees); // for getCrankChange in the next frame

// ---------------------------------------------------------------------------
// The fake Playdate
// ---------------------------------------------------------------------------

// The response to every request from now on. A request is answered one frame
// after the frame that first shows the waiting state. Status 0 = no Wi-Fi.
// Until this is called, the server answers with status 400.
void pdui_fake_response(int status, const char* body);

// The reply to permission requests, kAccessAllow at first. After kAccessAsk,
// pdui_fake_answer plays the part of the player.
void pdui_fake_permission(enum accessReply reply);
void pdui_fake_answer(bool allowed);

typedef struct {
    char text[64];
    int x;
    int y;
} PduiDrawnText;

// Replace any function in here to fake more, for example
// `pdui_fake.system.getLanguage = my_language;`. A call to a function without a
// fake ends the tests with a message. Every test starts from the defaults.
typedef struct {
    PlaydateAPI api;
    struct playdate_sys system;
    struct playdate_graphics graphics;
    struct playdate_video video;
    struct playdate_videostream videostream;
    struct playdate_tilemap tilemap;
    struct playdate_display display;
    struct playdate_sound sound;
    struct playdate_sound_channel channel;
    struct playdate_sound_synth synth;
    struct playdate_sound_instrument instrument;
    struct playdate_sound_effect effect;
    struct playdate_network network;
    struct playdate_http http;

    // What the device reports.
    PDButtons pushed;
    float crank_change;
    float crank_angle;
    int crank_docked;
    int reduce_flashing;
    float battery; // percent
    WifiStatus wifi;
    unsigned int epoch; // seconds
    unsigned int milliseconds; // since launch
    uint32_t sound_time; // 44100 per second

    // What pdui did.
    PduiDrawnText drawn[64]; // the texts of the last frame; the first 64
    int drawn_count;
    LCDFont* font; // the one in use
    int tracking;
    int notes_played;
    int allocations; // system->realloc blocks not freed yet
    PDCallbackFunction* update; // from setUpdateCallback
    void* update_userdata;
} PduiFake;
extern PduiFake pdui_fake;

// Private: between pdui_test.c and pdui_fake.c.
void pdui_fake_reset(void);
void pdui_fake_begin_frame(void);
void pdui_fake_end_frame(void);

#endif // PDUI_TEST_H
