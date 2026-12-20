// Switch-style on-screen keyboard: state machine (pui_keyboard_handle) and
// the panel widget. The Playdate C API exposes no system keyboard, so text
// entry needs one drawn in-game; the layout follows the Nintendo Switch
// keyboard — a dark panel, a digit row over three qwerty rows, and a bottom
// shift/space/del/ok row — mapped to the Playdate's controls: d-pad moves
// the highlight, A presses the key, B is backspace.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Key grid
// ---------------------------------------------------------------------------

#define PUI_KB_COLS 10
#define PUI_KB_CHAR_ROWS 4
#define PUI_KB_ROWS (PUI_KB_CHAR_ROWS + 1) // + the shift/space/del/ok row

static const char pui_kb_chars[PUI_KB_CHAR_ROWS][PUI_KB_COLS] = {
    { '1', '2', '3', '4', '5', '6', '7', '8', '9', '0' },
    { 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p' },
    { 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', '-' },
    { 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '?' },
};

// The shift layer, as on the Switch: letters go uppercase, everything else
// becomes a symbol (digits take their US-layout punctuation).
static const char pui_kb_chars_shift[PUI_KB_CHAR_ROWS][PUI_KB_COLS] = {
    { '!', '@', '#', '$', '%', '^', '&', '*', '(', ')' },
    { 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P' },
    { 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', '_' },
    { 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ';', ':', '\'' },
};

// The character the key at (row, col) produces under the current shift
// state; layout/paint and the press handler share this so what you see is
// always what you type.
static char pui_kb_char_at(const PuiKeyboardState* state, int row, int col) {
    return state->shift ? pui_kb_chars_shift[row][col] : pui_kb_chars[row][col];
}

// Bottom-row keys as [start_col, end_col) spans of the 10-column grid.
typedef enum {
    PUI_KB_KEY_SHIFT,
    PUI_KB_KEY_SPACE,
    PUI_KB_KEY_DEL,
    PUI_KB_KEY_OK,
} PuiKbSpecial;

static const struct {
    int start;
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
    state->row = 1; // start on the qwerty row, like the Switch cursor
    state->col = 0;
    state->shift = 0;
}

static PuiKeyboardEvent pui_kb_backspace(PuiKeyboardState* state) {
    if (state->text == NULL || state->len == 0)
        return PUI_KEYBOARD_IDLE;
    state->len--;
    state->text[state->len] = '\0';
    return PUI_KEYBOARD_CHANGED;
}

static PuiKeyboardEvent pui_kb_append(PuiKeyboardState* state, char ch) {
    if (state->text == NULL || state->len + 1 >= state->capacity)
        return PUI_KEYBOARD_IDLE; // buffer full: swallow the key
    state->text[state->len++] = ch;
    state->text[state->len] = '\0';
    return PUI_KEYBOARD_CHANGED;
}

PuiKeyboardEvent pui_keyboard_handle(PuiKeyboardState* state, PDButtons pushed) {
    if (state == NULL)
        return PUI_KEYBOARD_IDLE;
    state->row = (int)pui_clampf((float)state->row, 0.0f, (float)(PUI_KB_ROWS - 1));
    state->col = (int)pui_clampf((float)state->col, 0.0f, (float)(PUI_KB_COLS - 1));
    if (pushed & kButtonLeft)
        state->col = (state->col + PUI_KB_COLS - 1) % PUI_KB_COLS;
    if (pushed & kButtonRight)
        state->col = (state->col + 1) % PUI_KB_COLS;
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

// Panel metrics. Height is fixed: pad + 5 key rows + 4 gaps + pad.
#define PUI_KB_PAD 6.0f
#define PUI_KB_GAP 3.0f
#define PUI_KB_KEY_H 19.0f
#define PUI_KB_HEIGHT (2.0f * PUI_KB_PAD + 5.0f * PUI_KB_KEY_H + 4.0f * PUI_KB_GAP)

PuiWidget* pui_keyboard(PuiArena* arena, const PuiKeyboardState* state, LCDFont* font) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_KEYBOARD, NULL);
    if (w == NULL)
        return NULL;
    w->as.keyboard.state = state;
    w->as.keyboard.font = font;
    return w;
}

void pui_layout_keyboard(PuiWidget* widget, PuiConstraints constraints) {
    if (widget->as.keyboard.font == NULL)
        widget->as.keyboard.font = pui_ambient_font;
    float w = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : (float)LCD_COLUMNS;
    widget->size = pui_constraints_constrain(constraints, (PuiSize){ w, PUI_KB_HEIGHT });
}

// One key cap: `hot` inverts it (highlight / active shift). Text draws white
// on the dark panel, black when the cap is filled white.
static void pui_kb_draw_key(PlaydateAPI* pd, LCDFont* font, const char* label, size_t len, float kx,
    float ky, float kw, int hot) {
    if (hot)
        pd->graphics->fillRoundRect(
            (int)kx, (int)ky, (int)(kw + 0.5f), (int)PUI_KB_KEY_H, 3, kColorWhite);
    if (font == NULL)
        return;
    float tw = (float)pd->graphics->getTextWidth(font, label, len, kUTF8Encoding, 0);
    float th = (float)pd->graphics->getFontHeight(font);
    LCDBitmapDrawMode saved = pd->graphics->setDrawMode(hot ? kDrawModeCopy : kDrawModeFillWhite);
    pd->graphics->drawText(label, len, kUTF8Encoding, (int)(kx + (kw - tw) * 0.5f),
        (int)(ky + (PUI_KB_KEY_H - th) * 0.5f));
    pd->graphics->setDrawMode(saved);
}

void pui_paint_keyboard(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const PuiKeyboardState* state = widget->as.keyboard.state;
    LCDFont* font = widget->as.keyboard.font;
    float w = widget->size.width;
    if (state == NULL || w < 2.0f * PUI_KB_PAD)
        return;
    pd->graphics->fillRoundRect(
        (int)x, (int)y, (int)(w + 0.5f), (int)(widget->size.height + 0.5f), 4, kColorBlack);
    if (font != NULL)
        pd->graphics->setFont(font);
    float cell_w = (w - 2.0f * PUI_KB_PAD - (PUI_KB_COLS - 1) * PUI_KB_GAP) / (float)PUI_KB_COLS;
    float x0 = x + PUI_KB_PAD;
    float y0 = y + PUI_KB_PAD;
    for (int row = 0; row < PUI_KB_CHAR_ROWS; row++) {
        float ky = y0 + (float)row * (PUI_KB_KEY_H + PUI_KB_GAP);
        for (int col = 0; col < PUI_KB_COLS; col++) {
            char ch = pui_kb_char_at(state, row, col);
            int hot = (state->row == row && state->col == col);
            pui_kb_draw_key(
                pd, font, &ch, 1, x0 + (float)col * (cell_w + PUI_KB_GAP), ky, cell_w, hot);
        }
    }
    float ky = y0 + (float)PUI_KB_CHAR_ROWS * (PUI_KB_KEY_H + PUI_KB_GAP);
    for (int i = 0; i < PUI_KB_SPECIAL_COUNT; i++) {
        int start = pui_kb_specials[i].start;
        int span = pui_kb_specials[i].end - start;
        float kx = x0 + (float)start * (cell_w + PUI_KB_GAP);
        float kw = (float)span * cell_w + (float)(span - 1) * PUI_KB_GAP;
        int hot = (state->row == PUI_KB_CHAR_ROWS && (int)pui_kb_special_at(state->col) == i);
        // The shift cap stays inverted while the sticky shift is on.
        if (i == PUI_KB_KEY_SHIFT && state->shift)
            hot = 1;
        pui_kb_draw_key(
            pd, font, pui_kb_specials[i].label, strlen(pui_kb_specials[i].label), kx, ky, kw, hot);
    }
}

// ---------------------------------------------------------------------------
// TextField (sugar over Button + Keyboard)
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
    // Held d-pad buttons repeat; current|pushed so a tap released between
    // polls still counts as one step.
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

PuiWidget* pui_text_field(PuiArena* arena, PuiTextFieldState* state, const char* placeholder,
    int focused, LCDFont* font) {
    if (state == NULL)
        return NULL;
    const char* shown = state->kb.text;
    if (state->editing) {
        // Append the cursor into a frame-arena copy (kb.text is caller-owned
        // and must not grow past its capacity).
        char* buf = (char*)pui_arena_alloc(arena, state->kb.len + 2);
        if (buf != NULL) {
            memcpy(buf, (state->kb.text != NULL) ? state->kb.text : "", state->kb.len);
            buf[state->kb.len] = '_';
            buf[state->kb.len + 1] = '\0';
            shown = buf;
        }
    } else if (state->kb.len == 0) {
        shown = placeholder;
    }
    PuiWidget* label = (shown != NULL) ? pui_text_ellipsis(arena, shown, font) : NULL;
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
