// The widget catalog: one widget per screen, for the screenshots on the docs
// site. Left/right step through them; each prints its name when shown.
// Built instead of the demo with -DPDUI_CATALOG=ON.

#include "pd_api.h"
#include "pdui.h"
#include "sounds.h"
#ifdef PDUI_DUMP
#include "dump.h"
#include <stdio.h>
#endif

#include <math.h>
#include <string.h>

static PlaydateAPI* pd; // from eventHandler
static LCDFont* font;
static LCDFont* big;
static LCDFont* small;
static LCDBitmap* icon; // 16 x 16
static LCDBitmap* arrow; // 16 x 16
static LCDBitmap* brick; // 16 x 16
static LCDBitmap* panel; // 16 x 16, with a round border
static LCDBitmap* mask; // 64 x 24; white shows, black hides
static LCDBitmapTable* pulse; // loadBitmapTable("pulse")
static LCDTileMap* tilemap; // from tilemap->newTilemap()
static LCDVideoPlayer* movie; // from video->loadVideo("clip")
static LCDStreamPlayer* stream; // from videostream->newPlayer(), then setHTTPConnection
static PduiQrCode qr; // filled once by pdui_qr_encode
static PduiAnimatedBoxState grow;
static PduiRepaintCache cache;
static char typed[16] = "pdui";
static PduiKeyboardState keyboard; // see pdui_keyboard_init
static PduiTextFieldState field; // see pdui_text_field_init
static float t; // seconds since this entry was shown

typedef PduiWidget* (*Sample)(PduiArena* a);

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static PduiWidget* outline(PduiArena* a, PduiWidget* child) {
    return pdui_decorated_box(
        a, (PduiDecoration){ .border_width = 1.0f, .border_color = kColorBlack }, child);
}

static PduiWidget* swatch(PduiArena* a, float level, float w, float h) {
    return pdui_sized_box(a, w, h, outline(a, pdui_dither_box(a, level, NULL)));
}

static PduiWidget* label(PduiArena* a, const char* text) {
    return pdui_center(a, pdui_text(a, text, NULL));
}

static PduiWidget* chip(PduiArena* a, const char* text) {
    return outline(
        a, pdui_padding(a, pdui_edge_insets_symmetric(6.0f, 2.0f), pdui_text(a, text, NULL)));
}

static PduiWidget* filled(PduiArena* a, PduiWidget* child) {
    return pdui_colored_box(a, kColorBlack, pdui_draw_mode(a, kDrawModeFillWhite, child));
}

static PduiWidget* row_of(PduiArena* a, PduiWidget* const* children, int count) {
    return pdui_row(a,
        (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 8.0f },
        children, count);
}

// ---------------------------------------------------------------------------
// Boxes
// ---------------------------------------------------------------------------

static PduiWidget* s_sized_box(PduiArena* a) {
    return pdui_center(a, pdui_sized_box(a, 160.0f, 80.0f, outline(a, label(a, "160 x 80"))));
}

static PduiWidget* s_padding(PduiArena* a) {
    return pdui_center(a,
        outline(a,
            pdui_padding(a, (PduiEdgeInsets){ 40.0f, 10.0f, 10.0f, 30.0f },
                filled(a, pdui_text(a, "child", NULL)))));
}

static PduiWidget* s_padding_all(PduiArena* a) {
    return pdui_center(a,
        outline(a, pdui_padding_all(a, 24.0f, filled(a, pdui_text(a, "24 px all round", NULL)))));
}

static PduiWidget* s_fractionally_sized_box(PduiArena* a) {
    return outline(a,
        pdui_center(
            a, pdui_fractionally_sized_box(a, 0.5f, 0.5f, outline(a, label(a, "50% x 50%")))));
}

static PduiWidget* s_constrained_box(PduiArena* a) {
    return pdui_center(a,
        pdui_constrained_box(a, pdui_constraints(120.0f, 300.0f, 60.0f, 200.0f),
            outline(a, label(a, "at least 120 x 60"))));
}

static PduiWidget* s_aspect_ratio(PduiArena* a) {
    return pdui_center(a,
        pdui_sized_box(
            a, 300.0f, 150.0f, pdui_aspect_ratio(a, 16.0f / 9.0f, outline(a, label(a, "16:9")))));
}

static PduiWidget* fit_box(PduiArena* a, PduiBoxFit fit, const char* name) {
    return pdui_column(a,
        (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 6.0f },
        PDUI_CHILDREN(
            pdui_sized_box(a, 90.0f, 60.0f,
                outline(a, pdui_clip_rect(a, pdui_fitted_box(a, fit, pdui_image(a, icon))))),
            pdui_text(a, name, NULL)));
}

static PduiWidget* s_fitted_box(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(fit_box(a, PDUI_FIT_CONTAIN, "contain"),
                fit_box(a, PDUI_FIT_COVER, "cover"), fit_box(a, PDUI_FIT_FILL, "fill"))));
}

static PduiWidget* s_animated_box(PduiArena* a) {
    int big = ((int)(t / 1.5f)) % 2;

    return pdui_center(a,
        pdui_animated_box(a, &grow, big ? 300.0f : 100.0f, big ? 160.0f : 60.0f, 0.02f,
            filled(a, label(a, "eases"))));
}

static PduiWidget* fit_label(PduiArena* a, PduiConstraints c, void* userdata) {
    (void)userdata;
    const char* text = (c.max_width > 250.0f) ? "wide" : "narrow";

    return outline(a, label(a, pdui_arena_printf(a, "%s: %.0f px", text, (double)c.max_width)));
}

static PduiWidget* s_layout_builder(PduiArena* a) {
    return pdui_center(a,
        pdui_sized_box(a, 140.0f + 220.0f * pdui_wavef(t, 4.0f), 80.0f,
            pdui_layout_builder(a, fit_label, NULL)));
}

static PduiWidget* s_colored_box(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(pdui_sized_box(a, 100.0f, 100.0f, pdui_colored_box(a, kColorBlack, NULL)),
                pdui_sized_box(a, 100.0f, 100.0f, pdui_dither_box(a, 0.5f, NULL)),
                pdui_sized_box(a, 100.0f, 100.0f,
                    pdui_dither_box(a, 0.5f,
                        pdui_padding_all(a, 20.0f, pdui_colored_box(a, kColorWhite, NULL)))))));
}

static PduiWidget* s_dither_box(PduiArena* a) {
    PduiWidget* cells[9];
    for (int i = 0; i < 9; i++)
        cells[i] = swatch(a, (float)i / 8.0f, 36.0f, 80.0f);

    return pdui_center(a, row_of(a, cells, 9));
}

static PduiWidget* s_decorated_box(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(pdui_sized_box(a, 100.0f, 80.0f,
                              pdui_decorated_box(a,
                                  (PduiDecoration){ .border_width = 2.0f, .corner_radius = 12.0f },
                                  label(a, "border"))),
                pdui_sized_box(a, 100.0f, 80.0f,
                    pdui_decorated_box(a,
                        (PduiDecoration){
                            .has_fill = 1, .fill = kColorBlack, .corner_radius = 20.0f },
                        pdui_draw_mode(a, kDrawModeFillWhite, label(a, "fill")))),
                pdui_sized_box(a, 100.0f, 80.0f,
                    pdui_decorated_box(
                        a, (PduiDecoration){ .border_width = 4.0f }, label(a, "square"))))));
}

static PduiWidget* s_divider(PduiArena* a) {
    return pdui_padding_all(a, 40.0f,
        pdui_column(a,
            (PduiFlexStyle){
                .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER, .spacing = 10.0f },
            PDUI_CHILDREN(pdui_text(a, "above", NULL), pdui_divider(a, 1.0f),
                pdui_text(a, "between", NULL), pdui_divider(a, 3.0f),
                pdui_text(a, "below", NULL))));
}

static PduiWidget* s_vertical_divider(PduiArena* a) {
    return pdui_center(a,
        pdui_sized_box(a, PDUI_UNSET, 60.0f,
            row_of(a,
                PDUI_CHILDREN(pdui_text(a, "left", NULL), pdui_vertical_divider(a, 1.0f),
                    pdui_text(a, "middle", NULL), pdui_vertical_divider(a, 3.0f),
                    pdui_text(a, "right", NULL)))));
}

// ---------------------------------------------------------------------------
// Rows, columns and stacks
// ---------------------------------------------------------------------------

static PduiWidget* s_row(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_row(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_SPACE_EVENLY,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER },
            PDUI_CHILDREN(swatch(a, 1.0f, 60.0f, 40.0f), swatch(a, 0.5f, 60.0f, 100.0f),
                swatch(a, 0.25f, 60.0f, 70.0f))));
}

static PduiWidget* s_column(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .spacing = 8.0f },
            PDUI_CHILDREN(swatch(a, 1.0f, 200.0f, 40.0f), swatch(a, 0.5f, 120.0f, 40.0f),
                swatch(a, 0.25f, 300.0f, 40.0f))));
}

static PduiWidget* s_flex(PduiArena* a) {
    PduiAxis axis = (((int)(t / 2.0f)) % 2) ? PDUI_AXIS_VERTICAL : PDUI_AXIS_HORIZONTAL;

    return pdui_padding_all(a, 20.0f,
        pdui_flex(a, axis,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .spacing = 8.0f },
            PDUI_CHILDREN(chip(a, "one"), chip(a, "two"), chip(a, "three"))));
}

static PduiWidget* s_expanded(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_row(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH, .spacing = 6.0f },
            PDUI_CHILDREN(swatch(a, 1.0f, 50.0f, PDUI_UNSET),
                pdui_expanded(a, 1, outline(a, label(a, "flex 1"))),
                pdui_expanded(a, 2, outline(a, label(a, "flex 2"))))));
}

static PduiWidget* s_flexible(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_row(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER, .spacing = 6.0f },
            PDUI_CHILDREN(pdui_flexible(a, 1, chip(a, "fits the text")),
                pdui_expanded(a, 1, swatch(a, 0.5f, PDUI_UNSET, 60.0f)))));
}

static PduiWidget* s_spacer(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_row(a, (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER },
            PDUI_CHILDREN(chip(a, "left"), pdui_spacer(a, 1), chip(a, "middle"), pdui_spacer(a, 2),
                chip(a, "right"))));
}

static PduiWidget* s_wrap(PduiArena* a) {
    static const char* const words[] = { "pdui", "wraps", "children", "onto", "new", "runs", "when",
        "a", "line", "is", "full", "like", "this", "one" };
    PduiWidget* chips[14];
    for (int i = 0; i < 14; i++)
        chips[i] = chip(a, words[i]);

    return pdui_padding_all(a, 16.0f,
        pdui_sized_box(a, 150.0f + 210.0f * pdui_wavef(t, 5.0f), PDUI_UNSET,
            pdui_wrap(a, 6.0f, 6.0f, chips, 14)));
}

static PduiWidget* s_align(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
                PDUI_CHILDREN(pdui_align(a, PDUI_ALIGNMENT_TOP_LEFT, chip(a, "top left")),
                    pdui_align(a, PDUI_ALIGNMENT_TOP_RIGHT, chip(a, "top right")),
                    pdui_align(a, PDUI_ALIGNMENT_CENTER, chip(a, "center")),
                    pdui_align(a, PDUI_ALIGNMENT_BOTTOM_LEFT, chip(a, "bottom left")),
                    pdui_align(a, PDUI_ALIGNMENT_BOTTOM_RIGHT, chip(a, "bottom right"))))));
}

static PduiWidget* s_center(PduiArena* a) {
    return pdui_padding_all(a, 16.0f, outline(a, pdui_center(a, chip(a, "centered"))));
}

static PduiWidget* s_stack(PduiArena* a) {
    return pdui_center(a,
        pdui_stack(a, PDUI_ALIGNMENT_CENTER,
            PDUI_CHILDREN(swatch(a, 0.25f, 240.0f, 140.0f), swatch(a, 0.5f, 160.0f, 90.0f),
                filled(a, pdui_padding_all(a, 6.0f, pdui_text(a, "on top", NULL))))));
}

static PduiWidget* s_positioned(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
                PDUI_CHILDREN(
                    pdui_positioned(a, 10.0f, 10.0f, PDUI_UNSET, PDUI_UNSET, chip(a, "top left")),
                    pdui_positioned(
                        a, PDUI_UNSET, PDUI_UNSET, 10.0f, 10.0f, chip(a, "bottom right")),
                    pdui_positioned(a, 120.0f, 70.0f, 120.0f, 70.0f,
                        swatch(a, 0.5f, PDUI_UNSET, PDUI_UNSET))))));
}

static PduiWidget* s_positioned_fill(PduiArena* a) {
    return pdui_center(a,
        pdui_sized_box(a, 360.0f, 200.0f, // a Stack takes the size of its unpositioned children
            pdui_stack(a, PDUI_ALIGNMENT_CENTER,
                PDUI_CHILDREN(pdui_positioned_fill(a, pdui_dither_box(a, 0.25f, NULL)),
                    filled(a,
                        pdui_padding_all(
                            a, 6.0f, pdui_text(a, "the dither fills the stack", NULL)))))));
}

static PduiWidget* s_indexed_stack(PduiArena* a) {
    int index = ((int)t) % 3;

    return pdui_center(a,
        pdui_indexed_stack(a, index, PDUI_ALIGNMENT_CENTER,
            PDUI_CHILDREN(swatch(a, 1.0f, 200.0f, 120.0f),
                outline(a, pdui_sized_box(a, 200.0f, 120.0f, label(a, "child 1"))),
                swatch(a, 0.5f, 200.0f, 120.0f))));
}

static PduiWidget* page(PduiArena* a, const char* text, float level) {
    return pdui_padding_all(a, 20.0f,
        pdui_stack(a, PDUI_ALIGNMENT_CENTER,
            PDUI_CHILDREN(pdui_positioned_fill(a, swatch(a, level, PDUI_UNSET, PDUI_UNSET)),
                filled(a, pdui_padding_all(a, 8.0f, pdui_text(a, text, NULL))))));
}

static PduiWidget* s_page_view(PduiArena* a) {
    float hold = fmodf(t, 2.0f);
    float position = floorf(fmodf(t / 2.0f, 3.0f))
        + ((hold > 1.4f) ? pdui_ease_in_out_quad((hold - 1.4f) / 0.6f) : 0.0f);

    if (position > 2.0f)
        position = 2.0f - (position - 2.0f) * 2.0f;

    return pdui_page_view(a, position,
        PDUI_CHILDREN(page(a, "page 1", 0.25f), page(a, "page 2", 0.5f), page(a, "page 3", 0.75f)));
}

static PduiWidget* s_overlay(PduiArena* a) {
    static LCDPattern scrim = {
        [8] = 0x88,
        0x22,
        0x88,
        0x22,
        0x88,
        0x22,
        0x88,
        0x22, // the mask: a quarter black, the rest clear
    };
    PduiWidget* body = pdui_padding_all(a, 16.0f,
        pdui_paragraph(a,
            "The page underneath. An overlay puts a dialog on top with a scrim between. Only "
            "the dialog takes focus and presses.",
            NULL));
    PduiWidget* dialog = pdui_decorated_box(a,
        (PduiDecoration){
            .has_fill = 1, .fill = kColorWhite, .border_width = 2.0f, .corner_radius = 6.0f },
        pdui_padding_all(a, 12.0f,
            pdui_column(a,
                (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                    .spacing = 8.0f },
                PDUI_CHILDREN(pdui_text(a, "Save changes?", NULL),
                    pdui_button(
                        a, 1, NULL, NULL, pdui_padding_all(a, 3.0f, pdui_text(a, "OK", NULL)))))));

    return pdui_overlay(a, body, dialog, PDUI_ALIGNMENT_CENTER, (LCDColor)(uintptr_t)scrim, 1);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static PduiWidget* s_text(PduiArena* a) {
    return pdui_center(a, pdui_text(a, "Hello, Playdate!", NULL));
}

static PduiWidget* s_text_styled(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 10.0f },
            PDUI_CHILDREN(
                pdui_text_styled(a, "left", NULL, (PduiTextStyle){ .align = kAlignTextLeft }),
                pdui_text_styled(a, "center", NULL, (PduiTextStyle){ .align = kAlignTextCenter }),
                pdui_text_styled(a, "right", NULL, (PduiTextStyle){ .align = kAlignTextRight }),
                pdui_text_styled(a, "tracking 4", NULL,
                    (PduiTextStyle){ .align = kAlignTextCenter, .tracking = 4 }))));
}

static PduiWidget* s_text_ellipsis(PduiArena* a) {
    const char* text = "The quick brown fox jumps over the lazy dog";

    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START,
                .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 8.0f },
            PDUI_CHILDREN(pdui_sized_box(
                              a, 120.0f, PDUI_UNSET, outline(a, pdui_text_ellipsis(a, text, NULL))),
                pdui_sized_box(
                    a, 220.0f, PDUI_UNSET, outline(a, pdui_text_ellipsis(a, text, NULL))),
                outline(a, pdui_text_ellipsis(a, text, NULL)))));
}

static const char* const lorem
    = "pdui lays out widgets the way Flutter does: constraints go down, sizes go up, then the "
      "parent places each child. Text wraps at word boundaries.";

static PduiWidget* s_math(PduiArena* a) {
    float written = pdui_progress(t, 0.3f, 2.0f);

    return pdui_center(
        a, pdui_math(a, "x = \\frac{-b + \\sqrt{b^2 - 4ac}}{2a}", big, small, written));
}

static PduiWidget* s_math_symbols(PduiArena* a) { // for docs/latex.md
    static const char* const rows[] = {
        ("\\alpha  \\beta  \\gamma  \\delta  \\epsilon  \\theta  \\lambda  \\mu  \\pi  "
         "\\rho  \\sigma"),
        ("\\tau  \\phi  \\omega  \\Gamma  \\Delta  \\Sigma  \\Omega  \\partial  \\nabla  "
         "\\infty  90^\\circ"),
        "\\times \\div \\cdot \\pm \\le \\ge \\ne \\approx \\in \\to \\Rightarrow",
        "\\sum_{i=1}^n i = \\frac{n(n+1)}{2}   \\int_0^1 x^2 dx   \\left(\\frac{a}{b}\\right)^2",
        "\\lim_{x \\to 0} \\sqrt{x}   \\vec{v}  \\hat{x}  \\bar{y}",
    };
    PduiWidget* children[5];
    for (int i = 0; i < 5; i++)
        children[i] = pdui_math(a, rows[i], big, small, 1.0f);

    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN, .spacing = 2.0f }, children,
            5));
}

static void paint_graph(PduiCanvas* c, void* userdata) {
    (void)userdata;
    enum { POINTS = 61 };
    float wave[2 * POINTS];
    for (int i = 0; i < POINTS; i++) {
        wave[2 * i] = 5.0f * (float)i;
        wave[2 * i + 1] = -60.0f * sinf(pdui_radians(6.0f * (float)i));
    }
    pdui_canvas_translate(c, 50.0f, 120.0f);
    pdui_canvas_line(c, 0.0f, -90.0f, 0.0f, 90.0f);
    pdui_canvas_line(c, 0.0f, 0.0f, 320.0f, 0.0f);
    pdui_canvas_math(c, "\\frac{\\pi}{2}", 75.0f, 28.0f, small, small, 1.0f);
    pdui_canvas_math(c, "\\pi", 136.0f, 14.0f, small, small, 1.0f);
    pdui_canvas_math(c, "2\\pi", 318.0f, 14.0f, small, small, 1.0f);
    pdui_canvas_stroke(c, kColorBlack, 3.0f);
    pdui_canvas_path(c, wave, POINTS, pdui_progress(t, 0.3f, 2.0f));
    pdui_canvas_math(
        c, "y = \\sin \\theta", 210.0f, -60.0f, big, small, pdui_progress(t, 2.3f, 0.8f));
}

static PduiWidget* s_canvas_math(PduiArena* a) {
    return pdui_canvas(a, paint_graph, NULL);
}

static PduiWidget* s_paragraph(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        pdui_sized_box(a, 160.0f + 200.0f * pdui_wavef(t, 5.0f), PDUI_UNSET,
            outline(a, pdui_padding_all(a, 4.0f, pdui_paragraph(a, lorem, NULL)))));
}

static PduiWidget* s_paragraph_styled(PduiArena* a) {
    return pdui_padding_all(a, 20.0f,
        outline(a,
            pdui_padding_all(a, 6.0f,
                pdui_paragraph_styled(a, lorem, NULL,
                    (PduiTextStyle){ .align = kAlignTextCenter, .tracking = 1, .leading = 4 }))));
}

static PduiWidget* s_marquee(PduiArena* a) {
    return pdui_center(a,
        pdui_sized_box(a, 240.0f, PDUI_UNSET,
            outline(a,
                pdui_padding_all(a, 4.0f,
                    pdui_marquee(a,
                        "Now playing: a very long song title that does not fit in the box", NULL,
                        t * 40.0f)))));
}

static PduiWidget* s_default_text_style(PduiArena* a) {
    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 10.0f },
            PDUI_CHILDREN(pdui_text(a, "the system font", NULL),
                pdui_default_text_style(a, font,
                    pdui_column(a,
                        (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN },
                        PDUI_CHILDREN(pdui_text(a, "Asheville Sans 14 Bold", NULL),
                            pdui_text(a, "for all text inside", NULL)))))));
}

// ---------------------------------------------------------------------------
// Images
// ---------------------------------------------------------------------------

static PduiWidget* s_image(PduiArena* a) {
    return pdui_center(a,
        pdui_transform(a, 0.0f, 3.0f, 3.0f,
            row_of(a,
                PDUI_CHILDREN(pdui_image(a, icon), pdui_image(a, arrow), pdui_image(a, brick)))));
}

static PduiWidget* s_image_flipped(PduiArena* a) {
    return pdui_center(a,
        pdui_transform(a, 0.0f, 3.0f, 3.0f,
            row_of(a,
                PDUI_CHILDREN(pdui_image(a, arrow), pdui_image_flipped(a, arrow, kBitmapFlippedX),
                    pdui_image_flipped(a, arrow, kBitmapFlippedY),
                    pdui_image_flipped(a, arrow, kBitmapFlippedXY)))));
}

static PduiWidget* s_tiled_image(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        pdui_tiled_image(a, brick,
            pdui_center(
                a, filled(a, pdui_padding_all(a, 6.0f, pdui_text(a, "tiled behind", NULL))))));
}

static PduiWidget* s_nine_patch(PduiArena* a) {
    float w = 100.0f + 240.0f * pdui_wavef(t, 4.0f);

    return pdui_center(a,
        pdui_sized_box(a, w, 60.0f + 80.0f * pdui_wavef(t, 4.0f),
            pdui_nine_patch(a, panel, pdui_edge_insets_all(5.0f), label(a, "9-patch"))));
}

static PduiWidget* s_animated_image(PduiArena* a) {
    return pdui_center(
        a, pdui_transform(a, 0.0f, 4.0f, 4.0f, pdui_animated_image(a, pulse, t, 8.0f)));
}

static PduiWidget* s_tilemap(PduiArena* a) {
    return pdui_padding_all(a, 16.0f, outline(a, pdui_tilemap(a, tilemap, t * 32.0f, t * 32.0f)));
}

static PduiWidget* s_video(PduiArena* a) {
    return pdui_center(a, pdui_transform(a, 0.0f, 2.0f, 2.0f, pdui_video(a, movie, t, 1)));
}

static PduiWidget* s_video_stream(PduiArena* a) {
    PduiWidget* frame = pdui_video_stream(a, stream);

    return pdui_center(a, (frame != NULL) ? frame : pdui_text(a, "waiting for data", NULL));
}

static PduiWidget* s_qr_code(PduiArena* a) {
    return pdui_center(a, pdui_qr_code(a, &qr));
}

// ---------------------------------------------------------------------------
// Painting effects
// ---------------------------------------------------------------------------

static void paint_bars(PlaydateAPI* api, PduiRect bounds, void* userdata) {
    (void)userdata;
    for (float x = 0.0f; x < bounds.width; x += 10.0f) {
        float height = bounds.height * pdui_wavef(t - x * 0.01f, 3.0f);
        api->graphics->fillRect((int)(bounds.x + x), (int)(bounds.y + bounds.height - height), 6,
            (int)height, kColorBlack);
    }
}

static PduiWidget* s_custom_paint(PduiArena* a) {
    return pdui_custom_paint(a, paint_bars, NULL);
}

static void paint_flower(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_translate(c, c->width / 2.0f, c->height / 2.0f);
    pdui_canvas_rotate(c, t * 60.0f);
    for (int i = 0; i < 8; i++) {
        pdui_canvas_push(c);
        pdui_canvas_rotate(c, (float)i * 45.0f);
        pdui_canvas_fill(c, (float)i / 8.0f);
        pdui_canvas_ellipse(c, 64.0f, 0.0f, 76.0f, 36.0f);
        pdui_canvas_pop(c);
    }
    pdui_canvas_fill(c, 1.0f);
    pdui_canvas_circle(c, 0.0f, 0.0f, 40.0f);
}

static PduiWidget* s_canvas(PduiArena* a) {
    return pdui_canvas(a, paint_flower, NULL);
}

static PduiWidget* s_clip_rect(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(
                pdui_sized_box(a, 120.0f, 100.0f,
                    outline(a, pdui_offset_box(a, 40.0f, 40.0f, swatch(a, 0.75f, 120.0f, 100.0f)))),
                pdui_sized_box(a, 120.0f, 100.0f,
                    outline(a,
                        pdui_clip_rect(a,
                            pdui_offset_box(
                                a, 40.0f, 40.0f, swatch(a, 0.75f, 120.0f, 100.0f))))))));
}

static PduiWidget* s_invert_box(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(
                outline(a,
                    pdui_padding_all(a, 8.0f,
                        pdui_column(a, (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN },
                            PDUI_CHILDREN(pdui_text(a, "normal", NULL), pdui_image(a, icon))))),
                pdui_invert_box(a,
                    outline(a,
                        pdui_padding_all(a, 8.0f,
                            pdui_column(a,
                                (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN },
                                PDUI_CHILDREN(
                                    pdui_text(a, "inverted", NULL), pdui_image(a, icon)))))))));
}

static PduiWidget* s_draw_mode(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        pdui_tiled_image(a, brick,
            pdui_center(a,
                pdui_column(a,
                    (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                        .spacing = 8.0f,
                        .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER },
                    PDUI_CHILDREN(pdui_colored_box(a, kColorBlack,
                                      pdui_padding_all(a, 4.0f,
                                          pdui_draw_mode(a, kDrawModeFillWhite,
                                              pdui_text(a, "kDrawModeFillWhite", NULL)))),
                        pdui_colored_box(a, kColorWhite,
                            pdui_padding_all(a, 4.0f,
                                pdui_draw_mode(a, kDrawModeInverted, pdui_image(a, icon)))))))));
}

static PduiWidget* s_stencil(PduiArena* a) {
    return pdui_center(a,
        pdui_transform(a, 0.0f, 3.0f, 3.0f,
            pdui_stencil(a, mask, 0,
                pdui_colored_box(a, kColorBlack, pdui_sized_box(a, 64.0f, 24.0f, NULL)))));
}

static PduiWidget* s_visibility(PduiArena* a) {
    int on = pdui_blink_on(t, 0.8f, 0.8f);

    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 10.0f,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER },
            PDUI_CHILDREN(
                row_of(a,
                    PDUI_CHILDREN(chip(a, "a"), pdui_visibility(a, on, 1, chip(a, "keeps the gap")),
                        chip(a, "c"))),
                row_of(a,
                    PDUI_CHILDREN(chip(a, "a"), pdui_visibility(a, on, 0, chip(a, "collapses")),
                        chip(a, "c"))))));
}

static PduiWidget* s_offset_box(PduiArena* a) {
    return pdui_center(a,
        pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
            PDUI_CHILDREN(swatch(a, 0.25f, 120.0f, 80.0f),
                pdui_offset_box(a, 30.0f, 20.0f,
                    filled(a, pdui_sized_box(a, 120.0f, 80.0f, label(a, "offset")))))));
}

static PduiWidget* s_transform(PduiArena* a) {
    float s = 1.0f + 0.5f * pdui_wavef(t, 3.0f);

    return pdui_center(a,
        pdui_transform(a, t * 60.0f, s, s,
            filled(a, pdui_padding_all(a, 8.0f, pdui_text(a, "rotate + scale", NULL)))));
}

static PduiWidget* s_repaint_boundary(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH, .spacing = 8.0f },
            PDUI_CHILDREN(
                pdui_repaint_boundary(a, &cache, (int)(t / 2.0f),
                    outline(a,
                        pdui_padding_all(a, 6.0f,
                            pdui_paragraph(a,
                                pdui_arena_printf(a,
                                    "Painted once into a bitmap, then reused. Version %d.",
                                    (int)(t / 2.0f)),
                                NULL)))),
                pdui_expanded(a, 1, s_custom_paint(a)))));
}

// ---------------------------------------------------------------------------
// Scrolling
// ---------------------------------------------------------------------------

static PduiWidget* list_row(PduiArena* a, int index, void* userdata) {
    (void)userdata;
    PduiWidget* row = pdui_padding(a, pdui_edge_insets_symmetric(6.0f, 2.0f),
        pdui_text(a, pdui_arena_printf(a, "item %02d", index + 1), NULL));

    return (index == 3) ? pdui_invert_box(a, row) : row;
}

static float scroll_offset(float max) {
    return max * pdui_wavef(t, 6.0f);
}

static PduiWidget* s_list_view(PduiArena* a) {
    PduiWidget* rows[20];
    for (int i = 0; i < 20; i++)
        rows[i] = list_row(a, i, NULL);

    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_list_view(a, (PduiListViewStyle){ .spacing = 2.0f },
                scroll_offset(20 * 20.0f - 200.0f), rows, 20)));
}

static PduiWidget* s_list_view_builder(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_list_view_builder(a, (PduiListViewStyle){ 0 }, 20.0f, 1000,
                scroll_offset(1000 * 20.0f - 200.0f), list_row, NULL)));
}

static PduiWidget* grid_cell(PduiArena* a, int index, void* userdata) {
    (void)userdata;

    return outline(a, label(a, pdui_arena_printf(a, "%d", index + 1)));
}

static PduiWidget* s_grid_view(PduiArena* a) {
    PduiWidget* cells[24];
    for (int i = 0; i < 24; i++)
        cells[i] = grid_cell(a, i, NULL);

    return pdui_padding_all(a, 16.0f,
        pdui_grid_view(a,
            (PduiGridViewStyle){ .cross_count = 4,
                .main_spacing = 4.0f,
                .cross_spacing = 4.0f,
                .aspect_ratio = 2.0f },
            scroll_offset(130.0f), cells, 24));
}

static PduiWidget* s_grid_view_builder(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        pdui_grid_view_builder(a,
            (PduiGridViewStyle){ .cross_count = 3,
                .main_spacing = 4.0f,
                .cross_spacing = 4.0f,
                .axis = PDUI_AXIS_HORIZONTAL },
            300, scroll_offset(1200.0f), grid_cell, NULL));
}

static const char* const section_names[] = { "Fruit", "Tools", "Places" };
static const int section_counts[] = { 5, 8, 6 };

static PduiWidget* section_header(PduiArena* a, int section, void* userdata) {
    (void)userdata;

    return filled(a,
        pdui_padding(
            a, pdui_edge_insets_symmetric(6.0f, 0.0f), pdui_text(a, section_names[section], NULL)));
}

static PduiWidget* section_item(PduiArena* a, int section, int index, void* userdata) {
    (void)userdata;

    return pdui_padding(a, pdui_edge_insets_symmetric(6.0f, 0.0f),
        pdui_text(a, pdui_arena_printf(a, "%s %d", section_names[section], index + 1), NULL));
}

static PduiWidget* s_section_view(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_section_view(a,
                (PduiSectionViewStyle){ .item_extent = 20.0f,
                    .header_extent = 20.0f,
                    .main_spacing = 1.0f,
                    .pin_headers = 1 },
                section_counts, 3, scroll_offset(230.0f), section_header, section_item, NULL)));
}

static PduiWidget* s_single_child_scroll_view(PduiArena* a) {
    return pdui_padding_all(a, 16.0f,
        outline(a,
            pdui_single_child_scroll_view(a, PDUI_AXIS_VERTICAL, scroll_offset(200.0f),
                pdui_padding_all(a, 6.0f,
                    pdui_column(a,
                        (PduiFlexStyle){ .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                            .spacing = 8.0f },
                        PDUI_CHILDREN(pdui_paragraph(a, lorem, NULL),
                            swatch(a, 0.5f, PDUI_UNSET, 60.0f), pdui_paragraph(a, lorem, NULL),
                            pdui_text(a, "- end -", NULL)))))));
}

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

static PduiWidget* s_button(PduiArena* a) {
    return pdui_center(a,
        row_of(a,
            PDUI_CHILDREN(pdui_button(a, 0, NULL, NULL, chip(a, "Cancel")),
                pdui_button(a, 1, NULL, NULL, chip(a, "OK (focused)")))));
}

static PduiWidget* s_checkbox(PduiArena* a) {
    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN, .spacing = 8.0f },
            PDUI_CHILDREN(pdui_checkbox(a, 1, 0, NULL, NULL, pdui_text(a, "checked", NULL)),
                pdui_checkbox(a, 0, 1, NULL, NULL, pdui_text(a, "focused", NULL)),
                pdui_checkbox(a, 0, 0, NULL, NULL, pdui_text(a, "unchecked", NULL)))));
}

static PduiWidget* s_radio(PduiArena* a) {
    return pdui_center(a,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN, .spacing = 8.0f },
            PDUI_CHILDREN(pdui_radio(a, 1, 0, NULL, NULL, pdui_text(a, "small", NULL)),
                pdui_radio(a, 0, 1, NULL, NULL, pdui_text(a, "medium", NULL)),
                pdui_radio(a, 0, 0, NULL, NULL, pdui_text(a, "large", NULL)))));
}

static PduiWidget* s_tab_bar(PduiArena* a) {
    static const char* const tabs[] = { "grid", "list", "settings" };

    return pdui_padding_all(a, 16.0f,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH, .spacing = 8.0f },
            PDUI_CHILDREN(pdui_tab_bar(a, tabs, 3, ((int)t) % 3, NULL, NULL),
                pdui_expanded(
                    a, 1, swatch(a, 0.25f * (float)(((int)t) % 3 + 1), PDUI_UNSET, PDUI_UNSET)))));
}

static PduiWidget* s_slider(PduiArena* a) {
    return pdui_padding_all(a, 30.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 20.0f },
            PDUI_CHILDREN(pdui_slider(a, pdui_wavef(t, 4.0f), 1), pdui_slider(a, 0.3f, 0))));
}

static PduiWidget* s_progress_bar(PduiArena* a) {
    return pdui_padding_all(a, 30.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 20.0f },
            PDUI_CHILDREN(
                pdui_progress_bar(a, fmodf(t / 4.0f, 1.0f)), pdui_progress_bar(a, 0.66f))));
}

static PduiWidget* s_spinner(PduiArena* a) {
    return pdui_center(a, pdui_transform(a, 0.0f, 3.0f, 3.0f, pdui_spinner(a, t)));
}

static PduiWidget* s_option_selector(PduiArena* a) {
    static const char* const themes[] = { "light", "dark", "dither" };

    return pdui_padding_all(a, 30.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 12.0f },
            PDUI_CHILDREN(pdui_option_selector(a, themes[((int)t) % 3], 1, NULL),
                pdui_option_selector(a, "slow", 0, NULL))));
}

// ---------------------------------------------------------------------------
// Text entry
// ---------------------------------------------------------------------------

static PduiWidget* s_keyboard(PduiArena* a) {
    return pdui_padding_all(
        a, 8.0f, pdui_align(a, PDUI_ALIGNMENT_BOTTOM_CENTER, pdui_keyboard(a, &keyboard, NULL)));
}

static PduiWidget* s_text_field(PduiArena* a) {
    static PduiTextFieldState empty;

    return pdui_padding_all(a, 30.0f,
        pdui_column(a,
            (PduiFlexStyle){ .main_axis_alignment = PDUI_MAIN_AXIS_ALIGNMENT_CENTER,
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 12.0f },
            PDUI_CHILDREN(pdui_text_field(a, &field, "your name", 1, NULL),
                pdui_text_field(a, &empty, "placeholder", 0, NULL))));
}

static PduiWidget* s_text_field_keyboard(PduiArena* a) {
    PduiTextFieldState* open = &field;
    open->editing = 1;
    PduiWidget* w = pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
        PDUI_CHILDREN(pdui_positioned(
                          a, 8.0f, 8.0f, 8.0f, PDUI_UNSET, pdui_text_field(a, open, NULL, 1, NULL)),
            pdui_positioned(
                a, 0.0f, PDUI_UNSET, 0.0f, 0.0f, pdui_text_field_keyboard(a, open, NULL))));
    open->editing = 0;

    return w;
}

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

static PduiWidget* s_crank_indicator(PduiArena* a) {
    return pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
        PDUI_CHILDREN(
            pdui_positioned_fill(a,
                pdui_padding_all(a, 16.0f, pdui_text(a, "Shown while the crank is docked.", NULL))),
            pdui_positioned(a, PDUI_UNSET, PDUI_UNSET, 0.0f, 0.0f,
                pdui_crank_indicator(a, "Use the crank!", t))));
}

static PduiWidget* s_status(PduiArena* a) {
    return pdui_center(a,
        pdui_transform(a, 0.0f, 2.0f, 2.0f,
            row_of(a, PDUI_CHILDREN(pdui_wifi(a), pdui_battery(a), pdui_clock(a, NULL)))));
}

static PduiWidget* s_leaderboard(PduiArena* a) {
    static PDListScore rows[] = { { 1, 9001, "ada" }, { 2, 4200, "grace" }, { 3, 420, "you" },
        { 4, 77, "linus" }, { 5, 7, "zed" } };
    static PDScoresList scores = { .count = 5, .scores = rows };

    return pdui_padding_all(a, 16.0f,
        pdui_row(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_START, .spacing = 16.0f },
            PDUI_CHILDREN(pdui_expanded(a, 1, pdui_leaderboard(a, &scores, "you", t, NULL)),
                pdui_expanded(a, 1, pdui_leaderboard(a, NULL, NULL, t, NULL)))));
}

// ---------------------------------------------------------------------------
// Async
// ---------------------------------------------------------------------------

static PduiWidget* build_message(PduiArena* a, const PduiSnapshot* snapshot, void* userdata) {
    (void)userdata;

    switch (snapshot->state) {
    case PDUI_ASYNC_WAITING:
        return pdui_center(a, pdui_spinner(a, t));
    case PDUI_ASYNC_ERROR:
        return pdui_center(
            a, pdui_text(a, pdui_arena_printf(a, "Error: %s", snapshot->error), NULL));
    case PDUI_ASYNC_DATA:
        break;
    }

    return pdui_center(a, pdui_text(a, snapshot->data, NULL));
}

static PduiWidget* s_async_builder(PduiArena* a) {
    static PduiSnapshot weather;

    if (t < 1.5f) // a game sets these when a result arrives
        weather = (PduiSnapshot){ 0 };
    else if (t < 3.0f)
        pdui_snapshot_set(&weather, "Sunny, 21 degrees");
    else
        pdui_snapshot_fail(&weather, "No Wi-Fi");

    return pdui_async_builder(a, &weather, build_message, NULL);
}

static PduiWidget* s_fetch(PduiArena* a) {
    static PduiFetch hello = { .purpose = "to show a message from the pdui site" };
    static float refresh_at;
    int loading = hello.snapshot.state == PDUI_ASYNC_WAITING;

    if (t == 0.0f || (t >= refresh_at && !loading)) { // 8 seconds apart, not each frame
        refresh_at = t + 8.0f;
        pdui_fetch(&hello, "pdui.ampersanda.dev", "/hello.txt");
    }

    return pdui_async_builder(a, &hello.snapshot, build_message, NULL);
}

static const char* const answers[] = { "not asked", "asking", "granted", "denied" };

static PduiWidget* s_request_network(PduiArena* a) {
    static PduiPermission network;

    if (network == PDUI_PERMISSION_UNKNOWN)
        pdui_request_network(
            &network, "pdui.ampersanda.dev", "to show a message from the pdui site");

    return label(a, pdui_arena_printf(a, "Network: %s", answers[network]));
}

static PduiWidget* s_request_microphone(PduiArena* a) {
    static PduiPermission microphone;

    if (microphone == PDUI_PERMISSION_UNKNOWN)
        pdui_request_microphone(&microphone, "to show a sound level");

    return label(a, pdui_arena_printf(a, "Microphone: %s", answers[microphone]));
}

// ---------------------------------------------------------------------------
// The picture of a frame, for the README
// ---------------------------------------------------------------------------

static const struct {
    float x, y;
    const char* name;
    const char* code;
    const char* text;
} steps[] = {
    { 16.0f, 16.0f, "Build", "pdui_arena_reset, then your widgets",
        "A new tree, made from your state." },
    { 148.0f, 16.0f, "Layout", "pdui_render_frame", "Limits go down, sizes come up." },
    { 280.0f, 16.0f, "Paint", "pdui_render_frame", "The tree is drawn on the screen." },
    { 280.0f, 100.0f, "Input", "pdui_dispatch_press, pdui_focus_move",
        "A presses. The d-pad moves the focus." },
    { 16.0f, 100.0f, "Your state", "focus, scroll offsets, data",
        "You keep the state from frame to frame." },
};

static void draw_arrows(PduiCanvas* c, void* userdata) {
    (void)userdata;
    pdui_canvas_stroke(c, kColorBlack, 2.0f);
    pdui_canvas_line(c, 120.0f, 36.0f, 138.0f, 36.0f);
    pdui_canvas_line(c, 252.0f, 36.0f, 270.0f, 36.0f);
    pdui_canvas_line(c, 332.0f, 56.0f, 332.0f, 90.0f);
    pdui_canvas_line(c, 280.0f, 120.0f, 130.0f, 120.0f);
    pdui_canvas_line(c, 68.0f, 100.0f, 68.0f, 66.0f);
    pdui_canvas_no_stroke(c);
    pdui_canvas_fill(c, 1.0f);
    pdui_canvas_triangle(c, 136.0f, 30.0f, 136.0f, 42.0f, 146.0f, 36.0f);
    pdui_canvas_triangle(c, 268.0f, 30.0f, 268.0f, 42.0f, 278.0f, 36.0f);
    pdui_canvas_triangle(c, 326.0f, 88.0f, 338.0f, 88.0f, 332.0f, 98.0f);
    pdui_canvas_triangle(c, 132.0f, 114.0f, 132.0f, 126.0f, 122.0f, 120.0f);
    pdui_canvas_triangle(c, 62.0f, 68.0f, 74.0f, 68.0f, 68.0f, 58.0f);
}

static PduiWidget* step_box(PduiArena* a, int i, int active) {
    PduiWidget* name = label(a, steps[i].name);

    return pdui_positioned(a, steps[i].x, steps[i].y, PDUI_UNSET, PDUI_UNSET,
        pdui_sized_box(a, 104.0f, 40.0f, active ? filled(a, name) : outline(a, name)));
}

static PduiWidget* s_render_frame(PduiArena* a) {
    int active = (int)(t / 1.5f) % 5; // 0 to 4

    return pdui_stack(a, PDUI_ALIGNMENT_TOP_LEFT,
        PDUI_CHILDREN(pdui_positioned_fill(a, pdui_canvas(a, draw_arrows, NULL)),
            step_box(a, 0, active == 0), step_box(a, 1, active == 1), step_box(a, 2, active == 2),
            step_box(a, 3, active == 3), step_box(a, 4, active == 4),
            pdui_positioned(a, 16.0f, 168.0f, 16.0f, PDUI_UNSET,
                pdui_column(a, (PduiFlexStyle){ .spacing = 6.0f },
                    // NOLINTNEXTLINE(clang-analyzer-security.ArrayBound): active is 0 to 4
                    PDUI_CHILDREN(pdui_text(a, steps[active].text, NULL),
                        pdui_text(a, steps[active].code, NULL))))));
}

// ---------------------------------------------------------------------------
// The catalog
// ---------------------------------------------------------------------------

// `seconds` > 0: animated, captured as a GIF of that length (one full loop). < 0: not captured.
// The questions of the pdui_request_ functions show once per Playdate, so those are saved by hand.
static const struct {
    const char* name;
    Sample build;
    float seconds;
} entries[] = {
    { "pdui_sized_box", s_sized_box, 0 },
    { "pdui_padding", s_padding, 0 },
    { "pdui_padding_all", s_padding_all, 0 },
    { "pdui_fractionally_sized_box", s_fractionally_sized_box, 0 },
    { "pdui_constrained_box", s_constrained_box, 0 },
    { "pdui_aspect_ratio", s_aspect_ratio, 0 },
    { "pdui_fitted_box", s_fitted_box, 0 },
    { "pdui_animated_box", s_animated_box, 3 },
    { "pdui_layout_builder", s_layout_builder, 4 },
    { "pdui_colored_box", s_colored_box, 0 },
    { "pdui_dither_box", s_dither_box, 0 },
    { "pdui_decorated_box", s_decorated_box, 0 },
    { "pdui_divider", s_divider, 0 },
    { "pdui_vertical_divider", s_vertical_divider, 0 },
    { "pdui_row", s_row, 0 },
    { "pdui_column", s_column, 0 },
    { "pdui_flex", s_flex, 4 },
    { "pdui_expanded", s_expanded, 0 },
    { "pdui_flexible", s_flexible, 0 },
    { "pdui_spacer", s_spacer, 0 },
    { "pdui_wrap", s_wrap, 5 },
    { "pdui_align", s_align, 0 },
    { "pdui_center", s_center, 0 },
    { "pdui_stack", s_stack, 0 },
    { "pdui_positioned", s_positioned, 0 },
    { "pdui_positioned_fill", s_positioned_fill, 0 },
    { "pdui_indexed_stack", s_indexed_stack, 3 },
    { "pdui_page_view", s_page_view, 6 },
    { "pdui_overlay", s_overlay, 0 },
    { "pdui_text", s_text, 0 },
    { "pdui_text_styled", s_text_styled, 0 },
    { "pdui_text_ellipsis", s_text_ellipsis, 0 },
    { "pdui_math", s_math, 4 },
    { "pdui_math_symbols", s_math_symbols, 0 },
    { "pdui_canvas_math", s_canvas_math, 4 },
    { "pdui_paragraph", s_paragraph, 5 },
    { "pdui_paragraph_styled", s_paragraph_styled, 0 },
    { "pdui_marquee", s_marquee, 6 },
    { "pdui_default_text_style", s_default_text_style, 0 },
    { "pdui_image", s_image, 0 },
    { "pdui_image_flipped", s_image_flipped, 0 },
    { "pdui_tiled_image", s_tiled_image, 0 },
    { "pdui_nine_patch", s_nine_patch, 4 },
    { "pdui_animated_image", s_animated_image, 2 },
    { "pdui_tilemap", s_tilemap, 2 },
    { "pdui_video", s_video, 2 },
    { "pdui_video_stream", s_video_stream, -1 },
    { "pdui_qr_code", s_qr_code, 0 },
    { "pdui_custom_paint", s_custom_paint, 3 },
    { "pdui_canvas", s_canvas, 6 },
    { "pdui_clip_rect", s_clip_rect, 0 },
    { "pdui_invert_box", s_invert_box, 0 },
    { "pdui_draw_mode", s_draw_mode, 0 },
    { "pdui_stencil", s_stencil, 0 },
    { "pdui_visibility", s_visibility, 3.2f },
    { "pdui_offset_box", s_offset_box, 0 },
    { "pdui_transform", s_transform, 6 },
    { "pdui_repaint_boundary", s_repaint_boundary, 6 },
    { "pdui_list_view", s_list_view, 6 },
    { "pdui_list_view_builder", s_list_view_builder, 6 },
    { "pdui_grid_view", s_grid_view, 6 },
    { "pdui_grid_view_builder", s_grid_view_builder, 6 },
    { "pdui_section_view", s_section_view, 6 },
    { "pdui_single_child_scroll_view", s_single_child_scroll_view, 6 },
    { "pdui_button", s_button, 0 },
    { "pdui_checkbox", s_checkbox, 0 },
    { "pdui_radio", s_radio, 0 },
    { "pdui_tab_bar", s_tab_bar, 3 },
    { "pdui_slider", s_slider, 4 },
    { "pdui_progress_bar", s_progress_bar, 4 },
    { "pdui_spinner", s_spinner, 2 },
    { "pdui_option_selector", s_option_selector, 3 },
    { "pdui_keyboard", s_keyboard, 0 },
    { "pdui_text_field", s_text_field, 0 },
    { "pdui_text_field_keyboard", s_text_field_keyboard, 0 },
    { "pdui_crank_indicator", s_crank_indicator, 3 },
    { "pdui_clock", s_status, 0 },
    { "pdui_battery", s_status, 0 },
    { "pdui_wifi", s_status, 0 },
    { "pdui_leaderboard", s_leaderboard, 2 },
    { "pdui_async_builder", s_async_builder, 4.5f },
    { "pdui_request_network", s_request_network, -1 },
    { "pdui_request_microphone", s_request_microphone, -1 },
    { "pdui_fetch", s_fetch, 8 },
    { "pdui_render_frame", s_render_frame, 7.5f },
};
#define ENTRIES ((int)(sizeof(entries) / sizeof(entries[0])))

static int current;

static int update(void* userdata) {
    static uint8_t buffer[128 * 1024];
    static PduiArena arena;
    (void)userdata;
    PDButtons pushed;
    pd->system->getButtonState(NULL, &pushed, NULL);
    int step = ((pushed & kButtonRight) != 0) - ((pushed & kButtonLeft) != 0);

    if (step != 0 || arena.base == NULL) {
        current = (current + step + ENTRIES) % ENTRIES;
        t = 0.0f;
        grow.init = 0;
        pd->system->logToConsole(
            "%d %s %.1f", current, entries[current].name, (double)entries[current].seconds);
    }

    if (arena.base == NULL)
        pdui_arena_init(&arena, buffer, sizeof(buffer));
#ifdef PDUI_DUMP
    // Shows only the wanted entries, in order, each for a second plus its length,
    // as docs/capture.py does, without waiting for the clock.
    static char wanted[2048];
    static int finished;
    int dumping = 0;

    if (wanted[0] == '\0') {
        dump_read(pd, "wanted", wanted + 1, sizeof(wanted) - 2);
        wanted[0] = ' ';
        strcat(wanted, " ");
        pd->display->setRefreshRate(0.0f);
    }
    while (!finished) {
        char key[64];
        snprintf(key, sizeof(key), " %s ", entries[current].name);
        float seconds = entries[current].seconds;
        dumping = seconds >= 0.0f && strstr(wanted, key) != NULL && t < 1.0f + seconds + 0.001f;

        if (dumping)
            break;

        if (current == ENTRIES - 1) {
            finished = 1;
            dump_done(pd);
            break;
        }
        current++;
        t = 0.0f;
        grow.init = 0;
    }
#endif
    pdui_arena_reset(&arena);
    pd->graphics->clear(kColorWhite);
    pdui_render_frame(entries[current].build(&arena), pd);
    sounds_update();
#ifdef PDUI_DUMP
    if (dumping)
        dump_frame(pd, entries[current].name, t);
#endif
    t += 0.02f;

    return 1;
}

static LCDBitmap* begin_bitmap(int width, int height, LCDColor background) {
    LCDBitmap* bitmap = pd->graphics->newBitmap(width, height, background);
    pd->graphics->pushContext(bitmap);

    return bitmap;
}

static void init(void) {
    pdui_init(pd);
    pd->system->setAutoLockDisabled(1); // a locked Playdate cannot be captured
    sounds_init(pd);
    const char* err = NULL;
    font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
    big = pd->graphics->loadFont("/System/Fonts/Roobert-20-Medium.pft", &err);
    small = pd->graphics->loadFont("/System/Fonts/Roobert-11-Medium.pft", &err);
    pulse = pd->graphics->loadBitmapTable("pulse", &err);
    movie = pd->graphics->video->loadVideo("clip");
    stream = pd->graphics->videostream->newPlayer();

    icon = begin_bitmap(16, 16, kColorBlack);
    pd->graphics->fillEllipse(2, 2, 12, 12, 0.0f, 360.0f, kColorWhite);
    pd->graphics->popContext();

    arrow = begin_bitmap(16, 16, kColorClear);
    pd->graphics->fillTriangle(0, 0, 15, 4, 0, 8, kColorBlack);
    pd->graphics->fillRect(0, 8, 2, 8, kColorBlack);
    pd->graphics->popContext();

    brick = begin_bitmap(16, 16, kColorWhite);
    pd->graphics->drawLine(0, 0, 15, 0, 1, kColorBlack);
    pd->graphics->drawLine(0, 8, 15, 8, 1, kColorBlack);
    pd->graphics->drawLine(4, 0, 4, 8, 1, kColorBlack);
    pd->graphics->drawLine(12, 8, 12, 15, 1, kColorBlack);
    pd->graphics->popContext();

    panel = begin_bitmap(16, 16, kColorWhite);
    pd->graphics->drawRoundRect(0, 0, 16, 16, 4, 2, kColorBlack);
    pd->graphics->popContext();

    mask = begin_bitmap(64, 24, kColorBlack);
    pd->graphics->fillEllipse(0, 0, 24, 24, 0.0f, 0.0f, kColorWhite);
    pd->graphics->fillEllipse(32, 4, 32, 16, 0.0f, 0.0f, kColorWhite);
    pd->graphics->popContext();

    enum { COLUMNS = 40, ROWS = 24 };
    static uint16_t tiles[COLUMNS * ROWS];
    for (int i = 0; i < COLUMNS * ROWS; i++)
        tiles[i] = (uint16_t)((i % COLUMNS + i / COLUMNS) % 4);
    tilemap = pd->graphics->tilemap->newTilemap();
    pd->graphics->tilemap->setImageTable(tilemap, pulse);
    pd->graphics->tilemap->setSize(tilemap, COLUMNS, ROWS);
    pd->graphics->tilemap->setTiles(tilemap, tiles, COLUMNS * ROWS, COLUMNS);

    pdui_qr_encode(&qr, "https://pdui.ampersanda.dev");
    static char keys[16] = "hello";
    pdui_keyboard_init(&keyboard, keys, sizeof(keys));
    keyboard.row = 2;
    keyboard.col = 4;
    pdui_text_field_init(&field, typed, sizeof(typed));

    pd->system->setAutoLockDisabled(1); // stays on USB through long captures
    pd->system->setUpdateCallback(update, NULL);
    pd->display->setRefreshRate(50.0f);
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI* api, PDSystemEvent event, uint32_t arg) {
    (void)arg;

    if (event == kEventInit) {
        pd = api;
        init();
    }

    return 0;
}
