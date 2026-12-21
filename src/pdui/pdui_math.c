// Formulas from a part of LaTeX.

#include "pdui_internal.h"

#include <ctype.h>
#include <string.h>

// Measuring and drawing read the text directly, without a tree. A fraction is
// measured before it is drawn, so the work doubles with each level.
#define PDUI_MATH_MAX_DEPTH 6

typedef struct {
    const char* tex;
    LCDFont* font;
    LCDFont* small;
    float written;
    float width;
    float up;
} PduiFormula;

// `up` and `down` are measured from the axis, the height of a minus sign.
typedef struct {
    float width;
    float up;
    float down;
    int stacks; // ^ and _ go above and below, as for a sum
} PduiMathBox;

typedef struct {
    PlaydateAPI* pd;
    LCDFont* small;
    const char* at; // the next character
    float limit; // parts that end past this x are not written yet
    int draw;
    int depth;
} PduiMathPen;

// Most Playdate fonts have no math symbols, so these are drawn as lines. Two
// digits are a point, x then y, and a space lifts the pen. For y, 1 is the top
// of a capital, 3 the top of a small letter, 5 the axis, 7 the line that
// letters stand on and 9 the lowest.
typedef struct {
    const char* name;
    const char* lines;
    int width;
    int kind;
} PduiMathSymbol;

enum { PDUI_MATH_SIGN, PDUI_MATH_LETTER, PDUI_MATH_STACKS };

static const PduiMathSymbol pdui_math_symbols[] = {
    { "alpha", "735537170513335577", 7, PDUI_MATH_LETTER },
    { "beta", "0902113142433414 344546371706", 5, PDUI_MATH_LETTER },
    { "gamma", "03133639 6336", 6, PDUI_MATH_LETTER },
    { "delta", "512112334546371706051433", 5, PDUI_MATH_LETTER },
    { "epsilon", "431304153515061747", 5, PDUI_MATH_LETTER },
    { "theta", "113143453717050311 0444", 5, PDUI_MATH_LETTER },
    { "lambda", "011157 3407", 5, PDUI_MATH_LETTER },
    { "mu", "0309 06173756 5357", 6, PDUI_MATH_LETTER },
    { "pi", "0363 2327 4347", 6, PDUI_MATH_LETTER },
    { "rho", "0905133344463717", 5, PDUI_MATH_LETTER },
    { "sigma", "63230506173746453323", 6, PDUI_MATH_LETTER },
    { "tau", "0353 23263747", 5, PDUI_MATH_LETTER },
    { "phi", "135364665717060413 3139", 6, PDUI_MATH_LETTER },
    { "omega", "13040617273634 364757666453", 6, PDUI_MATH_LETTER },
    { "Gamma", "070151", 5, PDUI_MATH_LETTER },
    { "Delta", "31670731", 6, PDUI_MATH_LETTER },
    { "Sigma", "5101340757", 5, PDUI_MATH_LETTER },
    { "Omega", "07270503115163654767", 6, PDUI_MATH_LETTER },
    { "partial", "122131424537170605143445", 5, PDUI_MATH_LETTER },
    { "nabla", "01613701", 6, PDUI_MATH_LETTER },
    { "infty", "45241405162645647485766645", 8, PDUI_MATH_LETTER },
    { "circ", "14243526160514", 3, PDUI_MATH_LETTER },
    { "-", "0545", 4, PDUI_MATH_SIGN },
    { "times", "0347 0743", 5, PDUI_MATH_SIGN },
    { "div", "0565 3333 3737", 7, PDUI_MATH_SIGN },
    { "cdot", "1515", 3, PDUI_MATH_SIGN },
    { "pm", "3236 0464 0767", 7, PDUI_MATH_SIGN },
    { "le", "510355 0757", 6, PDUI_MATH_SIGN },
    { "ge", "015305 0757", 6, PDUI_MATH_SIGN },
    { "ne", "0454 0656 4218", 6, PDUI_MATH_SIGN },
    { "approx", "041323445463 071626475766", 7, PDUI_MATH_SIGN },
    { "in", "532304062757 0555", 6, PDUI_MATH_SIGN },
    { "to", "0575 537557", 8, PDUI_MATH_SIGN },
    { "Rightarrow", "0454 0656 427548", 8, PDUI_MATH_SIGN },
    { "int", "524132382918", 6, PDUI_MATH_LETTER },
    { "sum", "6101350969", 7, PDUI_MATH_STACKS },
    { "prod", "0171 1119 6169", 8, PDUI_MATH_STACKS },
};

static PduiMathBox pdui_math_row(PduiMathPen* pen, LCDFont* font, float x, float axis);

// A { group }, or one character or command.
static PduiMathBox pdui_math_group(PduiMathPen* pen, LCDFont* font, float x, float axis);

static float pdui_math_height(const PduiMathPen* pen, LCDFont* font) {
    return (float)pen->pd->graphics->getFontHeight(font);
}

static int pdui_math_shows(const PduiMathPen* pen, float right) {
    return pen->draw && right <= pen->limit;
}

static void pdui_math_line(
    const PduiMathPen* pen, float x1, float y1, float x2, float y2, int width) {
    pen->pd->graphics->drawLine(
        pdui_px(x1), pdui_px(y1), pdui_px(x2), pdui_px(y2), width, kColorBlack);
}

// Takes `word` when it comes next. A command must match to its last letter, so
// \right does not take a part of \rightarrow.
static int pdui_math_take(PduiMathPen* pen, const char* word) {
    size_t length = strlen(word);

    if (strncmp(pen->at, word, length) != 0)
        return 0;

    if (word[0] == '\\' && isalpha((unsigned char)pen->at[length]))
        return 0;
    pen->at += length;

    return 1;
}

static int pdui_math_ends(const PduiMathPen* pen) {
    PduiMathPen ahead = *pen;

    return *pen->at == '\0' || *pen->at == '}' || pdui_math_take(&ahead, "\\right");
}

// ---------------------------------------------------------------------------
// Parts
// ---------------------------------------------------------------------------

static PduiMathBox pdui_math_symbol(
    PduiMathPen* pen, const PduiMathSymbol* symbol, float height, float x, float axis) {
    float unit = height * 0.125f;
    int line = (height >= 18.0f) ? 2 : 1;
    PduiMathBox box = { .width = floorf((float)symbol->width * unit) + 3.0f,
        .up = height * 0.5f,
        .down = height * 0.5f,
        .stacks = symbol->kind == PDUI_MATH_STACKS };

    if (!pdui_math_shows(pen, x + box.width))
        return box;
    for (const char* p = symbol->lines; p[2] != '\0'; p += 2) {
        if (p[2] == ' ') { // the next line starts after the space
            p++;
            continue;
        }
        pdui_math_line(pen, x + 1.0f + (float)(p[0] - '0') * unit,
            axis + (float)(p[1] - '5') * unit, x + 1.0f + (float)(p[2] - '0') * unit,
            axis + (float)(p[3] - '5') * unit, line);
    }

    return box;
}

static PduiMathBox pdui_math_letters(
    PduiMathPen* pen, const char* text, size_t bytes, LCDFont* font, float x, float axis) {
    float height = pdui_math_height(pen, font);
    PduiLabel label = { text, bytes, font };
    float width = pdui_label_width(pen->pd, &label);

    if (pdui_math_shows(pen, x + width)) {
        size_t letters = 0;
        for (size_t i = 0; i < bytes; i++)
            letters += !pdui_is_continuation(text[i]);
        pen->pd->graphics->setFont(font);
        pen->pd->graphics->drawText(
            text, letters, kUTF8Encoding, pdui_px(x), pdui_px(axis - height * 0.5f));
    }

    return (PduiMathBox){ .width = width, .up = height * 0.5f, .down = height * 0.5f };
}

static PduiMathBox pdui_math_fraction(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    const char* start = pen->at;
    int draw = pen->draw;
    pen->draw = 0;
    PduiMathBox top = pdui_math_group(pen, font, 0.0f, 0.0f);
    PduiMathBox bottom = pdui_math_group(pen, font, 0.0f, 0.0f);
    pen->draw = draw;
    // Fonts have empty rows above and below the digits, so both move in a little.
    float above = 2.0f + top.down * 0.7f, below = 3.0f + bottom.up * 0.7f;
    float width = ((top.width > bottom.width) ? top.width : bottom.width) + 4.0f;

    if (draw) {
        pen->at = start;
        pdui_math_group(pen, font, x + (width - top.width) * 0.5f, axis - above);
        pdui_math_group(pen, font, x + (width - bottom.width) * 0.5f, axis + below);
    }

    if (pdui_math_shows(pen, x + width))
        pdui_math_line(pen, x + 1.0f, axis, x + width - 1.0f, axis, 2);

    return (PduiMathBox){ .width = width, .up = above + top.up, .down = below + bottom.down };
}

static PduiMathBox pdui_math_root(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    float hook = 9.0f;
    PduiMathBox box = pdui_math_group(pen, font, x + hook, axis);
    float top = axis - box.up - 1.0f, bottom = axis + box.down - 1.0f;
    float right = x + hook + box.width + 1.0f;

    if (pdui_math_shows(pen, right)) {
        pdui_math_line(pen, x + 1.0f, axis + 1.0f, x + 4.0f, bottom, 2);
        pdui_math_line(pen, x + 4.0f, bottom, x + hook - 1.0f, top, 1);
        pdui_math_line(pen, x + hook - 1.0f, top, right, top, 1);
    }

    return (PduiMathBox){ .width = hook + box.width + 2.0f, .up = box.up + 2.0f, .down = box.down };
}

// A line, an arrow or a hat over a group.
static PduiMathBox pdui_math_accent(
    PduiMathPen* pen, char accent, LCDFont* font, float x, float axis) {
    PduiMathBox box = pdui_math_group(pen, font, x, axis);
    float y = axis - box.up, right = x + box.width - 1.0f, middle = x + box.width * 0.5f;

    if (pdui_math_shows(pen, right)) {
        if (accent == 'h') {
            pdui_math_line(pen, middle - 4.0f, y + 3.0f, middle, y, 1);
            pdui_math_line(pen, middle, y, middle + 4.0f, y + 3.0f, 1);
        } else {
            pdui_math_line(pen, x, y, right, y, 1);
        }

        if (accent == 'v') {
            pdui_math_line(pen, right - 3.0f, y - 3.0f, right, y, 1);
            pdui_math_line(pen, right - 3.0f, y + 3.0f, right, y, 1);
        }
    }
    box.up += (accent == 'v') ? 4.0f : 1.0f;

    return box;
}

// Draws ( ) [ ] or | from `top` to `bottom`. Anything else leaves a gap.
static void pdui_math_bracket(
    const PduiMathPen* pen, char bracket, float x, float top, float bottom) {
    int opens = bracket == '(' || bracket == '[';
    float outer = opens ? x + 1.0f : x + 5.0f, inner = opens ? x + 5.0f : x + 1.0f;

    switch (bracket) {
    case '(':
    case ')':
        pdui_math_line(pen, inner, top, outer, top + 5.0f, 2);
        pdui_math_line(pen, outer, top + 5.0f, outer, bottom - 5.0f, 2);
        pdui_math_line(pen, outer, bottom - 5.0f, inner, bottom, 2);
        break;
    case '[':
    case ']':
        pdui_math_line(pen, inner, top, outer, top, 2);
        pdui_math_line(pen, outer, top, outer, bottom, 2);
        pdui_math_line(pen, outer, bottom, inner, bottom, 2);
        break;
    case '|':
        pdui_math_line(pen, x + 3.0f, top, x + 3.0f, bottom, 2);
        break;
    default:
        break;
    }
}

// \left( ... \right), as high as what is between them.
static PduiMathBox pdui_math_brackets(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    float width = 8.0f;
    char left = *pen->at;
    pen->at += left != '\0';
    PduiMathBox box = pdui_math_row(pen, font, x + width, axis);
    char right = '.';

    if (pdui_math_take(pen, "\\right") && *pen->at != '\0')
        right = *pen->at++;

    if (pdui_math_shows(pen, x + width))
        pdui_math_bracket(pen, left, x, axis - box.up + 1.0f, axis + box.down - 1.0f);

    if (pdui_math_shows(pen, x + box.width + 2.0f * width))
        pdui_math_bracket(
            pen, right, x + width + box.width, axis - box.up + 1.0f, axis + box.down - 1.0f);
    box.width += 2.0f * width;
    box.stacks = 0;

    return box;
}

// ---------------------------------------------------------------------------
// Reading
// ---------------------------------------------------------------------------

static PduiMathBox pdui_math_command(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    if (pdui_math_take(pen, "\\frac"))
        return pdui_math_fraction(pen, font, x, axis);

    if (pdui_math_take(pen, "\\sqrt"))
        return pdui_math_root(pen, font, x, axis);

    if (pdui_math_take(pen, "\\left"))
        return pdui_math_brackets(pen, font, x, axis);

    if (pdui_math_take(pen, "\\text"))
        return pdui_math_group(pen, font, x, axis);

    if (pdui_math_take(pen, "\\bar"))
        return pdui_math_accent(pen, 'b', font, x, axis);

    if (pdui_math_take(pen, "\\vec"))
        return pdui_math_accent(pen, 'v', font, x, axis);

    if (pdui_math_take(pen, "\\hat"))
        return pdui_math_accent(pen, 'h', font, x, axis);
    const char* name = ++pen->at;
    size_t length = 0;
    while (isalpha((unsigned char)name[length]))
        length++;

    if (length == 0) { // \{ and the like stand for the character itself
        length = *name != '\0';
        pen->at += length;

        return pdui_math_letters(pen, name, length, font, x, axis);
    }
    pen->at += length;
    for (size_t i = 0; i < sizeof(pdui_math_symbols) / sizeof(pdui_math_symbols[0]); i++) {
        const PduiMathSymbol* symbol = &pdui_math_symbols[i];

        if (strlen(symbol->name) != length || strncmp(symbol->name, name, length) != 0)
            continue;

        if (symbol->kind == PDUI_MATH_LETTER)
            pdui_math_take(pen, " "); // only ends the name, as in LaTeX

        return pdui_math_symbol(pen, symbol, pdui_math_height(pen, font), x, axis);
    }

    // \sin, \log and the like, and names that pdui does not know
    PduiMathBox box = pdui_math_letters(pen, name, length, font, x, axis);
    box.stacks = length == 3 && strncmp(name, "lim", 3) == 0;

    return box;
}

static PduiMathBox pdui_math_atom(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    if (*pen->at == '{')
        return pdui_math_group(pen, font, x, axis);

    if (*pen->at == '\\')
        return pdui_math_command(pen, font, x, axis);
    const char* start = pen->at++;

    if (*start == '-') {
        const PduiMathSymbol* minus = pdui_math_symbols;
        while (minus->name[0] != '-')
            minus++;

        return pdui_math_symbol(pen, minus, pdui_math_height(pen, font), x, axis);
    }
    while (pdui_is_continuation(*pen->at))
        pen->at++;

    return pdui_math_letters(pen, start, (size_t)(pen->at - start), font, x, axis);
}

static PduiMathBox pdui_math_group(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    if (pdui_math_ends(pen))
        return (PduiMathBox){ 0 };

    if (pen->depth >= PDUI_MATH_MAX_DEPTH) { // leave the group out
        int open = 0;
        do {
            open += (*pen->at == '{') - (*pen->at == '}');
            pen->at++;
        } while (open > 0 && *pen->at != '\0');

        return (PduiMathBox){ 0 };
    }
    PduiMathBox box;
    pen->depth++;

    if (pdui_math_take(pen, "{")) {
        box = pdui_math_row(pen, font, x, axis);
        pdui_math_take(pen, "}");
    } else {
        box = pdui_math_atom(pen, font, x, axis);
    }
    pen->depth--;

    return box;
}

static void pdui_math_grow(PduiMathBox* box, float up, float down) {
    box->up = (up > box->up) ? up : box->up;
    box->down = (down > box->down) ? down : box->down;
}

typedef struct {
    const char* at; // NULL when there is none
    PduiMathBox box;
} PduiMathScript;

// One part of a row, with the ^ and _ that follow.
// Limits can be wider than their sum, so everything is measured before the
// base is drawn.
static PduiMathBox pdui_math_scripts(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    const char* start = pen->at;
    int draw = pen->draw;
    pen->draw = 0;
    PduiMathBox base = pdui_math_atom(pen, font, 0.0f, 0.0f);
    PduiMathScript scripts[2] = { 0 }; // above, below
    for (;;) {
        int below = *pen->at == '_';

        if ((*pen->at != '^' && !below) || scripts[below].at != NULL)
            break;
        scripts[below].at = ++pen->at;
        scripts[below].box = pdui_math_group(pen, pen->small, 0.0f, 0.0f);
    }
    const char* end = pen->at;
    pen->draw = draw;
    float above = scripts[0].box.width, under = scripts[1].box.width;
    float widest = (above > under) ? above : under;
    float quarter = pdui_math_height(pen, pen->small) * 0.25f;
    PduiMathBox all = base;

    if (base.stacks)
        all.width = (widest > base.width) ? widest : base.width;
    else if (scripts[0].at != NULL || scripts[1].at != NULL)
        all.width = base.width + 1.0f + widest;

    if (draw) {
        pen->at = start;
        pdui_math_atom(pen, font, base.stacks ? x + (all.width - base.width) * 0.5f : x, axis);
    }
    for (int below = 0; below < 2; below++) {
        const PduiMathScript* script = &scripts[below];

        if (script->at == NULL)
            continue;
        float shift = below ? base.down - quarter : quarter - base.up;
        float left = x + base.width + 1.0f;

        if (base.stacks) {
            shift = below ? base.down + script->box.up * 0.9f : -base.up - script->box.down * 0.9f;
            left = x + (all.width - script->box.width) * 0.5f;
        }

        if (draw) {
            pen->at = script->at;
            pdui_math_group(pen, pen->small, left, axis + shift);
        }
        pdui_math_grow(&all, script->box.up - shift, script->box.down + shift);
    }
    pen->at = end;
    all.stacks = 0;

    return all;
}

static PduiMathBox pdui_math_row(PduiMathPen* pen, LCDFont* font, float x, float axis) {
    PduiMathBox row = { 0 };
    while (!pdui_math_ends(pen)) {
        PduiMathBox part = pdui_math_scripts(pen, font, x + row.width, axis);
        row.width += part.width;
        pdui_math_grow(&row, part.up, part.down);
    }

    return row;
}

// ---------------------------------------------------------------------------
// Widget and canvas
// ---------------------------------------------------------------------------

static PduiMathBox pdui_math_measure(
    PlaydateAPI* pd, const char* tex, LCDFont* font, LCDFont* small) {
    PduiMathPen pen = { .pd = pd, .small = small, .at = tex };

    return pdui_math_row(&pen, font, 0.0f, 0.0f);
}

static void pdui_draw_math(PlaydateAPI* pd, const PduiFormula* f, float x, float y) {
    PduiMathPen pen = { .pd = pd,
        .small = f->small,
        .at = f->tex,
        .limit = x + f->width * f->written,
        .draw = f->written > 0.0f };
    int tracking = pd->graphics->getTextTracking();
    pd->graphics->setTextTracking(0);
    pd->graphics->setLineCapStyle(kLineCapStyleRound);
    pdui_math_row(&pen, f->font, x, y + f->up);
    pd->graphics->setTextTracking(tracking);
}

static void pdui_paint_math(PlaydateAPI* pd, PduiRect bounds, void* userdata) {
    pdui_draw_math(pd, (const PduiFormula*)userdata, bounds.x, bounds.y);
    pd->graphics->setLineCapStyle(kLineCapStyleButt);
}

PduiWidget* pdui_math(
    PduiArena* arena, const char* tex, LCDFont* font, LCDFont* small, float written) {
    if (tex == NULL || font == NULL || small == NULL || pdui_pd == NULL)
        return NULL;
    PduiFormula* f = (PduiFormula*)pdui_arena_alloc(arena, sizeof(PduiFormula));

    if (f == NULL)
        return NULL;
    PduiMathBox box = pdui_math_measure(pdui_pd, tex, font, small);
    *f = (PduiFormula){ tex, font, small, pdui_clampf(written, 0.0f, 1.0f), box.width, box.up };

    return pdui_sized_box(
        arena, box.width, box.up + box.down, pdui_custom_paint(arena, pdui_paint_math, f));
}

void pdui_canvas_math(PduiCanvas* c, const char* tex, float x, float y, LCDFont* font,
    LCDFont* small, float written) {
    if (tex == NULL || font == NULL || small == NULL)
        return;
    const PduiCanvasState* s = &c->state;
    PduiMathBox box = pdui_math_measure(c->pd, tex, font, small);
    PduiFormula f = { tex, font, small, pdui_clampf(written, 0.0f, 1.0f), box.width, box.up };
    pdui_draw_math(c->pd, &f, s->xx * x + s->yx * y + s->dx - box.width * 0.5f,
        s->xy * x + s->yy * y + s->dy - (box.up + box.down) * 0.5f);
}
