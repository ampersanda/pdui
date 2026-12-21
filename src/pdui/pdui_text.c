// Text, Paragraph, Marquee, DefaultTextStyle, and text drawing for other
// modules.

#include "pdui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Measuring and drawing
// ---------------------------------------------------------------------------

static size_t pdui_codepoints(const char* text, size_t bytes) {
    size_t n = 0;
    for (size_t i = 0; i < bytes; i++)
        n += !pdui_is_continuation(text[i]);

    return n;
}

static float pdui_text_width(
    PlaydateAPI* pd, LCDFont* font, const char* text, size_t bytes, int tracking) {
    return (float)pd->graphics->getTextWidth(
        font, text, pdui_codepoints(text, bytes), kUTF8Encoding, tracking);
}

static void pdui_draw_text(PlaydateAPI* pd, const char* text, size_t bytes, float x, float y) {
    pd->graphics->drawText(
        text, pdui_codepoints(text, bytes), kUTF8Encoding, pdui_px(x), pdui_px(y));
}

PduiLabel pdui_label(const char* text, LCDFont* font) {
    return (PduiLabel){ text, (text != NULL) ? strlen(text) : 0, font };
}

float pdui_label_width(PlaydateAPI* pd, const PduiLabel* label) {
    if (label->text == NULL)
        return 0.0f;

    return pdui_text_width(pd, label->font, label->text, label->len, 0);
}

static void pdui_draw_label(PlaydateAPI* pd, const PduiLabel* label, float x, float y) {
    int saved = pd->graphics->getTextTracking();
    pd->graphics->setFont(label->font);
    pd->graphics->setTextTracking(0);
    pdui_draw_text(pd, label->text, label->len, x, y);
    pd->graphics->setTextTracking(saved);
}

void pdui_draw_label_centered(PlaydateAPI* pd, const PduiLabel* label, PduiRect box) {
    if (label->text == NULL)
        return;
    float height = (float)pd->graphics->getFontHeight(label->font);
    pdui_draw_label(pd, label, box.x + (box.width - pdui_label_width(pd, label)) * 0.5f,
        box.y + (box.height - height) * 0.5f);
}

// Bytes of the longest prefix that fits in `avail` px without splitting a
// character.
static size_t pdui_fit_prefix(
    PlaydateAPI* pd, LCDFont* font, const char* text, size_t len, float avail, int tracking) {
    size_t lo = 0;
    size_t hi = len;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid < len && pdui_is_continuation(text[mid]))
            mid++;

        if (pdui_text_width(pd, font, text, mid, tracking) <= avail) {
            lo = mid;
        } else {
            hi = mid - 1;
            while (hi > lo && pdui_is_continuation(text[hi]))
                hi--;
        }
    }

    return lo;
}

static float pdui_align_x(PDTextAlignment align, float x, float box_w, float line_w) {
    if (align == kAlignTextCenter)
        return x + (box_w - line_w) * 0.5f;

    if (align == kAlignTextRight)
        return x + box_w - line_w;

    return x;
}

// ---------------------------------------------------------------------------
// DefaultTextStyle
// ---------------------------------------------------------------------------

static LCDFont* pdui_ambient_font; // during layout

// drawText's own default. The device measures a NULL font as 0 px tall.
static LCDFont* pdui_system_font;

void pdui_text_init(PlaydateAPI* pd) {
    if (pd->graphics->loadFont != NULL)
        pdui_system_font
            = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Light.pft", NULL);
}

void pdui_label_resolve_font(LCDFont** font) {
    if (*font == NULL)
        *font = (pdui_ambient_font != NULL) ? pdui_ambient_font : pdui_system_font;
}

PduiWidget* pdui_default_text_style(PduiArena* arena, LCDFont* font, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_DEFAULT_TEXT_STYLE, child);

    if (w != NULL)
        w->as.default_text_style.font = font;

    return w;
}

void pdui_layout_default_text_style(PduiWidget* w, PduiConstraints c) {
    LCDFont* saved = pdui_ambient_font;

    if (w->as.default_text_style.font != NULL)
        pdui_ambient_font = w->as.default_text_style.font;
    pdui_layout_child_or_min(w, c);
    pdui_ambient_font = saved;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static PduiWidget* pdui_text_alloc(
    PduiArena* arena, const char* text, LCDFont* font, PduiTextMode mode, PduiTextStyle style) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_TEXT, NULL);

    if (w == NULL)
        return NULL;
    w->as.text.label = pdui_label(text, font);
    w->as.text.mode = mode;
    w->as.text.style = style;

    return w;
}

PduiWidget* pdui_text(PduiArena* arena, const char* text, LCDFont* font) {
    return pdui_text_alloc(arena, text, font, PDUI_TEXT_LINE, (PduiTextStyle){ 0 });
}

PduiWidget* pdui_text_styled(
    PduiArena* arena, const char* text, LCDFont* font, PduiTextStyle style) {
    return pdui_text_alloc(arena, text, font, PDUI_TEXT_LINE, style);
}

PduiWidget* pdui_text_ellipsis(PduiArena* arena, const char* text, LCDFont* font) {
    return pdui_text_alloc(arena, text, font, PDUI_TEXT_ELLIPSIS, (PduiTextStyle){ 0 });
}

PduiWidget* pdui_paragraph(PduiArena* arena, const char* text, LCDFont* font) {
    return pdui_text_alloc(arena, text, font, PDUI_TEXT_WRAP, (PduiTextStyle){ 0 });
}

PduiWidget* pdui_paragraph_styled(
    PduiArena* arena, const char* text, LCDFont* font, PduiTextStyle style) {
    return pdui_text_alloc(arena, text, font, PDUI_TEXT_WRAP, style);
}

// Measures or draws wrapped text and returns the number of lines. Layout
// shrinks the box to the widest line and paint wraps against that, so spaces
// at either end of a line must not count: the two would wrap differently.
static int pdui_wrap_lines(const PduiWidget* w, PlaydateAPI* pd, float max_width, int draw, float x,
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
            float width = pdui_text_width(pd, font, text + start, word_end - start, tracking);

            if (width > max_width) {
                if (end > start)
                    break;
                size_t fit = pdui_fit_prefix(
                    pd, font, text + start, word_end - start, max_width, tracking);

                if (fit == 0) { // always draw at least one character
                    fit = 1;
                    while (start + fit < word_end && pdui_is_continuation(text[start + fit]))
                        fit++;
                }
                end = next = start + fit;
                line_w = pdui_text_width(pd, font, text + start, fit, tracking);
                break;
            }
            end = next = word_end;
            line_w = width;
        }

        if (draw)
            pdui_draw_text(pd, text + start, end - start,
                pdui_align_x(w->as.text.style.align, x, w->size.width, line_w),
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

void pdui_layout_text(PduiWidget* w, PduiConstraints c) {
    PduiLabel* label = &w->as.text.label;
    PduiTextStyle style = w->as.text.style;
    pdui_label_resolve_font(&label->font);
    PduiSize size = { 0.0f, 0.0f };

    if (pdui_pd != NULL && label->text != NULL) {
        int bounded = c.max_width < PDUI_INFINITY;
        int lines = 1;

        if (w->as.text.mode == PDUI_TEXT_WRAP)
            lines = pdui_wrap_lines(w, pdui_pd, c.max_width, 0, 0.0f, 0.0f, &size.width);
        else
            size.width
                = pdui_text_width(pdui_pd, label->font, label->text, label->len, style.tracking);

        if (style.align != kAlignTextLeft && bounded)
            size.width = c.max_width;
        size.height = (float)(lines * pdui_pd->graphics->getFontHeight(label->font)
            + (lines - 1) * style.leading);
    }
    w->size = pdui_constraints_constrain(c, size);
}

static void pdui_paint_text_line(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PduiLabel* label = &w->as.text.label;
    int tracking = w->as.text.style.tracking;
    float box_w = w->size.width;
    float full = pdui_text_width(pd, label->font, label->text, label->len, tracking);

    if (w->as.text.mode != PDUI_TEXT_ELLIPSIS || full <= box_w + 0.5f) {
        pdui_draw_text(
            pd, label->text, label->len, pdui_align_x(w->as.text.style.align, x, box_w, full), y);
        return;
    }
    const PduiLabel dots = pdui_label("...", label->font);
    float dots_w = pdui_text_width(pd, dots.font, dots.text, dots.len, tracking);
    size_t keep
        = pdui_fit_prefix(pd, label->font, label->text, label->len, box_w - dots_w, tracking);
    pdui_draw_text(pd, label->text, keep, x, y);
    pdui_draw_text(pd, dots.text, dots.len,
        x + pdui_text_width(pd, label->font, label->text, keep, tracking), y);
}

void pdui_paint_text(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.text.label.text == NULL)
        return;
    pd->graphics->setFont(w->as.text.label.font);
    int saved = pd->graphics->getTextTracking();
    pd->graphics->setTextTracking(w->as.text.style.tracking);

    if (w->as.text.mode == PDUI_TEXT_WRAP)
        pdui_wrap_lines(w, pd, w->size.width, 1, x, y, NULL);
    else
        pdui_paint_text_line(w, pd, x, y);
    pd->graphics->setTextTracking(saved);
}

// ---------------------------------------------------------------------------
// Marquee
// ---------------------------------------------------------------------------

PduiWidget* pdui_marquee(PduiArena* arena, const char* text, LCDFont* font, float shift) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_MARQUEE, NULL);

    if (w == NULL)
        return NULL;
    w->as.marquee.label = pdui_label(text, font);
    w->as.marquee.shift = shift;

    return w;
}

void pdui_layout_marquee(PduiWidget* w, PduiConstraints c) {
    PduiLabel* label = &w->as.marquee.label;
    pdui_label_resolve_font(&label->font);
    PduiSize size = { 0.0f, 0.0f };

    if (pdui_pd != NULL && label->text != NULL)
        size = (PduiSize){ pdui_fill(c.max_width, pdui_label_width(pdui_pd, label)),
            (float)pdui_pd->graphics->getFontHeight(label->font) };
    w->size = pdui_constraints_constrain(c, size);
}

void pdui_paint_marquee(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const PduiLabel* label = &w->as.marquee.label;

    if (label->text == NULL)
        return;
    float text_w = pdui_label_width(pd, label);

    if (text_w <= w->size.width) {
        pdui_draw_label(pd, label, x, y);
        return;
    }
    float period = text_w + 24.0f; // gap between repeats
    float phase = fmodf(w->as.marquee.shift, period);

    if (phase < 0.0f)
        phase += period;
    PduiClip clip = pdui_push_clip(pd, (PduiRect){ x, y, w->size.width, w->size.height });
    pdui_draw_label(pd, label, x - phase, y);
    pdui_draw_label(pd, label, x - phase + period, y);
    pdui_pop_clip(pd, clip);
}
