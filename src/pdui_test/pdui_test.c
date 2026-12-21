// The test runner, frames, finders and input.

#include "pdui_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define PDUI_MAX_TESTS 1024

// ---------------------------------------------------------------------------
// Runner
// ---------------------------------------------------------------------------

static struct {
    const char* name;
    PduiTestFn fn;
} tests[PDUI_MAX_TESTS];
static int test_count;
static int failures; // in the running test

static PduiWidget* root; // of the last frame
static int focus;
static int sets_focus; // the tree has its own focused button

void pdui_test_add(const char* name, PduiTestFn fn) {
    if (test_count == PDUI_MAX_TESTS) {
        printf("more than %d tests: raise PDUI_MAX_TESTS\n", PDUI_MAX_TESTS);
        return;
    }
    tests[test_count].name = name;
    tests[test_count++].fn = fn;
}

void pdui_test_fail(const char* file, int line, const char* format, ...) {
    va_list args;
    va_start(args, format);
    printf("  %s:%d: ", file, line);
    vprintf(format, args);
    printf("\n");
    va_end(args);
    failures++;
}

int pdui_run_tests(const char* only) {
    int ran = 0;
    int failed = 0;
    for (int i = 0; i < test_count; i++) {
        if (only != NULL && strstr(tests[i].name, only) == NULL)
            continue;
        failures = 0;
        focus = 0;
        pdui_fake_reset();
        pdui_test_clear();
        tests[i].fn();
        ran++;

        if (failures > 0) {
            printf("FAILED %s\n", tests[i].name);
            failed++;
        }
    }

    if (ran == 0)
        printf("no tests to run\n");
    else if (failed > 0)
        printf("%d of %d tests failed\n", failed, ran);
    else
        printf("all %d tests passed\n", ran);

    return failed > 0 || ran == 0;
}

// ---------------------------------------------------------------------------
// Tree
// ---------------------------------------------------------------------------

typedef void (*PduiVisit)(PduiWidget* w, PduiRect rect, PduiWidget* button, void* ctx);

static void visit(PduiWidget* w, float x, float y, PduiWidget* button, PduiVisit fn, void* ctx) {
    if (w == NULL)
        return;

    if (w->kind == PDUI_WIDGET_BUTTON)
        button = w;
    fn(w, (PduiRect){ x, y, w->size.width, w->size.height }, button, ctx);

    if (w->kind == PDUI_WIDGET_OFFSET_BOX) {
        x += w->as.offset_box.dx;
        y += w->as.offset_box.dy;
    }

    if (w->kind == PDUI_WIDGET_OVERLAY && w->as.overlay.dialog != NULL && w->child != NULL)
        visit(w->child, x + w->child->rel_x, y + w->child->rel_y, button, fn, ctx);
    PduiChildren children = pdui_reachable_children(w);
    for (int i = 0; i < children.count; i++) {
        PduiWidget* child = children.list[i];
        visit(child, x + child->rel_x, y + child->rel_y, button, fn, ctx);
    }
}

static void find_focused(PduiWidget* w, PduiRect rect, PduiWidget* button, void* ctx) {
    (void)rect, (void)button;

    if (w->kind == PDUI_WIDGET_BUTTON && w->as.button.focused)
        *(PduiWidget**)ctx = w;
}

static void clear_focus(PduiWidget* w, PduiRect rect, PduiWidget* button, void* ctx) {
    (void)rect, (void)button, (void)ctx;

    if (w->kind == PDUI_WIDGET_BUTTON)
        w->as.button.focused = 0;
}

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------

PduiArena pdui_test_arena;

void pdui_test_clear(void) {
    static uint8_t memory[256 * 1024];
    memset(memory, 0xA5, sizeof(memory)); // a reused arena is full of old widgets
    pdui_arena_init(&pdui_test_arena, memory, sizeof(memory));
    pdui_fake.drawn_count = 0;
    root = NULL;
}

void pdui_pump(PduiTestBuildFn build, void* userdata) {
    pdui_test_clear();
    pdui_fake_begin_frame();
    root = build(&pdui_test_arena, userdata);
    PduiWidget* focused = NULL;
    visit(root, 0.0f, 0.0f, NULL, find_focused, (void*)&focused);

    sets_focus = (focused != NULL);

    if (!sets_focus && focus >= pdui_focus_apply(root, focus)) {
        focus = 0; // the focused button is gone
        pdui_focus_apply(root, focus);
    }
    pdui_render_frame(root, &pdui_fake.api);
    pdui_fake_end_frame();
}

void pdui_pump_for(PduiTestBuildFn build, void* userdata, float seconds) {
    int frames = (int)(seconds * 50.0f + 0.5f);
    for (int i = 0; i < frames; i++)
        pdui_pump(build, userdata);
}

PduiSize pdui_pump_widget(PduiWidget* widget, float width, float height) {
    root = widget;
    PduiSize size = pdui_layout(widget, pdui_constraints_loose(width, height));
    pdui_paint(widget, &pdui_fake.api, 0.0f, 0.0f);

    return size;
}

// ---------------------------------------------------------------------------
// Finders
// ---------------------------------------------------------------------------

typedef struct {
    PduiFinder finder;
    const char* text; // NULL = search by kind
    int whole;
    PduiWidgetKind kind;
} PduiSearch;

static const PduiLabel* label_of(const PduiWidget* w) {
    switch (w->kind) {
    case PDUI_WIDGET_TEXT:
        return &w->as.text.label;
    case PDUI_WIDGET_MARQUEE:
        return &w->as.marquee.label;
    case PDUI_WIDGET_OPTION_SELECTOR:
        return &w->as.option_selector.label;
    default:
        return NULL;
    }
}

static int has_text(const PduiWidget* w, const char* text, int whole) {
    const PduiLabel* label = label_of(w);

    if (label == NULL || label->text == NULL)
        return 0;
    size_t len = strlen(text);

    if (whole)
        return label->len == len && memcmp(label->text, text, len) == 0;
    for (size_t i = 0; i + len <= label->len; i++) {
        if (memcmp(label->text + i, text, len) == 0)
            return 1;
    }

    return 0;
}

static void match(PduiWidget* w, PduiRect rect, PduiWidget* button, void* ctx) {
    PduiSearch* s = ctx;

    if (s->text != NULL ? !has_text(w, s->text, s->whole) : w->kind != s->kind)
        return;

    if (s->finder.count++ == 0) {
        s->finder.rect = rect;
        s->finder.button = button;
    }
}

PduiFinder pdui_find_text(const char* text) {
    PduiSearch s = { .text = text, .whole = 1 };
    snprintf(s.finder.what, sizeof(s.finder.what), "text \"%s\"", text);
    visit(root, 0.0f, 0.0f, NULL, match, &s);

    return s.finder;
}

PduiFinder pdui_find_text_containing(const char* part) {
    PduiSearch s = { .text = part };
    snprintf(s.finder.what, sizeof(s.finder.what), "text containing \"%s\"", part);
    visit(root, 0.0f, 0.0f, NULL, match, &s);

    return s.finder;
}

PduiFinder pdui_find_kind(PduiWidgetKind kind) {
    PduiSearch s = { .kind = kind };
    snprintf(s.finder.what, sizeof(s.finder.what), "widget kind %d", (int)kind);
    visit(root, 0.0f, 0.0f, NULL, match, &s);

    return s.finder;
}

static void print_text(PduiWidget* w, PduiRect rect, PduiWidget* button, void* ctx) {
    (void)rect, (void)button, (void)ctx;
    const PduiLabel* label = label_of(w);

    if (label != NULL && label->text != NULL)
        printf("    \"%.*s\"\n", (int)label->len, label->text);
}

static void print_texts(void) {
    printf("    the texts in the last frame:\n");
    visit(root, 0.0f, 0.0f, NULL, print_text, NULL);
}

void pdui_expect_at(const char* file, int line, PduiFinder finder, int expected) {
    if (expected == PDUI_FINDS_SOME ? finder.count > 0 : finder.count == expected)
        return;

    if (expected == PDUI_FINDS_SOME)
        pdui_test_fail(file, line, "expected some of %s, found none", finder.what);
    else
        pdui_test_fail(
            file, line, "expected %d of %s, found %d", expected, finder.what, finder.count);
    print_texts();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void pdui_press(PDButtons buttons) {
    pdui_fake.pushed |= buttons;
    focus = pdui_focus_move(root, focus, buttons);

    if (!sets_focus)
        pdui_focus_apply(root, focus);
    pdui_dispatch_press(root, buttons);
}

void pdui_tap_at(const char* file, int line, PduiFinder finder) {
    if (finder.button == NULL) {
        pdui_test_fail(file, line, "no button around %s, found %d", finder.what, finder.count);
        print_texts();
        return;
    }
    int count = pdui_focus_apply(root, -1);
    for (int i = 0; i < count; i++) { // so that the d-pad moves on from here
        pdui_focus_apply(root, i);

        if (finder.button->as.button.focused)
            focus = i;
    }
    visit(root, 0.0f, 0.0f, NULL, clear_focus, NULL);
    finder.button->as.button.focused = 1;
    pdui_fake.pushed |= kButtonA;

    if (!pdui_dispatch_press(root, kButtonA))
        pdui_test_fail(file, line, "the button around %s takes no presses", finder.what);
}

void pdui_turn_crank(float degrees) {
    pdui_fake.crank_docked = 0;
    pdui_fake.crank_change += degrees;
    pdui_fake.crank_angle = fmodf(pdui_fake.crank_angle + degrees + 3600.0f, 360.0f);
}
