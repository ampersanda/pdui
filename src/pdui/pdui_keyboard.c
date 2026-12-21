// The on-screen keyboard and TextField. The layout follows the Nintendo Switch
// keyboard.

#include "pdui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Key grid
// ---------------------------------------------------------------------------

#define PDUI_KB_COLS 10
#define PDUI_KB_CHAR_ROWS 4
#define PDUI_KB_ROWS (PDUI_KB_CHAR_ROWS + 1) // plus shift, space, del and ok

static const char pdui_kb_chars[PDUI_KB_CHAR_ROWS][PDUI_KB_COLS] = {
    { '1', '2', '3', '4', '5', '6', '7', '8', '9', '0' },
    { 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p' },
    { 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', '-' },
    { 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '?' },
};

static const char pdui_kb_chars_shift[PDUI_KB_CHAR_ROWS][PDUI_KB_COLS] = {
    { '!', '@', '#', '$', '%', '^', '&', '*', '(', ')' },
    { 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P' },
    { 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', '_' },
    { 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ';', ':', '\'' },
};

static char pdui_kb_char_at(const PduiKeyboardState* state, int row, int col) {
    return state->shift ? pdui_kb_chars_shift[row][col] : pdui_kb_chars[row][col];
}

typedef enum {
    PDUI_KB_KEY_SHIFT,
    PDUI_KB_KEY_SPACE,
    PDUI_KB_KEY_DEL,
    PDUI_KB_KEY_OK,
} PduiKbSpecial;

static const struct {
    int start; // columns [start, end)
    int end;
    const char* label;
} pdui_kb_specials[] = {
    [PDUI_KB_KEY_SHIFT] = { 0, 2, "shift" },
    [PDUI_KB_KEY_SPACE] = { 2, 6, "space" },
    [PDUI_KB_KEY_DEL] = { 6, 8, "del" },
    [PDUI_KB_KEY_OK] = { 8, 10, "ok" },
};
#define PDUI_KB_SPECIAL_COUNT 4

static PduiKbSpecial pdui_kb_special_at(int col) {
    for (int i = 0; i < PDUI_KB_SPECIAL_COUNT; i++) {
        if (col < pdui_kb_specials[i].end)
            return (PduiKbSpecial)i;
    }

    return PDUI_KB_KEY_OK;
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------

void pdui_keyboard_init(PduiKeyboardState* state, char* buffer, size_t capacity) {
    state->text = buffer;
    state->capacity = capacity;
    state->len = 0;

    if (buffer != NULL && capacity > 0) {
        buffer[capacity - 1] = '\0';
        state->len = strlen(buffer);
    }
    state->row = 1; // the letters
    state->col = 0;
    state->shift = 0;
}

static PduiKeyboardEvent pdui_kb_backspace(PduiKeyboardState* state) {
    if (state->text == NULL || state->len == 0)
        return PDUI_KEYBOARD_IDLE;
    do {
        state->len--;
    } while (state->len > 0 && pdui_is_continuation(state->text[state->len]));
    state->text[state->len] = '\0';

    return PDUI_KEYBOARD_CHANGED;
}

static PduiKeyboardEvent pdui_kb_append(PduiKeyboardState* state, char ch) {
    if (state->text == NULL || state->len + 1 >= state->capacity)
        return PDUI_KEYBOARD_IDLE;
    state->text[state->len++] = ch;
    state->text[state->len] = '\0';

    return PDUI_KEYBOARD_CHANGED;
}

PduiKeyboardEvent pdui_keyboard_handle(PduiKeyboardState* state, PDButtons pushed) {
    if (state == NULL)
        return PDUI_KEYBOARD_IDLE;
    state->row = (int)pdui_clampf((float)state->row, 0.0f, (float)(PDUI_KB_ROWS - 1));
    state->col = (int)pdui_clampf((float)state->col, 0.0f, (float)(PDUI_KB_COLS - 1));

    if (state->row == PDUI_KB_ROWS - 1 && (pushed & (kButtonLeft | kButtonRight))) {
        // The bottom row's keys are wider than one column: step a whole key.
        int key = (int)pdui_kb_special_at(state->col);
        key += (pushed & kButtonRight) ? 1 : PDUI_KB_SPECIAL_COUNT - 1;
        state->col = pdui_kb_specials[key % PDUI_KB_SPECIAL_COUNT].start;
    } else if (pushed & kButtonLeft) {
        state->col = (state->col + PDUI_KB_COLS - 1) % PDUI_KB_COLS;
    } else if (pushed & kButtonRight) {
        state->col = (state->col + 1) % PDUI_KB_COLS;
    }

    if ((pushed & kButtonUp) && state->row > 0)
        state->row--;

    if ((pushed & kButtonDown) && state->row < PDUI_KB_ROWS - 1)
        state->row++;

    if (pushed & kButtonB)
        return pdui_kb_backspace(state);

    if ((pushed & kButtonA) == 0)
        return PDUI_KEYBOARD_IDLE;

    if (state->row < PDUI_KB_CHAR_ROWS)
        return pdui_kb_append(state, pdui_kb_char_at(state, state->row, state->col));

    switch (pdui_kb_special_at(state->col)) {
    case PDUI_KB_KEY_SHIFT:
        state->shift = !state->shift;
        return PDUI_KEYBOARD_IDLE;
    case PDUI_KB_KEY_SPACE:
        return pdui_kb_append(state, ' ');
    case PDUI_KB_KEY_DEL:
        return pdui_kb_backspace(state);
    case PDUI_KB_KEY_OK:
        return PDUI_KEYBOARD_SUBMIT;
    }

    return PDUI_KEYBOARD_IDLE;
}

// ---------------------------------------------------------------------------
// Widget
// ---------------------------------------------------------------------------

#define PDUI_KB_PAD 6.0f
#define PDUI_KB_GAP 3.0f
#define PDUI_KB_KEY_H 19.0f
#define PDUI_KB_HEIGHT                                                                             \
    (2.0f * PDUI_KB_PAD + PDUI_KB_ROWS * PDUI_KB_KEY_H + (PDUI_KB_ROWS - 1) * PDUI_KB_GAP)

PduiWidget* pdui_keyboard(PduiArena* arena, const PduiKeyboardState* state, LCDFont* font) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_KEYBOARD, NULL);

    if (w == NULL)
        return NULL;
    w->as.keyboard.state = state;
    w->as.keyboard.font = font;

    return w;
}

void pdui_layout_keyboard(PduiWidget* w, PduiConstraints c) {
    pdui_label_resolve_font(&w->as.keyboard.font);
    w->size = pdui_constraints_constrain(
        c, (PduiSize){ pdui_fill(c.max_width, (float)LCD_COLUMNS), PDUI_KB_HEIGHT });
}

static void pdui_kb_draw_key(PlaydateAPI* pd, const PduiLabel* label, PduiRect key, int hot) {
    if (hot) {
        PduiPixels r = pdui_pixels(key.x, key.y, (PduiSize){ key.width, key.height });
        pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, 3, kColorWhite);
    }
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(hot ? kDrawModeCopy : kDrawModeFillWhite);
    pdui_draw_label_centered(pd, label, key);
    pd->graphics->setDrawMode(saved);
}

void pdui_paint_keyboard(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PduiKeyboardState* state = w->as.keyboard.state;
    LCDFont* font = w->as.keyboard.font;

    if (state == NULL || w->size.width < 2.0f * PDUI_KB_PAD)
        return;
    PduiPixels r = pdui_pixels(x, y, w->size);
    pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, 4, kColorBlack);
    float cell_w = (w->size.width - 2.0f * PDUI_KB_PAD - (PDUI_KB_COLS - 1) * PDUI_KB_GAP)
        / (float)PDUI_KB_COLS;
    float stride_x = cell_w + PDUI_KB_GAP;
    float stride_y = PDUI_KB_KEY_H + PDUI_KB_GAP;
    x += PDUI_KB_PAD;
    y += PDUI_KB_PAD;
    for (int row = 0; row < PDUI_KB_CHAR_ROWS; row++) {
        for (int col = 0; col < PDUI_KB_COLS; col++) {
            char ch = pdui_kb_char_at(state, row, col);
            PduiRect key
                = { x + (float)col * stride_x, y + (float)row * stride_y, cell_w, PDUI_KB_KEY_H };
            pdui_kb_draw_key(
                pd, &(PduiLabel){ &ch, 1, font }, key, state->row == row && state->col == col);
        }
    }
    for (int i = 0; i < PDUI_KB_SPECIAL_COUNT; i++) {
        int start = pdui_kb_specials[i].start;
        int span = pdui_kb_specials[i].end - start;
        PduiRect key = { x + (float)start * stride_x, y + (float)PDUI_KB_CHAR_ROWS * stride_y,
            (float)span * stride_x - PDUI_KB_GAP, PDUI_KB_KEY_H };
        int hot = (state->row == PDUI_KB_CHAR_ROWS && (int)pdui_kb_special_at(state->col) == i)
            || (i == PDUI_KB_KEY_SHIFT && state->shift);
        PduiLabel label = pdui_label(pdui_kb_specials[i].label, font);
        pdui_kb_draw_key(pd, &label, key, hot);
    }
}

// ---------------------------------------------------------------------------
// TextField
// ---------------------------------------------------------------------------

void pdui_text_field_init(PduiTextFieldState* state, char* buffer, size_t capacity) {
    memset(state, 0, sizeof(*state));
    pdui_keyboard_init(&state->kb, buffer, capacity);
}

static void pdui_text_field_open(void* userdata) {
    ((PduiTextFieldState*)userdata)->editing = 1;
}

PduiKeyboardEvent pdui_text_field_handle(
    PduiTextFieldState* state, PDButtons current, PDButtons pushed) {
    if (state == NULL || !state->editing)
        return PDUI_KEYBOARD_IDLE;
    // A tap released between two polls only shows up in `pushed`.
    PDButtons held = current | pushed;
    PDButtons keys = pushed & (kButtonA | kButtonB);

    if (pdui_repeat_step(&state->rep_left, (held & kButtonLeft) != 0))
        keys |= kButtonLeft;

    if (pdui_repeat_step(&state->rep_right, (held & kButtonRight) != 0))
        keys |= kButtonRight;

    if (pdui_repeat_step(&state->rep_up, (held & kButtonUp) != 0))
        keys |= kButtonUp;

    if (pdui_repeat_step(&state->rep_down, (held & kButtonDown) != 0))
        keys |= kButtonDown;
    PduiKeyboardEvent event = pdui_keyboard_handle(&state->kb, keys);

    if (event == PDUI_KEYBOARD_SUBMIT)
        state->editing = 0;

    return event;
}

// The end of the text, so the cursor stays visible in a long one.
static PduiWidget* pdui_text_field_tail(PduiArena* arena, PduiConstraints c, void* userdata) {
    PduiLabel label = pdui_label((const char*)userdata, NULL);
    pdui_label_resolve_font(&label.font);
    while (pdui_pd != NULL && label.len > 0 && pdui_label_width(pdui_pd, &label) > c.max_width) {
        do {
            label.text++;
            label.len--;
        } while (pdui_is_continuation(*label.text));
    }

    return pdui_text(arena, label.text, label.font);
}

PduiWidget* pdui_text_field(PduiArena* arena, PduiTextFieldState* state, const char* placeholder,
    int focused, LCDFont* font) {
    if (state == NULL)
        return NULL;
    const char* text = (state->kb.text != NULL) ? state->kb.text : "";

    if (placeholder == NULL)
        placeholder = "";
    PduiWidget* label;

    if (state->editing) {
        char* edited = (char*)pdui_arena_printf(arena, "%s_", text);
        label = pdui_default_text_style(
            arena, font, pdui_layout_builder(arena, pdui_text_field_tail, edited));
    } else {
        label = pdui_text_ellipsis(arena, (state->kb.len > 0) ? text : placeholder, font);
    }

    return pdui_button(arena, focused && !state->editing, pdui_text_field_open, state,
        pdui_decorated_box(arena,
            (PduiDecoration){
                .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = 2.0f },
            pdui_padding(arena, pdui_edge_insets_symmetric(4.0f, 3.0f), label)));
}

PduiWidget* pdui_text_field_keyboard(
    PduiArena* arena, const PduiTextFieldState* state, LCDFont* font) {
    if (state == NULL || !state->editing)
        return NULL;

    return pdui_keyboard(arena, &state->kb, font);
}
