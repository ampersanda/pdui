// Button, Checkbox, Radio, TabBar, Slider, ProgressBar, Spinner and
// OptionSelector.

#include "pui_internal.h"

static void pui_draw_focus_ring(PlaydateAPI* pd, PuiPixels r) {
    pd->graphics->drawRoundRect(r.x, r.y, r.width, r.height, 3, 2, kColorBlack);
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

PuiWidget* pui_button(
    PuiArena* arena, int focused, PuiOnPress on_press, void* userdata, PuiWidget* child) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_BUTTON, child);
    if (w == NULL)
        return NULL;
    w->as.button.focused = focused;
    w->as.button.on_press = on_press;
    w->as.button.userdata = userdata;
    return w;
}

void pui_paint_button(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    if (w->as.button.focused)
        pui_draw_focus_ring(pd, pui_pixels(x, y, w->size));
}

// ---------------------------------------------------------------------------
// Checkbox and Radio
// ---------------------------------------------------------------------------

static PuiWidget* pui_toggle(PuiArena* arena, int on, int focused, PuiOnPress on_press,
    void* userdata, PuiWidget* label, float outer_radius, float inner_radius) {
    PuiWidget* mark = pui_decorated_box(arena,
        (PuiDecoration){ .has_fill = 1, .fill = kColorBlack, .corner_radius = inner_radius }, NULL);
    PuiWidget* glyph = pui_decorated_box(arena,
        (PuiDecoration){
            .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = outer_radius },
        pui_sized_box(arena, 12.0f, 12.0f,
            on ? pui_center(arena, pui_sized_box(arena, 6.0f, 6.0f, mark)) : NULL));
    return pui_button(arena, focused, on_press, userdata,
        pui_padding_all(arena, 3.0f,
            pui_row(arena,
                (PuiFlexStyle){
                    .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
                    .spacing = 6.0f,
                },
                PUI_CHILDREN(glyph, label))));
}

PuiWidget* pui_checkbox(PuiArena* arena, int checked, int focused, PuiOnPress on_toggle,
    void* userdata, PuiWidget* label) {
    return pui_toggle(arena, checked, focused, on_toggle, userdata, label, 2.0f, 0.0f);
}

PuiWidget* pui_radio(PuiArena* arena, int selected, int focused, PuiOnPress on_select,
    void* userdata, PuiWidget* label) {
    return pui_toggle(arena, selected, focused, on_select, userdata, label, 6.0f, 3.0f);
}

// ---------------------------------------------------------------------------
// TabBar
// ---------------------------------------------------------------------------

typedef struct {
    PuiOnSelect on_select;
    void* userdata;
    int index;
} PuiTab;

static void pui_tab_pressed(void* userdata) {
    const PuiTab* tab = (const PuiTab*)userdata;
    if (tab->on_select != NULL)
        tab->on_select(tab->index, tab->userdata);
}

PuiWidget* pui_tab_bar(PuiArena* arena, const char* const* labels, int count, int active,
    PuiOnSelect on_select, void* userdata) {
    if (labels == NULL || count <= 0)
        return NULL;
    PuiTab* tabs = (PuiTab*)pui_arena_alloc(arena, (size_t)count * sizeof(PuiTab));
    PuiWidget** buttons = (PuiWidget**)pui_arena_alloc(arena, (size_t)count * sizeof(PuiWidget*));
    if (tabs == NULL || buttons == NULL)
        return NULL;
    for (int i = 0; i < count; i++) {
        tabs[i] = (PuiTab){ on_select, userdata, i };
        // The underline goes in the padding below the label.
        PuiWidget* label = pui_padding(
            arena, (PuiEdgeInsets){ .bottom = 3.0f }, pui_text(arena, labels[i], NULL));
        PuiWidget* underline = (i == active)
            ? pui_positioned(arena, 0.0f, PUI_UNSET, 0.0f, 0.0f,
                  pui_sized_box(arena, PUI_UNSET, 2.0f, pui_colored_box(arena, kColorBlack, NULL)))
            : NULL;
        buttons[i] = pui_button(arena, 0, pui_tab_pressed, &tabs[i],
            pui_padding_all(arena, 3.0f,
                pui_stack(arena, PUI_ALIGNMENT_TOP_LEFT, PUI_CHILDREN(label, underline))));
    }
    return pui_row(arena,
        (PuiFlexStyle){ .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN, .spacing = 6.0f }, buttons,
        count);
}

// ---------------------------------------------------------------------------
// Slider, ProgressBar and Spinner
// ---------------------------------------------------------------------------

static void pui_layout_bar(PuiWidget* w, PuiConstraints c, float height) {
    w->size = pui_constraints_constrain(c, (PuiSize){ pui_fill(c.max_width, 120.0f), height });
}

PuiWidget* pui_slider(PuiArena* arena, float value, int focused) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_SLIDER, NULL);
    if (w == NULL)
        return NULL;
    w->as.slider.value = pui_clampf(value, 0.0f, 1.0f);
    w->as.slider.focused = focused;
    return w;
}

void pui_layout_slider(PuiWidget* w, PuiConstraints c) {
    pui_layout_bar(w, c, 16.0f);
}

void pui_paint_slider(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    const float r = 6.0f; // thumb radius
    float travel = w->size.width - 2.0f * r;
    float cx = x + r + w->as.slider.value * travel;
    float cy = y + w->size.height * 0.5f;
    if (travel > 0.0f)
        pd->graphics->fillRect(
            (int)(x + r), (int)(cy - 1.0f), (int)(travel + 0.5f), 2, kColorBlack);
    int left = (int)(cx - r);
    int top = (int)(cy - r);
    int d = (int)(2.0f * r);
    pd->graphics->fillEllipse(left, top, d, d, 0.0f, 0.0f, kColorWhite);
    pd->graphics->drawEllipse(left, top, d, d, 2, 0.0f, 0.0f, kColorBlack);
    if (w->as.slider.focused)
        pd->graphics->fillEllipse(
            (int)(cx - 3.0f), (int)(cy - 3.0f), 6, 6, 0.0f, 0.0f, kColorBlack);
}

PuiWidget* pui_progress_bar(PuiArena* arena, float value) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_PROGRESS_BAR, NULL);
    if (w != NULL)
        w->as.progress_bar.value = pui_clampf(value, 0.0f, 1.0f);
    return w;
}

void pui_layout_progress_bar(PuiWidget* w, PuiConstraints c) {
    pui_layout_bar(w, c, 8.0f);
}

void pui_paint_progress_bar(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    PuiPixels r = pui_pixels(x, y, w->size);
    pd->graphics->drawRoundRect(r.x, r.y, r.width, r.height, 3, 1, kColorBlack);
    int fill = (int)((float)(r.width - 4) * w->as.progress_bar.value + 0.5f);
    if (fill > 0 && r.height > 4)
        pd->graphics->fillRoundRect(r.x + 2, r.y + 2, fill, r.height - 4, 2, kColorBlack);
}

static void pui_spinner_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    float start = *(const float*)userdata;
    float d = fminf(b.width, b.height);
    pd->graphics->drawEllipse((int)(b.x + (b.width - d) * 0.5f), (int)(b.y + (b.height - d) * 0.5f),
        (int)d, (int)d, 3, start, start + 270.0f, kColorBlack);
}

PuiWidget* pui_spinner(PuiArena* arena, float time) {
    float* start = (float*)pui_arena_alloc(arena, sizeof(float));
    if (start == NULL)
        return NULL;
    *start = fmodf(time * 360.0f, 360.0f);
    return pui_sized_box(arena, 20.0f, 20.0f, pui_custom_paint(arena, pui_spinner_paint, start));
}

// ---------------------------------------------------------------------------
// OptionSelector
// ---------------------------------------------------------------------------

PuiWidget* pui_option_selector(PuiArena* arena, const char* label, int focused, LCDFont* font) {
    PuiWidget* w = pui_widget_alloc(arena, PUI_WIDGET_OPTION_SELECTOR, NULL);
    if (w == NULL)
        return NULL;
    w->as.option_selector.label = pui_label(label, font);
    w->as.option_selector.focused = focused;
    return w;
}

int pui_option_selector_step(int index, int count, PDButtons pushed) {
    if (count <= 0)
        return 0;
    if (pushed & kButtonLeft)
        index--;
    if (pushed & kButtonRight)
        index++;
    return (index % count + count) % count;
}

void pui_layout_option_selector(PuiWidget* w, PuiConstraints c) {
    const float arrows = 44.0f; // both arrows and their gaps
    PuiLabel* label = &w->as.option_selector.label;
    pui_label_resolve_font(&label->font);
    PuiSize size = { arrows, 20.0f };
    if (pui_pd != NULL && label->font != NULL) {
        size.width += pui_label_width(pui_pd, label);
        size.height = (float)pui_pd->graphics->getFontHeight(label->font) + 6.0f;
    }
    size.width = pui_fill(c.max_width, size.width);
    w->size = pui_constraints_constrain(c, size);
}

void pui_paint_option_selector(const PuiWidget* w, PlaydateAPI* pd, float x, float y) {
    float right = x + w->size.width;
    float cy = y + w->size.height * 0.5f;
    int top = (int)(cy - 5.0f);
    int bottom = (int)(cy + 5.0f);
    pd->graphics->fillTriangle(
        (int)(x + 11.0f), top, (int)(x + 11.0f), bottom, (int)(x + 4.0f), (int)cy, kColorBlack);
    pd->graphics->fillTriangle((int)(right - 11.0f), top, (int)(right - 11.0f), bottom,
        (int)(right - 4.0f), (int)cy, kColorBlack);
    pui_draw_label_centered(
        pd, &w->as.option_selector.label, (PuiRect){ x, y, w->size.width, w->size.height });
    if (w->as.option_selector.focused)
        pui_draw_focus_ring(pd, pui_pixels(x, y, w->size));
}
