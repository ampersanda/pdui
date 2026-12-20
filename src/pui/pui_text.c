// Text, Paragraph, Marquee, and the shared word-wrap engine.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Constructors
// ---------------------------------------------------------------------------

PuiWidget* pui_text(PuiArena* arena, const char* text, LCDFont* font) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TEXT, NULL);
    if (w == NULL)
        return NULL;
    w->as.text.text = text;
    w->as.text.len = (text != NULL) ? strlen(text) : 0;
    w->as.text.font = font;
    w->as.text.wrap = 0;
    w->as.text.align = kAlignTextLeft;
    w->as.text.tracking = 0;
    w->as.text.leading = 0;
    return w;
}

PuiWidget* pui_text_styled(PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style) {
    PuiWidget* w = pui_text(arena, text, font);
    if (w == NULL)
        return NULL;
    w->as.text.align = style.align;
    w->as.text.tracking = style.tracking;
    w->as.text.leading = style.leading;
    return w;
}

PuiWidget* pui_paragraph_styled(
    PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style) {
    PuiWidget* w = pui_text_styled(arena, text, font, style);
    if (w != NULL)
        w->as.text.wrap = 1;
    return w;
}

PuiWidget* pui_paragraph(PuiArena* arena, const char* text, LCDFont* font) {
    PuiWidget* w = pui_text(arena, text, font);
    if (w != NULL)
        w->as.text.wrap = 1;
    return w;
}

PuiWidget* pui_text_ellipsis(PuiArena* arena, const char* text, LCDFont* font) {
    PuiWidget* w = pui_text(arena, text, font);
    if (w != NULL)
        w->as.text.wrap = 2;
    return w;
}

PuiWidget* pui_marquee(PuiArena* arena, const char* text, LCDFont* font, float shift) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_MARQUEE, NULL);
    if (w == NULL)
        return NULL;
    w->as.marquee.text = text;
    w->as.marquee.len = (text != NULL) ? strlen(text) : 0;
    w->as.marquee.font = font;
    w->as.marquee.shift = shift;
    return w;
}

// ---------------------------------------------------------------------------
// Measuring and drawing slices
// ---------------------------------------------------------------------------

static size_t pui_codepoints(const char* text, size_t bytes) {
    size_t n = 0;
    for (size_t i = 0; i < bytes; i++)
        n += ((unsigned char)text[i] & 0xC0) != 0x80;
    return n;
}

float pui_text_width(PlaydateAPI* pd, LCDFont* font, const char* text, size_t bytes, int tracking) {
    return (float)pd->graphics->getTextWidth(
        font, text, pui_codepoints(text, bytes), kUTF8Encoding, tracking);
}

void pui_draw_text(PlaydateAPI* pd, const char* text, size_t bytes, float x, float y) {
    pd->graphics->drawText(text, pui_codepoints(text, bytes), kUTF8Encoding, (int)x, (int)y);
}

// Longest UTF-8-safe prefix of text whose width (plus `extra` px) fits in
// `avail`, found by binary search over the byte length.
static size_t pui_fit_prefix(PlaydateAPI* pd, LCDFont* font, const char* text, size_t len,
    float avail, float extra, int tracking) {
    size_t lo = 0;
    size_t hi = len;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid < len && ((unsigned char)text[mid] & 0xC0) == 0x80)
            mid++; // never split a UTF-8 sequence
        if (pui_text_width(pd, font, text, mid, tracking) + extra <= avail)
            lo = mid;
        else {
            hi = mid - 1;
            while (hi > lo && ((unsigned char)text[hi] & 0xC0) == 0x80)
                hi--;
        }
    }
    return lo;
}

// Left edge of a line of width `line_w` inside a box of width `box_w`.
static float pui_align_x(PDTextAlignment align, float x, float box_w, float line_w) {
    if (align == kAlignTextCenter)
        return x + (box_w - line_w) * 0.5f;
    if (align == kAlignTextRight)
        return x + box_w - line_w;
    return x;
}

// ---------------------------------------------------------------------------
// Word wrap
//
// Greedy word wrap, shared by layout (measure) and paint (draw) so the two
// always agree. Splits on spaces, honors '\n', and breaks a word only when it
// is wider than a whole line. Spaces at either end of a line are neither
// measured nor drawn: layout shrinks the box to the widest line, and paint
// wraps against that, so counting them would wrap differently. Returns the
// line count and, when measuring, the widest line via *out_width.
// ---------------------------------------------------------------------------

static int pui_wrap_lines(const PuiWidget* widget, PlaydateAPI* pd, float max_width, int draw,
    float x, float y, float* out_width) {
    LCDFont* font = widget->as.text.font;
    const char* text = widget->as.text.text;
    size_t len = widget->as.text.len;
    int tracking = widget->as.text.tracking;
    float line_h = (float)(pd->graphics->getFontHeight(font) + widget->as.text.leading);
    float widest = 0.0f;
    int lines = 0;
    size_t start = 0;

    while (start < len) {
        while (start < len && text[start] == ' ')
            start++;
        if (start == len && lines > 0)
            break; // only trailing spaces were left
        size_t end = start; // end of the text on this line
        size_t probe = start; // where the next line picks up
        float line_w = 0.0f;
        while (probe < len && text[probe] != '\n') {
            // Extend the line by one word, plus the spaces before it.
            size_t word = probe;
            while (word < len && text[word] == ' ')
                word++;
            size_t word_end = word;
            while (word_end < len && text[word_end] != ' ' && text[word_end] != '\n')
                word_end++;
            if (word_end == word) {
                probe = word; // trailing spaces: swallow them
                break;
            }
            float w = pui_text_width(pd, font, text + start, word_end - start, tracking);
            if (w > max_width) {
                if (end > start)
                    break; // the word starts the next line instead
                size_t fit = pui_fit_prefix(
                    pd, font, text + start, word_end - start, max_width, 0.0f, tracking);
                if (fit == 0) { // not even one character fits: emit it anyway
                    fit = 1;
                    while (
                        start + fit < word_end && ((unsigned char)text[start + fit] & 0xC0) == 0x80)
                        fit++;
                }
                end = probe = start + fit;
                line_w = pui_text_width(pd, font, text + start, fit, tracking);
                break;
            }
            end = probe = word_end;
            line_w = w;
        }
        if (draw)
            pui_draw_text(pd, text + start, end - start,
                pui_align_x(widget->as.text.align, x, widget->size.width, line_w),
                y + (float)lines * line_h);
        if (line_w > widest)
            widest = line_w;
        lines++;
        start = probe;
        if (start < len && text[start] == '\n')
            start++;
    }
    if (out_width != NULL)
        *out_width = widest;
    return (lines > 0) ? lines : 1;
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void pui_layout_text(PuiWidget* widget, PuiConstraints constraints) {
    // A NULL font resolves to the nearest DefaultTextStyle ancestor (stored
    // back so paint sees the same font).
    if (widget->as.text.font == NULL)
        widget->as.text.font = pui_ambient_font;
    PuiSize s = { 0.0f, 0.0f };
    if (pui_pd != NULL && widget->as.text.text != NULL) {
        LCDFont* font = widget->as.text.font;
        int bounded = constraints.max_width < PUI_INFINITY;
        int lines = 1;
        if (widget->as.text.wrap == 1 && bounded)
            lines = pui_wrap_lines(widget, pui_pd, constraints.max_width, 0, 0.0f, 0.0f, &s.width);
        else
            s.width = pui_text_width(
                pui_pd, font, widget->as.text.text, widget->as.text.len, widget->as.text.tracking);
        if (widget->as.text.align != kAlignTextLeft && bounded)
            s.width = constraints.max_width;
        s.height = (float)(lines * pui_pd->graphics->getFontHeight(font)
            + (lines - 1) * widget->as.text.leading);
    }
    widget->size = pui_constraints_constrain(constraints, s);
}

void pui_layout_marquee(PuiWidget* widget, PuiConstraints constraints) {
    // Fills the incoming width; one line tall.
    if (widget->as.marquee.font == NULL)
        widget->as.marquee.font = pui_ambient_font;
    PuiSize s = { 0.0f, 0.0f };
    if (pui_pd != NULL && widget->as.marquee.text != NULL) {
        float text_w = (float)pui_pd->graphics->getTextWidth(widget->as.marquee.font,
            widget->as.marquee.text, widget->as.marquee.len, kUTF8Encoding, 0);
        s.width = (constraints.max_width < PUI_INFINITY) ? constraints.max_width : text_w;
        s.height = (float)pui_pd->graphics->getFontHeight(widget->as.marquee.font);
    }
    widget->size = pui_constraints_constrain(constraints, s);
}

// ---------------------------------------------------------------------------
// Paint
// ---------------------------------------------------------------------------

void pui_paint_text(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    const char* text = widget->as.text.text;
    if (text == NULL)
        return;
    LCDFont* font = widget->as.text.font;
    size_t len = widget->as.text.len;
    int tracking = widget->as.text.tracking;
    float box_w = widget->size.width;
    pd->graphics->setFont(font);
    int saved = 0;
    if (tracking != 0) {
        saved = pd->graphics->getTextTracking();
        pd->graphics->setTextTracking(tracking);
    }
    if (widget->as.text.wrap == 1) {
        pui_wrap_lines(widget, pd, box_w, 1, x, y, NULL);
    } else {
        float full = pui_text_width(pd, font, text, len, tracking);
        if (widget->as.text.wrap == 2 && full > box_w + 0.5f) {
            static const char ell[] = "...";
            float ew = pui_text_width(pd, font, ell, sizeof(ell) - 1, tracking);
            size_t keep = pui_fit_prefix(pd, font, text, len, box_w, ew, tracking);
            pui_draw_text(pd, text, keep, x, y);
            pui_draw_text(
                pd, ell, sizeof(ell) - 1, x + pui_text_width(pd, font, text, keep, tracking), y);
        } else {
            pui_draw_text(pd, text, len, pui_align_x(widget->as.text.align, x, box_w, full), y);
        }
    }
    if (tracking != 0)
        pd->graphics->setTextTracking(saved);
}

void pui_paint_marquee(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.marquee.text == NULL)
        return;
    pd->graphics->setFont(widget->as.marquee.font);
    float text_w = (float)pd->graphics->getTextWidth(
        widget->as.marquee.font, widget->as.marquee.text, widget->as.marquee.len, kUTF8Encoding, 0);
    if (text_w <= widget->size.width) {
        pd->graphics->drawText(
            widget->as.marquee.text, widget->as.marquee.len, kUTF8Encoding, (int)x, (int)y);
        return;
    }
    const float gap = 24.0f;
    float period = text_w + gap;
    float phase = fmodf(widget->as.marquee.shift, period);
    if (phase < 0.0f)
        phase += period;
    pui_push_clip(pd, (PuiRect){ x, y, widget->size.width, widget->size.height });
    pd->graphics->drawText(
        widget->as.marquee.text, widget->as.marquee.len, kUTF8Encoding, (int)(x - phase), (int)y);
    pd->graphics->drawText(widget->as.marquee.text, widget->as.marquee.len, kUTF8Encoding,
        (int)(x - phase + period), (int)y);
    pui_pop_clip(pd);
}
