// Reduce Flashing, crank prompt, system menu, translations, clock, battery,
// Wi-Fi and leaderboard.

#include "pdui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Blink
// ---------------------------------------------------------------------------

int pdui_reduce_flashing(void) {
    return pdui_pd != NULL && pdui_pd->system->getReduceFlashing();
}

int pdui_blink_on(float time, float on_seconds, float off_seconds) {
    float period = on_seconds + off_seconds;

    if (period <= 0.0f || pdui_reduce_flashing())
        return 1;

    return fmodf(time, period) < on_seconds;
}

// ---------------------------------------------------------------------------
// Crank indicator
// ---------------------------------------------------------------------------

static void pdui_crank_glyph_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    float angle = *(const float*)userdata;
    float cx = b.x + b.width * 0.5f;
    float cy = b.y + b.height * 0.5f;
    float hx = cx + cosf(angle) * 12.0f;
    float hy = cy + sinf(angle) * 12.0f;
    pd->graphics->drawEllipse(
        pdui_px(cx - 8.0f), pdui_px(cy - 8.0f), 16, 16, 2, 0.0f, 0.0f, kColorWhite);
    pd->graphics->drawLine(pdui_px(cx), pdui_px(cy), pdui_px(hx), pdui_px(hy), 3, kColorWhite);
    pd->graphics->fillEllipse(
        pdui_px(hx - 4.0f), pdui_px(hy - 4.0f), 8, 8, 0.0f, 0.0f, kColorWhite);
}

static void pdui_crank_tail_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    (void)userdata;
    pd->graphics->fillTriangle(pdui_px(b.x), pdui_px(b.y), pdui_px(b.x), pdui_px(b.y + b.height),
        pdui_px(b.x + b.width), pdui_px(b.y + b.height * 0.5f), kColorBlack);
}

PduiWidget* pdui_crank_indicator(PduiArena* arena, const char* label, float time) {
    float* angle = (float*)pdui_arena_alloc(arena, sizeof(float));

    if (angle == NULL)
        return NULL;
    *angle = fmodf(time, 1.0f) * 6.2831853f;
    int show_label = label != NULL && fmodf(time, 3.0f) < 1.0f;
    // The hidden label still takes part in layout, so the bubble keeps its
    // size while the two alternate.
    PduiWidget* text = (label != NULL)
        ? pdui_visibility(arena, show_label, 1,
              pdui_draw_mode(arena, kDrawModeFillWhite, pdui_text(arena, label, NULL)))
        : NULL;
    PduiWidget* glyph = pdui_visibility(arena, !show_label, 1,
        pdui_sized_box(
            arena, 34.0f, 34.0f, pdui_custom_paint(arena, pdui_crank_glyph_paint, angle)));
    PduiWidget* bubble = pdui_decorated_box(arena,
        (PduiDecoration){ .has_fill = 1, .fill = kColorBlack, .corner_radius = 6.0f },
        pdui_padding(arena, pdui_edge_insets_symmetric(10.0f, 4.0f),
            pdui_stack(arena, PDUI_ALIGNMENT_CENTER, PDUI_CHILDREN(text, glyph))));
    PduiWidget* row = pdui_row(arena,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
        },
        PDUI_CHILDREN(bubble,
            pdui_sized_box(
                arena, 8.0f, 16.0f, pdui_custom_paint(arena, pdui_crank_tail_paint, NULL))));

    return pdui_decorated_box(arena,
        (PduiDecoration){ .has_fill = 1, .fill = kColorWhite, .corner_radius = 8.0f },
        pdui_padding(arena, (PduiEdgeInsets){ 2.0f, 2.0f, 0.0f, 2.0f }, row));
}

// ---------------------------------------------------------------------------
// System menu
// ---------------------------------------------------------------------------

static void pdui_menu_changed(void* userdata) {
    const PduiMenuBinding* b = (const PduiMenuBinding*)userdata;
    *b->value = pdui_pd->system->getMenuItemValue(b->item);
}

int pdui_menu_bind_checkmark(PduiMenuBinding* binding, const char* title, int* value) {
    if (pdui_pd == NULL)
        return 0;
    binding->value = value;
    binding->item
        = pdui_pd->system->addCheckmarkMenuItem(title, *value != 0, pdui_menu_changed, binding);

    return binding->item != NULL;
}

int pdui_menu_bind_options(
    PduiMenuBinding* binding, const char* title, const char** options, int count, int* value) {
    if (pdui_pd == NULL)
        return 0;
    binding->value = value;
    binding->item
        = pdui_pd->system->addOptionsMenuItem(title, options, count, pdui_menu_changed, binding);

    if (binding->item == NULL)
        return 0;
    pdui_pd->system->setMenuItemValue(binding->item, *value);

    return 1;
}

void pdui_set_menu_image(PduiWidget* root, int x_offset) {
    static LCDBitmap* current; // the system shows it until it is replaced

    if (pdui_pd == NULL)
        return;
    LCDBitmap* next = pdui_render_to_bitmap(root, pdui_pd, LCD_COLUMNS, LCD_ROWS);
    pdui_pd->system->setMenuImage(next, x_offset);

    if (current != NULL)
        pdui_pd->graphics->freeBitmap(current);
    current = next;
}

// ---------------------------------------------------------------------------
// Localization and clock
// ---------------------------------------------------------------------------

const char* pdui_tr(PduiArena* arena, const char* key) {
    char* found = (pdui_pd != NULL && key != NULL)
        ? pdui_pd->system->getLocalizedText(key, kPDLanguageSystem)
        : NULL;

    if (found == NULL)
        return key;
    size_t size = strlen(found) + 1;
    char* copy = (char*)pdui_arena_alloc(arena, size);

    if (copy != NULL)
        memcpy(copy, found, size);
    pdui_pd->system->realloc(found, 0);

    return (copy != NULL) ? copy : key;
}

PduiWidget* pdui_clock(PduiArena* arena, LCDFont* font) {
    if (pdui_pd == NULL)
        return NULL;
    const struct playdate_sys* sys = pdui_pd->system;
    struct PDDateTime now;
    sys->convertEpochToDateTime(
        (uint32_t)((int64_t)sys->getSecondsSinceEpoch(NULL) + sys->getTimezoneOffset()), &now);

    if (sys->shouldDisplay24HourTime())
        return pdui_text(arena, pdui_arena_printf(arena, "%02d:%02d", now.hour, now.minute), font);
    int hour = (now.hour % 12 == 0) ? 12 : now.hour % 12;

    return pdui_text(arena,
        pdui_arena_printf(arena, "%d:%02d %s", hour, now.minute, (now.hour < 12) ? "AM" : "PM"),
        font);
}

// ---------------------------------------------------------------------------
// Battery and Wi-Fi
// ---------------------------------------------------------------------------

static void pdui_battery_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    (void)userdata;
    int x = pdui_px(b.x);
    int y = pdui_px(b.y);
    float level = pdui_clampf(pd->system->getBatteryPercentage() * 0.01f, 0.0f, 1.0f);
    pd->graphics->drawRoundRect(x, y, 24, 12, 2, 1, kColorBlack);
    pd->graphics->fillRect(x + 24, y + 4, 2, 4, kColorBlack);
    pd->graphics->fillRect(x + 2, y + 2, (int)(20.0f * level + 0.5f), 8, kColorBlack);

    if (pd->system->getPowerStatus() & kPDPowerStatusCharging) {
        // XOR shows the bolt over both the filled and empty parts.
        int bolt[] = { x + 13, y + 1, x + 7, y + 7, x + 11, y + 7, x + 10, y + 11, x + 16, y + 5,
            x + 12, y + 5 };
        pd->graphics->fillPolygon(6, bolt, kColorXOR, kPolygonFillNonZero);
    }
}

PduiWidget* pdui_battery(PduiArena* arena) {
    return pdui_sized_box(arena, 26.0f, 12.0f, pdui_custom_paint(arena, pdui_battery_paint, NULL));
}

static void pdui_wifi_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    (void)userdata;
    int cx = pdui_px(b.x + b.width * 0.5f);
    int cy = pdui_px(b.y + b.height) - 2;
    for (int r = 4; r <= 12; r += 4)
        pd->graphics->drawEllipse(cx - r, cy - r, 2 * r, 2 * r, 2, -45.0f, 45.0f, kColorBlack);
    pd->graphics->fillRect(cx - 1, cy - 1, 2, 2, kColorBlack);

    if (pd->network->getStatus() != kWifiConnected) {
        pd->graphics->drawLine(pdui_px(b.x) + 2, pdui_px(b.y) + 1, pdui_px(b.x + b.width) - 3,
            pdui_px(b.y + b.height) - 2, 4, kColorWhite);
        pd->graphics->drawLine(pdui_px(b.x) + 2, pdui_px(b.y) + 1, pdui_px(b.x + b.width) - 3,
            pdui_px(b.y + b.height) - 2, 2, kColorBlack);
    }
}

PduiWidget* pdui_wifi(PduiArena* arena) {
    return pdui_sized_box(arena, 18.0f, 14.0f, pdui_custom_paint(arena, pdui_wifi_paint, NULL));
}

// ---------------------------------------------------------------------------
// Leaderboard
// ---------------------------------------------------------------------------

PduiWidget* pdui_leaderboard(
    PduiArena* arena, const PDScoresList* scores, const char* player, float time, LCDFont* font) {
    if (scores == NULL)
        return pdui_center(arena, pdui_spinner(arena, time));
    int count = (int)scores->count;
    PduiWidget** rows = (count > 0)
        ? (PduiWidget**)pdui_arena_alloc(arena, (size_t)count * sizeof(PduiWidget*))
        : NULL;

    if (rows == NULL)
        count = 0;
    for (int i = 0; i < count; i++) {
        const PDListScore* s = &scores->scores[i];
        const char* name = (s->player != NULL) ? s->player : "";
        rows[i] = pdui_padding(arena, pdui_edge_insets_symmetric(4.0f, 1.0f),
            pdui_row(arena, (PduiFlexStyle){ .spacing = 6.0f },
                PDUI_CHILDREN(pdui_text(arena,
                                  pdui_arena_printf(arena, "%lu.", (unsigned long)s->rank), font),
                    pdui_expanded(arena, 1, pdui_text_ellipsis(arena, name, font)),
                    pdui_text(
                        arena, pdui_arena_printf(arena, "%lu", (unsigned long)s->value), font))));

        if (player != NULL && strcmp(player, name) == 0)
            rows[i] = pdui_invert_box(arena, rows[i]);
    }

    return pdui_column(arena,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .main_axis_size = PDUI_MAIN_AXIS_SIZE_MIN,
        },
        rows, count);
}
