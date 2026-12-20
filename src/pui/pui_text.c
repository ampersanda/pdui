// Text, Paragraph, Marquee, DefaultTextStyle, and text drawing for other
// modules.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Measuring and drawing
// ---------------------------------------------------------------------------

static size_t pui_codepoints(const char* text, size_t bytes) {
    size_t n = 0;
    for (size_t i = 0; i < bytes; i++)
        n += !pui_is_continuation(text[i]);
    return n;
}

static float pui_text_width(
    PlaydateAPI* pd, LCDFont* font, const char* text, size_t bytes, int tracking) {
    return (float)pd->graphics->getTextWidth(
        font, text, pui_codepoints(text, bytes), kUTF8Encoding, tracking);
}

static void pui_draw_text(PlaydateAPI* pd, const char* text, size_t bytes, float x, float y) {
    pd->graphics->drawText(text, pui_codepoints(text, bytes), kUTF8Encoding, pui_px(x), pui_px(y));
}

PuiLabel pui_label(const char* text, LCDFont* font) {
    return (PuiLabel){ text, (text != NULL) ? strlen(text) : 0, font };
}

float pui_label_width(PlaydateAPI* pd, const PuiLabel* label) {
    if (label->text == NULL)
        return 0.0f;
    return pui_text_width(pd, label->font, label->text, label->len, 0);
}

static void pui_draw_label(PlaydateAPI* pd, const PuiLabel* label, float x, float y) {
    int saved = pd->graphics->getTextTracking();
    pd->graphics->setFont(label->font);
    pd->graphics->setTextTracking(0);
    pui_draw_text(pd, label->text, label->len, x, y);
    pd->graphics->setTextTracking(saved);
}

void pui_draw_label_centered(PlaydateAPI* pd, const PuiLabel* label, PuiRect box) {
    if (label->text == NULL)
        return;
    float height = (float)pd->graphics->getFontHeight(label->font);
    pui_draw_label(pd, label, box.x + (box.width - pui_label_width(pd, label)) * 0.5f,
        box.y + (box.height - height) * 0.5f);
}

// Bytes of the longest prefix that fits in `avail` px without splitting a
// character.
static size_t pui_fit_prefix(
    PlaydateAPI* pd, LCDFont* font, const char* text, size_t len, float avail, int tracking) {
    size_t lo = 0;
    size_t hi = len;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid < len && pui_is_continuation(text[mid]))
            mid++;
        if (pui_text_width(pd, font, text, mid, tracking) <= avail) {
            lo = mid;
        } else {
            hi = mid - 1;
            while (hi > lo && pui_is_continuation(text[hi]))
                hi--;
        }
    }
    return lo;
}

static float pui_align_x(PDTextAlignment align, float x, float box_w, float line_w) {
    if (align == kAlignTextCenter)
        return x + (box_w - line_w) * 0.5f;
    if (align == kAlignTextRight)
        return x + box_w - line_w;
    return x;
}

// ---------------------------------------------------------------------------
// DefaultTextStyle
// ---------------------------------------------------------------------------

static LCDFont* pui_ambient_font; // during layout

void pui_label_resolve_font(LCDFont** font) {
    if (*font == NULL)
        *font = pui_ambient_font;
}

PuiWidget* pui_default_text_style(PuiArena* arena, LCDFont* font, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_DEFAULT_TEXT_STYLE, child);
    if (w != NULL)
        w->as.default_text_style.font = font;
    return w;
}

void pui_layout_default_text_style(PuiWidget* w, PuiConstraints c) {
    LCDFont* saved = pui_ambient_font;
    if (w->as.default_text_style.font != NULL)
        pui_ambient_font = w->as.default_text_style.font;
    pui_layout_child_or_min(w, c);
    pui_ambient_font = saved;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static PuiWidget* pui_text_alloc(
    PuiArena* arena, const char* text, LCDFont* font, PuiTextMode mode, PuiTextStyle style) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_TEXT, NULL);
    if (w == NULL)
        return NULL;
    w->as.text.label = pui_label(text, font);
    w->as.text.mode = mode;
    w->as.text.style = style;
    return w;
}

PuiWidget* pui_text(PuiArena* arena, const char* text, LCDFont* font) {
    return pui_text_alloc(arena, text, font, PUI_TEXT_LINE, (PuiTextStyle){ 0 });
}

PuiWidget* pui_text_styled(PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style) {
    return pui_text_alloc(arena, text, font, PUI_TEXT_LINE, style);
}

PuiWidget* pui_text_ellipsis(PuiArena* arena, const char* text, LCDFont* font) {
    return pui_text_alloc(arena, text, font, PUI_TEXT_ELLIPSIS, (PuiTextStyle){ 0 });
}

PuiWidget* pui_paragraph(PuiArena* arena, const char* text, LCDFont* font) {
    return pui_text_alloc(arena, text, font, PUI_TEXT_WRAP, (PuiTextStyle){ 0 });
}

PuiWidget* pui_paragraph_styled(
    PuiArena* arena, const char* text, LCDFont* font, PuiTextStyle style) {
    return pui_text_alloc(arena, text, font, PUI_TEXT_WRAP, style);
}

// Measures or draws wrapped text and returns the number of lines. Layout
// shrinks the box to the widest line and paint wraps against that, so spaces
// at either end of a line must not count: the two would wrap differently.
static int pui_wrap_lines(const PuiWidget* w, PlaydateAPI* pd, float max_width, int draw, float x,
    float y, float* out_width) {
    LCDFont* font = w->as.text.label.font;
    const char* text = w->as.text.label.text;
    size_t len = w->as.text.label.len;
    int tracking = w->as.text.style.tracking;
    float line_h = (float)(pd->graphics->getFontHeight(font) + w->as.text.style.leading);
    float widest = 0.0f;
    int lines = 0;
    size_t start = 0;

    while (start < len) {
        while (start < len && text[start] == ' ')
            start++;
        if (start == len && lines > 0)
            break;
        size_t end = start; // end of the text on this line
        size_t next = start; // where the next line picks up
        float line_w = 0.0f;
        while (next < len && text[next] != '\n') {
            size_t word = next;
            while (word < len && text[word] == ' ')
                word++;
            size_t word_end = word;
            while (word_end < len && text[word_end] != ' ' && text[word_end] != '\n')
                word_end++;
            if (word_end == word) {
                next = word;
                break;
            }
            float width = pui_text_width(pd, font, text + start, word_end - start, tracking);
            if (width > max_width) {
                if (end > start)
                    break;
                size_t fit
                    = pui_fit_prefix(pd, font, text + start, word_end - start, max_width, tracking);
                if (fit == 0) { // always draw at least one character
                    fit = 1;
                    while (start + fit < word_end && pui_is_continuation(text[start + fit]))
                        fit++;
                }
                end = next = start + fit;
                line_w = pui_text_width(pd, font, text + start, fit, tracking);
                break;
            }
            end = next = word_end;
            line_w = width;
        }
        if (draw)
            pui_draw_text(pd, text + start, end - start,
                pui_align_x(w->as.text.style.align, x, w->size.width, line_w),
                y + (float)lines * line_h);
        if (line_w > widest)
            widest = line_w;
        lines++;
        start = next;
        if (start < len && text[start] == '\n')
            start++;
    }
    if (out_width != NULL)
        *out_width = widest;
    return (lines > 0) ? lines : 1;
}

void pui_layout_text(PuiWidget* w, PuiConstraints c) {
    PuiLabel* label = &w->as.text.label;
    PuiTextStyle style = w->as.text.style;
    pui_label_resolve_font(&label->font);
    PuiSize size = { 0.0f, 0.0f };
    if (pui_pd != NULL && label->text != NULL) {
        int bounded = c.max_width < PUI_INFINITY;
        int lines = 1;
        if (w->as.text.mode == PUI_TEXT_WRAP)
            lines = pui_wrap_lines(w, pui_pd, c.max_width, 0, 0.0f, 0.0f, &size.width);
        else
            size.width
                = pui_text_width(pui_pd, label->font, label->text, label->len, style.tracking);
        if (style.align != kAlignTextLeft && bounded)
            size.width = c.max_width;
        size.height = (float)(lines * pui_pd->graphics->getFontHeight(label->font)
            + (lines - 1) * style.leading);
    }
    w->size = pui_constraints_constrain(c, size);
}

static void pui_paint_text_line(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PuiLabel* label = &w->as.text.label;
    int tracking = w->as.text.style.tracking;
    float box_w = w->size.width;
    float full = pui_text_width(pd, label->font, label->text, label->len, tracking);
    if (w->as.text.mode != PUI_TEXT_ELLIPSIS || full <= box_w + 0.5f) {
        pui_draw_text(
            pd, label->text, label->len, pui_align_x(w->as.text.style.align, x, box_w, full), y);
        return;
    }
    const PuiLabel dots = pui_label("...", label->font);
    float dots_w = pui_text_width(pd, dots.font, dots.text, dots.len, tracking);
    size_t keep
        = pui_fit_prefix(pd, label->font, label->text, label->len, box_w - dots_w, tracking);
    pui_draw_text(pd, label->text, keep, x, y);
    pui_draw_text(pd, dots.text, dots.len,
        x + pui_text_width(pd, label->font, label->text, keep, tracking), y);
}

void pui_paint_text(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.text.label.text == NULL)
        return;
    pd->graphics->setFont(w->as.text.label.font);
    int saved = pd->graphics->getTextTracking();
    pd->graphics->setTextTracking(w->as.text.style.tracking);
    if (w->as.text.mode == PUI_TEXT_WRAP)
        pui_wrap_lines(w, pd, w->size.width, 1, x, y, NULL);
    else
        pui_paint_text_line(w, pd, x, y);
    pd->graphics->setTextTracking(saved);
}

// ---------------------------------------------------------------------------
// Marquee
// ---------------------------------------------------------------------------

PuiWidget* pui_marquee(PuiArena* arena, const char* text, LCDFont* font, float shift) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_MARQUEE, NULL);
    if (w == NULL)
        return NULL;
    w->as.marquee.label = pui_label(text, font);
    w->as.marquee.shift = shift;
    return w;
}

void pui_layout_marquee(PuiWidget* w, PuiConstraints c) {
    PuiLabel* label = &w->as.marquee.label;
    pui_label_resolve_font(&label->font);
    PuiSize size = { 0.0f, 0.0f };
    if (pui_pd != NULL && label->text != NULL)
        size = (PuiSize){ pui_fill(c.max_width, pui_label_width(pui_pd, label)),
            (float)pui_pd->graphics->getFontHeight(label->font) };
    w->size = pui_constraints_constrain(c, size);
}

void pui_paint_marquee(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PuiLabel* label = &w->as.marquee.label;
    if (label->text == NULL)
        return;
    float text_w = pui_label_width(pd, label);
    if (text_w <= w->size.width) {
        pui_draw_label(pd, label, x, y);
        return;
    }
    float period = text_w + 24.0f; // gap between repeats
    float phase = fmodf(w->as.marquee.shift, period);
    if (phase < 0.0f)
        phase += period;
    PuiClip clip = pui_push_clip(pd, (PuiRect){ x, y, w->size.width, w->size.height });
    pui_draw_label(pd, label, x - phase, y);
    pui_draw_label(pd, label, x - phase + period, y);
    pui_pop_clip(pd, clip);
}
