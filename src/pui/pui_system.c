// System integration: blink, crank, system menu, localization, clock,
// battery, Wi-Fi, leaderboard.

#include "pui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Blink
// ---------------------------------------------------------------------------

int pui_reduce_flashing(void) {
    return pui_pd != NULL && pui_pd->system->getReduceFlashing();
}

int pui_blink_on(float time, float on_seconds, float off_seconds) {
    float period = on_seconds + off_seconds;
    if (period <= 0.0f || pui_reduce_flashing())
        return 1;
    return fmodf(time, period) < on_seconds;
}

// ---------------------------------------------------------------------------
// Crank
// ---------------------------------------------------------------------------

int pui_crank_ticks(PuiCrankTicks* state, float crank_change, int ticks_per_revolution) {
    if (ticks_per_revolution <= 0)
        return 0;
    float tick = 360.0f / (float)ticks_per_revolution;
    state->degrees += crank_change;
    int steps = (int)(state->degrees / tick);
    state->degrees -= (float)steps * tick;
    return steps;
}

// Side view of a crank: a hub ring, an arm, and a handle that goes around.
static void pui_crank_glyph_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    float angle = *(const float*)userdata;
    float cx = b.x + b.width * 0.5f;
    float cy = b.y + b.height * 0.5f;
    float hx = cx + cosf(angle) * 12.0f;
    float hy = cy + sinf(angle) * 12.0f;
    pd->graphics->drawEllipse(
        (int)(cx - 8.0f), (int)(cy - 8.0f), 16, 16, 2, 0.0f, 0.0f, kColorWhite);
    pd->graphics->drawLine((int)cx, (int)cy, (int)hx, (int)hy, 3, kColorWhite);
    pd->graphics->fillEllipse((int)(hx - 4.0f), (int)(hy - 4.0f), 8, 8, 0.0f, 0.0f, kColorWhite);
}

static void pui_crank_tail_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    (void)userdata;
    pd->graphics->fillTriangle((int)b.x, (int)b.y, (int)b.x, (int)(b.y + b.height),
        (int)(b.x + b.width), (int)(b.y + b.height * 0.5f), kColorBlack);
}

PuiWidget* pui_crank_indicator(PuiArena* arena, const char* label, float time) {
    float* angle = (float*)pui_arena_alloc(arena, sizeof(float));
    if (angle == NULL)
        return NULL;
    *angle = fmodf(time, 1.0f) * 6.2831853f;
    int show_label = label != NULL && fmodf(time, 3.0f) < 1.0f;
    // The hidden label still takes part in layout, so the bubble keeps its
    // size while the two alternate.
    PuiWidget* text = (label != NULL)
        ? pui_visibility(arena, show_label, 1,
              pui_draw_mode(arena, kDrawModeFillWhite, pui_text(arena, label, NULL)))
        : NULL;
    PuiWidget* glyph = pui_visibility(arena, !show_label, 1,
        pui_sized_box(arena, 34.0f, 34.0f, pui_custom_paint(arena, pui_crank_glyph_paint, angle)));
    PuiWidget* bubble = pui_decorated_box(arena,
        (PuiDecoration){ .has_fill = 1, .fill = kColorBlack, .corner_radius = 6.0f },
        pui_padding(arena, pui_edge_insets_symmetric(10.0f, 4.0f),
            pui_stack(arena, PUI_ALIGNMENT_CENTER, PUI_CHILDREN(text, glyph))));
    PuiWidget* row = pui_row(arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
        },
        PUI_CHILDREN(bubble,
            pui_sized_box(
                arena, 8.0f, 16.0f, pui_custom_paint(arena, pui_crank_tail_paint, NULL))));
    // White rim, so the bubble stands out from whatever it covers.
    return pui_decorated_box(arena,
        (PuiDecoration){ .has_fill = 1, .fill = kColorWhite, .corner_radius = 8.0f },
        pui_padding(arena, (PuiEdgeInsets){ 2.0f, 2.0f, 0.0f, 2.0f }, row));
}

// ---------------------------------------------------------------------------
// System menu
// ---------------------------------------------------------------------------

static void pui_menu_changed(void* userdata) {
    const PuiMenuBinding* b = (const PuiMenuBinding*)userdata;
    *b->value = pui_pd->system->getMenuItemValue(b->item);
}

int pui_menu_bind_checkmark(PuiMenuBinding* binding, const char* title, int* value) {
    if (pui_pd == NULL)
        return 0;
    binding->value = value;
    binding->item
        = pui_pd->system->addCheckmarkMenuItem(title, *value != 0, pui_menu_changed, binding);
    return binding->item != NULL;
}

int pui_menu_bind_options(
    PuiMenuBinding* binding, const char* title, const char** options, int count, int* value) {
    if (pui_pd == NULL)
        return 0;
    binding->value = value;
    binding->item
        = pui_pd->system->addOptionsMenuItem(title, options, count, pui_menu_changed, binding);
    if (binding->item == NULL)
        return 0;
    pui_pd->system->setMenuItemValue(binding->item, *value);
    return 1;
}

void pui_set_menu_image(PuiWidget* root, int x_offset) {
    static LCDBitmap* current; // the system shows it until it is replaced
    if (pui_pd == NULL)
        return;
    LCDBitmap* next = pui_render_to_bitmap(root, pui_pd, LCD_COLUMNS, LCD_ROWS);
    pui_pd->system->setMenuImage(next, x_offset);
    if (current != NULL)
        pui_pd->graphics->freeBitmap(current);
    current = next;
}

// ---------------------------------------------------------------------------
// Localization and clock
// ---------------------------------------------------------------------------

const char* pui_tr(PuiArena* arena, const char* key) {
    char* found = (pui_pd != NULL && key != NULL)
        ? pui_pd->system->getLocalizedText(key, kPDLanguageSystem)
        : NULL;
    if (found == NULL)
        return key;
    size_t size = strlen(found) + 1;
    char* copy = (char*)pui_arena_alloc(arena, size);
    if (copy != NULL)
        memcpy(copy, found, size);
    pui_pd->system->realloc(found, 0); // ours to free
    return (copy != NULL) ? copy : key;
}

PuiWidget* pui_clock(PuiArena* arena, LCDFont* font) {
    if (pui_pd == NULL)
        return NULL;
    const struct playdate_sys* sys = pui_pd->system;
    struct PDDateTime now;
    sys->convertEpochToDateTime(
        (uint32_t)((int64_t)sys->getSecondsSinceEpoch(NULL) + sys->getTimezoneOffset()), &now);
    if (sys->shouldDisplay24HourTime())
        return pui_text(arena, pui_arena_printf(arena, "%02d:%02d", now.hour, now.minute), font);
    int hour = (now.hour % 12 == 0) ? 12 : now.hour % 12;
    return pui_text(arena,
        pui_arena_printf(arena, "%d:%02d %s", hour, now.minute, (now.hour < 12) ? "AM" : "PM"),
        font);
}

// ---------------------------------------------------------------------------
// Battery and Wi-Fi
// ---------------------------------------------------------------------------

static void pui_battery_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    (void)userdata;
    int x = (int)b.x;
    int y = (int)b.y;
    float level = pui_clampf(pd->system->getBatteryPercentage() * 0.01f, 0.0f, 1.0f);
    pd->graphics->drawRoundRect(x, y, 24, 12, 2, 1, kColorBlack);
    pd->graphics->fillRect(x + 24, y + 4, 2, 4, kColorBlack);
    pd->graphics->fillRect(x + 2, y + 2, (int)(20.0f * level + 0.5f), 8, kColorBlack);
    if (pd->system->getPowerStatus() & kPDPowerStatusCharging) {
        // XOR keeps the bolt visible over both the filled and empty parts.
        int bolt[] = { x + 13, y + 1, x + 7, y + 7, x + 11, y + 7, x + 10, y + 11, x + 16, y + 5,
            x + 12, y + 5 };
        pd->graphics->fillPolygon(6, bolt, kColorXOR, kPolygonFillNonZero);
    }
}

PuiWidget* pui_battery(PuiArena* arena) {
    return pui_sized_box(arena, 26.0f, 12.0f, pui_custom_paint(arena, pui_battery_paint, NULL));
}

static void pui_wifi_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    (void)userdata;
    int cx = (int)(b.x + b.width * 0.5f);
    int cy = (int)(b.y + b.height) - 2; // arcs share this center
    for (int r = 4; r <= 12; r += 4)
        pd->graphics->drawEllipse(cx - r, cy - r, 2 * r, 2 * r, 2, -45.0f, 45.0f, kColorBlack);
    pd->graphics->fillRect(cx - 1, cy - 1, 2, 2, kColorBlack);
    if (pd->network->getStatus() != kWifiConnected) {
        pd->graphics->drawLine((int)b.x + 2, (int)b.y + 1, (int)(b.x + b.width) - 3,
            (int)(b.y + b.height) - 2, 4, kColorWhite);
        pd->graphics->drawLine((int)b.x + 2, (int)b.y + 1, (int)(b.x + b.width) - 3,
            (int)(b.y + b.height) - 2, 2, kColorBlack);
    }
}

PuiWidget* pui_wifi(PuiArena* arena) {
    return pui_sized_box(arena, 18.0f, 14.0f, pui_custom_paint(arena, pui_wifi_paint, NULL));
}

// ---------------------------------------------------------------------------
// Leaderboard
// ---------------------------------------------------------------------------

PuiWidget* pui_leaderboard(
    PuiArena* arena, const PDScoresList* scores, const char* player, float time, LCDFont* font) {
    if (scores == NULL)
        return pui_center(arena, pui_spinner(arena, time));
    int count = (int)scores->count;
    PuiWidget** rows = (count > 0)
        ? (PuiWidget**)pui_arena_alloc(arena, (size_t)count * sizeof(PuiWidget*))
        : NULL;
    if (rows == NULL)
        count = 0;
    for (int i = 0; i < count; i++) {
        const PDListScore* s = &scores->scores[i];
        const char* name = (s->player != NULL) ? s->player : "";
        rows[i] = pui_padding(arena, pui_edge_insets_symmetric(4.0f, 1.0f),
            pui_row(arena, (PuiFlexStyle){ .spacing = 6.0f },
                PUI_CHILDREN(
                    pui_text(arena, pui_arena_printf(arena, "%lu.", (unsigned long)s->rank), font),
                    pui_expanded(arena, 1, pui_text_ellipsis(arena, name, font)),
                    pui_text(
                        arena, pui_arena_printf(arena, "%lu", (unsigned long)s->value), font))));
        if (player != NULL && strcmp(player, name) == 0)
            rows[i] = pui_invert_box(arena, rows[i]);
    }
    return pui_column(arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
        },
        rows, count);
}
