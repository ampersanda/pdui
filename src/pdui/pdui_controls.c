// Button, Checkbox, Radio, TabBar, Slider, ProgressBar, Spinner and
// OptionSelector.

#include "pdui_internal.h"

static void pdui_draw_focus_ring(PlaydateAPI* pd, PduiPixels r) {
    pd->graphics->drawRoundRect(r.x, r.y, r.width, r.height, 3, 2, kColorBlack);
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

PduiWidget* pdui_button(
    PduiArena* arena, int focused, PduiOnPress on_press, void* userdata, PduiWidget* child) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_BUTTON, child);

    if (w == NULL)
        return NULL;
    w->as.button.focused = focused;
    w->as.button.on_press = on_press;
    w->as.button.userdata = userdata;

    return w;
}

void pdui_paint_button(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.button.focused)
        pdui_draw_focus_ring(pd, pdui_pixels(x, y, w->size));
}

// ---------------------------------------------------------------------------
// Checkbox and Radio
// ---------------------------------------------------------------------------

static PduiWidget* pdui_toggle(PduiArena* arena, int on, int focused, PduiOnPress on_press,
    void* userdata, PduiWidget* label, float outer_radius, float inner_radius) {
    PduiWidget* mark = pdui_decorated_box(arena,
        (PduiDecoration){ .has_fill = 1, .fill = kColorBlack, .corner_radius = inner_radius },
        NULL);
    PduiWidget* glyph = pdui_decorated_box(arena,
        (PduiDecoration){
            .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = outer_radius },
        pdui_sized_box(arena, 12.0f, 12.0f,
            on ? pdui_center(arena, pdui_sized_box(arena, 6.0f, 6.0f, mark)) : NULL));

    return pdui_button(arena, focused, on_press, userdata,
        pdui_padding_all(arena, 3.0f,
            pdui_row(arena,
                (PduiFlexStyle){
                    .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
                    .spacing = 6.0f,
                },
                PDUI_CHILDREN(glyph, label))));
}

PduiWidget* pdui_checkbox(PduiArena* arena, int checked, int focused, PduiOnPress on_toggle,
    void* userdata, PduiWidget* label) {
    return pdui_toggle(arena, checked, focused, on_toggle, userdata, label, 2.0f, 0.0f);
}

PduiWidget* pdui_radio(PduiArena* arena, int selected, int focused, PduiOnPress on_select,
    void* userdata, PduiWidget* label) {
    return pdui_toggle(arena, selected, focused, on_select, userdata, label, 6.0f, 3.0f);
}

// ---------------------------------------------------------------------------
// TabBar
// ---------------------------------------------------------------------------

typedef struct {
    PduiOnSelect on_select;
    void* userdata;
    int index;
} PduiTab;

static void pdui_tab_pressed(void* userdata) {
    const PduiTab* tab = (const PduiTab*)userdata;

    if (tab->on_select != NULL)
        tab->on_select(tab->index, tab->userdata);
}

PduiWidget* pdui_tab_bar(PduiArena* arena, const char* const* labels, int count, int active,
    PduiOnSelect on_select, void* userdata) {
    if (labels == NULL || count <= 0)
        return NULL;
    PduiTab* tabs = (PduiTab*)pdui_arena_alloc(arena, (size_t)count * sizeof(PduiTab));
    PduiWidget** buttons
        = (PduiWidget**)pdui_arena_alloc(arena, (size_t)count * sizeof(PduiWidget*));

    if (tabs == NULL || buttons == NULL)
        return NULL;
    for (int i = 0; i < count; i++) {
        tabs[i] = (PduiTab){ on_select, userdata, i };
        // The underline goes in the padding below the label.
        PduiWidget* label = pdui_padding(
            arena, (PduiEdgeInsets){ .bottom = 3.0f }, pdui_text(arena, labels[i], NULL));
        PduiWidget* underline = (i == active) ? pdui_positioned(arena, 0.0f, PDUI_UNSET, 0.0f, 0.0f,
                                                    pdui_sized_box(arena, PDUI_UNSET, 2.0f,
                                                        pdui_colored_box(arena, kColorBlack, NULL)))
                                              : NULL;
        buttons[i] = pdui_button(arena, 0, pdui_tab_pressed, &tabs[i],
            pdui_padding_all(arena, 3.0f,
                pdui_stack(arena, PDUI_ALIGNMENT_TOP_LEFT, PDUI_CHILDREN(label, underline))));
    }

    return pdui_row(arena,
        (PduiFlexStyle){ .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN, .spacing = 6.0f }, buttons,
        count);
}

// ---------------------------------------------------------------------------
// Slider, ProgressBar and Spinner
// ---------------------------------------------------------------------------

static void pdui_layout_bar(PduiWidget* w, PduiConstraints c, float height) {
    w->size = pdui_constraints_constrain(c, (PduiSize){ pdui_fill(c.max_width, 120.0f), height });
}

PduiWidget* pdui_slider(PduiArena* arena, float value, int focused) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_SLIDER, NULL);

    if (w == NULL)
        return NULL;
    w->as.slider.value = pdui_clampf(value, 0.0f, 1.0f);
    w->as.slider.focused = focused;

    return w;
}

void pdui_layout_slider(PduiWidget* w, PduiConstraints c) {
    pdui_layout_bar(w, c, 16.0f);
}

void pdui_paint_slider(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    const float r = 6.0f; // thumb radius
    float travel = w->size.width - 2.0f * r;
    float cx = x + r + w->as.slider.value * travel;
    float cy = y + w->size.height * 0.5f;

    if (travel > 0.0f)
        pd->graphics->fillRect(
            pdui_px(x + r), pdui_px(cy - 1.0f), (int)(travel + 0.5f), 2, kColorBlack);
    int left = pdui_px(cx - r);
    int top = pdui_px(cy - r);
    int d = (int)(2.0f * r);
    pd->graphics->fillEllipse(left, top, d, d, 0.0f, 0.0f, kColorWhite);
    pd->graphics->drawEllipse(left, top, d, d, 2, 0.0f, 0.0f, kColorBlack);

    if (w->as.slider.focused)
        pd->graphics->fillEllipse(
            pdui_px(cx - 3.0f), pdui_px(cy - 3.0f), 6, 6, 0.0f, 0.0f, kColorBlack);
}

PduiWidget* pdui_progress_bar(PduiArena* arena, float value) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_PROGRESS_BAR, NULL);

    if (w != NULL)
        w->as.progress_bar.value = pdui_clampf(value, 0.0f, 1.0f);

    return w;
}

void pdui_layout_progress_bar(PduiWidget* w, PduiConstraints c) {
    pdui_layout_bar(w, c, 8.0f);
}

void pdui_paint_progress_bar(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    PduiPixels r = pdui_pixels(x, y, w->size);
    pd->graphics->drawRoundRect(r.x, r.y, r.width, r.height, 3, 1, kColorBlack);
    int fill = (int)((float)(r.width - 4) * w->as.progress_bar.value + 0.5f);

    if (fill > 0 && r.height > 4)
        pd->graphics->fillRoundRect(r.x + 2, r.y + 2, fill, r.height - 4, 2, kColorBlack);
}

static void pdui_spinner_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    float start = *(const float*)userdata;
    float d = fminf(b.width, b.height);
    pd->graphics->drawEllipse(pdui_px(b.x + (b.width - d) * 0.5f),
        pdui_px(b.y + (b.height - d) * 0.5f), (int)d, (int)d, 3, start, start + 270.0f,
        kColorBlack);
}

PduiWidget* pdui_spinner(PduiArena* arena, float time) {
    float* start = (float*)pdui_arena_alloc(arena, sizeof(float));

    if (start == NULL)
        return NULL;
    *start = fmodf(time * 360.0f, 360.0f);

    return pdui_sized_box(arena, 20.0f, 20.0f, pdui_custom_paint(arena, pdui_spinner_paint, start));
}

// ---------------------------------------------------------------------------
// OptionSelector
// ---------------------------------------------------------------------------

PduiWidget* pdui_option_selector(PduiArena* arena, const char* label, int focused, LCDFont* font) {
    PduiWidget* w = pdui_widget_alloc(arena, PDUI_WIDGET_OPTION_SELECTOR, NULL);

    if (w == NULL)
        return NULL;
    w->as.option_selector.label = pdui_label(label, font);
    w->as.option_selector.focused = focused;

    return w;
}

int pdui_option_selector_step(int index, int count, PDButtons pushed) {
    if (count <= 0)
        return 0;

    if (pushed & kButtonLeft)
        index--;

    if (pushed & kButtonRight)
        index++;

    return (index % count + count) % count;
}

void pdui_layout_option_selector(PduiWidget* w, PduiConstraints c) {
    const float arrows = 44.0f; // both arrows and their gaps
    PduiLabel* label = &w->as.option_selector.label;
    pdui_label_resolve_font(&label->font);
    PduiSize size = { arrows, 20.0f };

    if (pdui_pd != NULL) {
        size.width += pdui_label_width(pdui_pd, label);
        size.height = (float)pdui_pd->graphics->getFontHeight(label->font) + 6.0f;
    }
    size.width = pdui_fill(c.max_width, size.width);
    w->size = pdui_constraints_constrain(c, size);
}

void pdui_paint_option_selector(const PduiWidget* w, PlaydateAPI* pd, float x, float y) {
    float right = x + w->size.width;
    float cy = y + w->size.height * 0.5f;
    int top = pdui_px(cy - 5.0f);
    int bottom = pdui_px(cy + 5.0f);
    pd->graphics->fillTriangle(pdui_px(x + 11.0f), top, pdui_px(x + 11.0f), bottom,
        pdui_px(x + 4.0f), pdui_px(cy), kColorBlack);
    pd->graphics->fillTriangle(pdui_px(right - 11.0f), top, pdui_px(right - 11.0f), bottom,
        pdui_px(right - 4.0f), pdui_px(cy), kColorBlack);
    pdui_draw_label_centered(
        pd, &w->as.option_selector.label, (PduiRect){ x, y, w->size.width, w->size.height });

    if (w->as.option_selector.focused)
        pdui_draw_focus_ring(pd, pdui_pixels(x, y, w->size));
}
