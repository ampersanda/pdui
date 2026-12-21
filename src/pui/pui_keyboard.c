// The on-screen keyboard and TextField. The layout follows the Nintendo Switch
// keyboard.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Key grid
// ---------------------------------------------------------------------------

#define PUI_KB_COLS 10
#define PUI_KB_CHAR_ROWS 4
#define PUI_KB_ROWS (PUI_KB_CHAR_ROWS + 1) // plus shift, space, del and ok

static const char pui_kb_chars[PUI_KB_CHAR_ROWS][PUI_KB_COLS] = {
    { '1', '2', '3', '4', '5', '6', '7', '8', '9', '0' },
    { 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p' },
    { 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', '-' },
    { 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '?' },
};

static const char pui_kb_chars_shift[PUI_KB_CHAR_ROWS][PUI_KB_COLS] = {
    { '!', '@', '#', '$', '%', '^', '&', '*', '(', ')' },
    { 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P' },
    { 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', '_' },
    { 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ';', ':', '\'' },
};

static char pui_kb_char_at(const PuiKeyboardState* state, int row, int col) {
    return state->shift ? pui_kb_chars_shift[row][col] : pui_kb_chars[row][col];
}

typedef enum {
    PUI_KB_KEY_SHIFT,
    PUI_KB_KEY_SPACE,
    PUI_KB_KEY_DEL,
    PUI_KB_KEY_OK,
} PuiKbSpecial;

static const struct {
    int start; // columns [start, end)
    int end;
    const char* label;
} pui_kb_specials[] = {
    [PUI_KB_KEY_SHIFT] = { 0, 2, "shift" },
    [PUI_KB_KEY_SPACE] = { 2, 6, "space" },
    [PUI_KB_KEY_DEL] = { 6, 8, "del" },
    [PUI_KB_KEY_OK] = { 8, 10, "ok" },
};
#define PUI_KB_SPECIAL_COUNT 4

static PuiKbSpecial pui_kb_special_at(int col) {
    for (int i = 0; i < PUI_KB_SPECIAL_COUNT; i++) {
        if (col < pui_kb_specials[i].end)
            return (PuiKbSpecial)i;
    }
    return PUI_KB_KEY_OK;
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------

void pui_keyboard_init(PuiKeyboardState* state, char* buffer, size_t capacity) {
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

static PuiKeyboardEvent pui_kb_backspace(PuiKeyboardState* state) {
    if (state->text == NULL || state->len == 0)
        return PUI_KEYBOARD_IDLE;
    do {
        state->len--;
    } while (state->len > 0 && pui_is_continuation(state->text[state->len]));
    state->text[state->len] = '\0';
    return PUI_KEYBOARD_CHANGED;
}

static PuiKeyboardEvent pui_kb_append(PuiKeyboardState* state, char ch) {
    if (state->text == NULL || state->len + 1 >= state->capacity)
        return PUI_KEYBOARD_IDLE;
    state->text[state->len++] = ch;
    state->text[state->len] = '\0';
    return PUI_KEYBOARD_CHANGED;
}

PuiKeyboardEvent pui_keyboard_handle(PuiKeyboardState* state, PDButtons pushed) {
    if (state == NULL)
        return PUI_KEYBOARD_IDLE;
    state->row = (int)pui_clampf((float)state->row, 0.0f, (float)(PUI_KB_ROWS - 1));
    state->col = (int)pui_clampf((float)state->col, 0.0f, (float)(PUI_KB_COLS - 1));
    if (state->row == PUI_KB_ROWS - 1 && (pushed & (kButtonLeft | kButtonRight))) {
        // The bottom row's keys are wider than one column: step a whole key.
        int key = (int)pui_kb_special_at(state->col);
        key += (pushed & kButtonRight) ? 1 : PUI_KB_SPECIAL_COUNT - 1;
        state->col = pui_kb_specials[key % PUI_KB_SPECIAL_COUNT].start;
    } else if (pushed & kButtonLeft) {
        state->col = (state->col + PUI_KB_COLS - 1) % PUI_KB_COLS;
    } else if (pushed & kButtonRight) {
        state->col = (state->col + 1) % PUI_KB_COLS;
    }
    if ((pushed & kButtonUp) && state->row > 0)
        state->row--;
    if ((pushed & kButtonDown) && state->row < PUI_KB_ROWS - 1)
        state->row++;
    if (pushed & kButtonB)
        return pui_kb_backspace(state);
    if ((pushed & kButtonA) == 0)
        return PUI_KEYBOARD_IDLE;
    if (state->row < PUI_KB_CHAR_ROWS)
        return pui_kb_append(state, pui_kb_char_at(state, state->row, state->col));
    switch (pui_kb_special_at(state->col)) {
    case PUI_KB_KEY_SHIFT:
        state->shift = !state->shift;
        return PUI_KEYBOARD_IDLE;
    case PUI_KB_KEY_SPACE:
        return pui_kb_append(state, ' ');
    case PUI_KB_KEY_DEL:
        return pui_kb_backspace(state);
    case PUI_KB_KEY_OK:
        return PUI_KEYBOARD_SUBMIT;
    }
    return PUI_KEYBOARD_IDLE;
}

// ---------------------------------------------------------------------------
// Widget
// ---------------------------------------------------------------------------

#define PUI_KB_PAD 6.0f
#define PUI_KB_GAP 3.0f
#define PUI_KB_KEY_H 19.0f
#define PUI_KB_HEIGHT                                                                              \
    (2.0f * PUI_KB_PAD + PUI_KB_ROWS * PUI_KB_KEY_H + (PUI_KB_ROWS - 1) * PUI_KB_GAP)

PuiWidget* pui_keyboard(PuiArena* arena, const PuiKeyboardState* state, LCDFont* font) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_KEYBOARD, NULL);
    if (w == NULL)
        return NULL;
    w->as.keyboard.state = state;
    w->as.keyboard.font = font;
    return w;
}

void pui_layout_keyboard(PuiWidget* w, PuiConstraints c) {
    pui_label_resolve_font(&w->as.keyboard.font);
    w->size = pui_constraints_constrain(
        c, (PuiSize){ pui_fill(c.max_width, (float)LCD_COLUMNS), PUI_KB_HEIGHT });
}

static void pui_kb_draw_key(PlaydateAPI* pd, const PuiLabel* label, PuiRect key, int hot) {
    if (hot) {
        PuiPixels r = pui_pixels(key.x, key.y, (PuiSize){ key.width, key.height });
        pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, 3, kColorWhite);
    }
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(hot ? kDrawModeCopy : kDrawModeFillWhite);
    pui_draw_label_centered(pd, label, key);
    pd->graphics->setDrawMode(saved);
}

void pui_paint_keyboard(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PuiKeyboardState* state = w->as.keyboard.state;
    LCDFont* font = w->as.keyboard.font;
    if (state == NULL || w->size.width < 2.0f * PUI_KB_PAD)
        return;
    PuiPixels r = pui_pixels(x, y, w->size);
    pd->graphics->fillRoundRect(r.x, r.y, r.width, r.height, 4, kColorBlack);
    float cell_w
        = (w->size.width - 2.0f * PUI_KB_PAD - (PUI_KB_COLS - 1) * PUI_KB_GAP) / (float)PUI_KB_COLS;
    float stride_x = cell_w + PUI_KB_GAP;
    float stride_y = PUI_KB_KEY_H + PUI_KB_GAP;
    x += PUI_KB_PAD;
    y += PUI_KB_PAD;
    for (int row = 0; row < PUI_KB_CHAR_ROWS; row++) {
        for (int col = 0; col < PUI_KB_COLS; col++) {
            char ch = pui_kb_char_at(state, row, col);
            PuiRect key
                = { x + (float)col * stride_x, y + (float)row * stride_y, cell_w, PUI_KB_KEY_H };
            pui_kb_draw_key(
                pd, &(PuiLabel){ &ch, 1, font }, key, state->row == row && state->col == col);
        }
    }
    for (int i = 0; i < PUI_KB_SPECIAL_COUNT; i++) {
        int start = pui_kb_specials[i].start;
        int span = pui_kb_specials[i].end - start;
        PuiRect key = { x + (float)start * stride_x, y + (float)PUI_KB_CHAR_ROWS * stride_y,
            (float)span * stride_x - PUI_KB_GAP, PUI_KB_KEY_H };
        int hot = (state->row == PUI_KB_CHAR_ROWS && (int)pui_kb_special_at(state->col) == i)
            || (i == PUI_KB_KEY_SHIFT && state->shift);
        PuiLabel label = pui_label(pui_kb_specials[i].label, font);
        pui_kb_draw_key(pd, &label, key, hot);
    }
}

// ---------------------------------------------------------------------------
// TextField
// ---------------------------------------------------------------------------

void pui_text_field_init(PuiTextFieldState* state, char* buffer, size_t capacity) {
    memset(state, 0, sizeof(*state));
    pui_keyboard_init(&state->kb, buffer, capacity);
}

static void pui_text_field_open(void* userdata) {
    ((PuiTextFieldState*)userdata)->editing = 1;
}

PuiKeyboardEvent pui_text_field_handle(
    PuiTextFieldState* state, PDButtons current, PDButtons pushed) {
    if (state == NULL || !state->editing)
        return PUI_KEYBOARD_IDLE;
    // A tap released between two polls only shows up in `pushed`.
    PDButtons held = current | pushed;
    PDButtons keys = pushed & (kButtonA | kButtonB);
    if (pui_repeat_step(&state->rep_left, (held & kButtonLeft) != 0))
        keys |= kButtonLeft;
    if (pui_repeat_step(&state->rep_right, (held & kButtonRight) != 0))
        keys |= kButtonRight;
    if (pui_repeat_step(&state->rep_up, (held & kButtonUp) != 0))
        keys |= kButtonUp;
    if (pui_repeat_step(&state->rep_down, (held & kButtonDown) != 0))
        keys |= kButtonDown;
    PuiKeyboardEvent event = pui_keyboard_handle(&state->kb, keys);
    if (event == PUI_KEYBOARD_SUBMIT)
        state->editing = 0;
    return event;
}

// The end of the text, so the cursor stays visible in a long one.
static PuiWidget* pui_text_field_tail(PuiArena* arena, PuiConstraints c, void* userdata) {
    PuiLabel label = pui_label((const char*)userdata, NULL);
    pui_label_resolve_font(&label.font);
    while (pui_pd != NULL && label.len > 0 && pui_label_width(pui_pd, &label) > c.max_width) {
        do {
            label.text++;
            label.len--;
        } while (pui_is_continuation(*label.text));
    }
    return pui_text(arena, label.text, label.font);
}

PuiWidget* pui_text_field(PuiArena* arena, PuiTextFieldState* state, const char* placeholder,
    int focused, LCDFont* font) {
    if (state == NULL)
        return NULL;
    const char* text = (state->kb.text != NULL) ? state->kb.text : "";
    if (placeholder == NULL)
        placeholder = "";
    PuiWidget* label;
    if (state->editing) {
        char* edited = (char*)pui_arena_printf(arena, "%s_", text);
        label = pui_default_text_style(
            arena, font, pui_layout_builder(arena, pui_text_field_tail, edited));
    } else {
        label = pui_text_ellipsis(arena, (state->kb.len > 0) ? text : placeholder, font);
    }
    return pui_button(arena, focused && !state->editing, pui_text_field_open, state,
        pui_decorated_box(arena,
            (PuiDecoration){
                .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = 2.0f },
            pui_padding(arena, pui_edge_insets_symmetric(4.0f, 3.0f), label)));
}

PuiWidget* pui_text_field_keyboard(PuiArena* arena, const PuiTextFieldState* state, LCDFont* font) {
    if (state == NULL || !state->editing)
        return NULL;
    return pui_keyboard(arena, &state->kb, font);
}
