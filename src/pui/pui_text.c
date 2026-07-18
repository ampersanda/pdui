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
// Word wrap
//
// Greedy word wrap, shared by layout (measure) and paint (draw) so the two
// always agree. Splits on spaces, honors '\n'. Returns the line count and,
// when measuring, the widest line via *out_width.
// ---------------------------------------------------------------------------

int pui_wrap_lines(PlaydateAPI* pd, LCDFont* font, const char* text, size_t len, float max_width,
    int draw, float x, float y, float* out_width) {
    float line_h = (float)pd->graphics->getFontHeight(font);
    float widest = 0.0f;
    int lines = 0;
    size_t line_start = 0;

    while (line_start < len) {
        size_t line_end = line_start;
        size_t probe = line_start;
        while (probe < len && text[probe] != '\n') {
            // Extend the candidate by one word (plus its leading spaces).
            size_t word_end = probe;
            while (word_end < len && text[word_end] == ' ')
                word_end++;
            while (word_end < len && text[word_end] != ' ' && text[word_end] != '\n')
                word_end++;
            float wpx = (float)pd->graphics->getTextWidth(
                font, text + line_start, word_end - line_start, kUTF8Encoding, 0);
            if (wpx > max_width && line_end > line_start)
                break; // word doesn't fit; flush what we have
            line_end = word_end;
            probe = word_end;
            if (wpx > max_width)
                break; // single word wider than the line: emit it alone
        }
        if (line_end == line_start && line_start < len && text[line_start] != '\n')
            line_end = probe; // safety: never emit an empty line forever

        size_t draw_start = line_start;
        while (draw_start < line_end && text[draw_start] == ' ')
            draw_start++; // trim leading spaces on wrapped lines
        if (draw)
            pd->graphics->drawText(text + draw_start, line_end - draw_start, kUTF8Encoding, (int)x,
                (int)(y + (float)lines * line_h));
        else if (out_width != NULL) {
            float wpx = (float)pd->graphics->getTextWidth(
                font, text + draw_start, line_end - draw_start, kUTF8Encoding, 0);
            if (wpx > widest)
                widest = wpx;
        }
        lines++;
        line_start = line_end;
        if (line_start < len && text[line_start] == '\n')
            line_start++;
    }
    if (lines == 0)
        lines = 1;
    if (out_width != NULL)
        *out_width = widest;
    return lines;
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
        if (widget->as.text.wrap == 1 && constraints.max_width < PUI_INFINITY) {
            float widest = 0.0f;
            int lines = pui_wrap_lines(pui_pd, widget->as.text.font, widget->as.text.text,
                widget->as.text.len, constraints.max_width, 0, 0.0f, 0.0f, &widest);
            s.width = widest;
            s.height = (float)lines * (float)pui_pd->graphics->getFontHeight(widget->as.text.font);
        } else {
            s.width = (float)pui_pd->graphics->getTextWidth(
                widget->as.text.font, widget->as.text.text, widget->as.text.len, kUTF8Encoding, 0);
            s.height = (float)pui_pd->graphics->getFontHeight(widget->as.text.font);
        }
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

// Longest UTF-8-safe prefix of text whose width (plus `extra` px) fits in
// `avail`, found by binary search over the byte length.
static size_t pui_ellipsis_fit(
    PlaydateAPI* pd, LCDFont* font, const char* text, size_t len, float avail, float extra) {
    size_t lo = 0;
    size_t hi = len;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid < len && ((unsigned char)text[mid] & 0xC0) == 0x80)
            mid++; // never split a UTF-8 sequence
        float wpx = (float)pd->graphics->getTextWidth(font, text, mid, kUTF8Encoding, 0);
        if (wpx + extra <= avail)
            lo = mid;
        else {
            hi = mid - 1;
            while (hi > lo && ((unsigned char)text[hi] & 0xC0) == 0x80)
                hi--;
        }
    }
    return lo;
}

void pui_paint_text(const PuiWidget* widget, PlaydateAPI* pd, float x, float y) {
    if (widget->as.text.text == NULL)
        return;
    pd->graphics->setFont(widget->as.text.font);
    if (widget->as.text.wrap == 1) {
        pui_wrap_lines(pd, widget->as.text.font, widget->as.text.text, widget->as.text.len,
            widget->size.width, 1, x, y, NULL);
        return;
    }
    if (widget->as.text.wrap == 2) {
        float full = (float)pd->graphics->getTextWidth(
            widget->as.text.font, widget->as.text.text, widget->as.text.len, kUTF8Encoding, 0);
        if (full > widget->size.width + 0.5f) {
            static const char ell[] = "...";
            float ew = (float)pd->graphics->getTextWidth(
                widget->as.text.font, ell, sizeof(ell) - 1, kUTF8Encoding, 0);
            size_t keep = pui_ellipsis_fit(pd, widget->as.text.font, widget->as.text.text,
                widget->as.text.len, widget->size.width, ew);
            float kept_w = (float)pd->graphics->getTextWidth(
                widget->as.text.font, widget->as.text.text, keep, kUTF8Encoding, 0);
            pd->graphics->drawText(widget->as.text.text, keep, kUTF8Encoding, (int)x, (int)y);
            pd->graphics->drawText(ell, sizeof(ell) - 1, kUTF8Encoding, (int)(x + kept_w), (int)y);
            return;
        }
    }
    pd->graphics->drawText(
        widget->as.text.text, widget->as.text.len, kUTF8Encoding, (int)x, (int)y);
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
