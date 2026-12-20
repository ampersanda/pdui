// Page 10: a list in sections with pinned headers, and system widgets.
// Up/down and the crank move the selection. The system menu can unpin the
// headers.

#include "demo.h"

#define SECTIONS 3
static const char* const section_names[SECTIONS] = { "Fruit", "Tools", "Places" };
static const int section_counts[SECTIONS] = { 5, 8, 6 };

static int selected; // counted across all sections
static int moved; // this frame
static float scroll;
static PuiQrCode qr;
static int pin_headers = 1;
static PuiWidget* sections;

static int flat_row(int section, int index) {
    for (int s = 0; s < section; s++)
        index += section_counts[s];
    return index;
}

static void init(Demo* d) {
    (void)d;
    static PuiMenuBinding binding;
    pui_qr_encode(&qr, "https://play.date");
    pui_menu_bind_checkmark(&binding, "pin headers", &pin_headers);
}

static void input(Demo* d) {
    static PuiCrankTicks crank;
    int previous = selected;
    int last = flat_row(SECTIONS, 0) - 1;
    selected += d->steps + pui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);
    selected = (selected < 0) ? 0 : (selected > last) ? last : selected;
    moved = (selected != previous);
}

static PuiWidget* build_section_header(PuiArena* a, int section, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    return pui_colored_box(a, kColorBlack,
        pui_padding(a, pui_edge_insets_symmetric(4.0f, 0.0f),
            pui_draw_mode(a, kDrawModeFillWhite, pui_text(a, section_names[section], d->font))));
}

static PuiWidget* build_section_item(PuiArena* a, int section, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    PuiWidget* row = pui_padding(a, pui_edge_insets_symmetric(4.0f, 0.0f),
        pui_text(a, index % 2 ? "odd row" : "even row", d->font));
    return (flat_row(section, index) == selected) ? pui_invert_box(a, row) : row;
}

static PuiWidget* build(Demo* d) {
    PuiArena* a = &d->arena;
    static PDListScore rows[] = { { 1, 9001, "ada" }, { 2, 420, "you" }, { 3, 7, "zed" } };
    static PDScoresList scores = { .count = 3, .scores = rows };

    sections = pui_section_view(a,
        (PuiSectionViewStyle){
            .item_extent = 18.0f,
            .header_extent = 18.0f,
            .main_spacing = 1.0f,
            .pin_headers = pin_headers,
        },
        section_counts, SECTIONS, scroll, build_section_header, build_section_item, d);

    PuiWidget* status_row = pui_row(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_text(a, d->number, NULL), pui_spacer(a, 1), pui_wifi(a), pui_battery(a),
            pui_clock(a, NULL)));
    PuiWidget* side = pui_column(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 4.0f,
        },
        PUI_CHILDREN(pui_expanded(a, 1, pui_center(a, pui_qr_code(a, &qr))),
            pui_leaderboard(a, &scores, "you", d->time, NULL)));
    PuiWidget* body = pui_column(a,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(status_row,
            pui_expanded(a, 1,
                pui_row(a,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                        .spacing = 10.0f,
                    },
                    PUI_CHILDREN(pui_expanded(a, 1, side), pui_expanded(a, 1, sections))))));
    PuiWidget* prompt = d->pd->system->isCrankDocked()
        ? pui_positioned(a, PUI_UNSET, PUI_UNSET, 0.0f, 0.0f,
              pui_crank_indicator(a, "Use the crank!", d->time))
        : NULL;
    return pui_default_text_style(a, d->font,
        pui_stack(a, PUI_ALIGNMENT_TOP_LEFT, PUI_CHILDREN(pui_positioned_fill(a, body), prompt)));
}

static void after_layout(Demo* d, PuiWidget* root) {
    (void)d;
    (void)root;
    if (!moved)
        return;
    moved = 0;
    int section = 0;
    int row = selected;
    while (row >= section_counts[section])
        row -= section_counts[section++];
    scroll = pui_section_view_reveal_offset(sections, section, row);
}

const DemoPage page_system
    = { .init = init, .input = input, .build = build, .after_layout = after_layout };
