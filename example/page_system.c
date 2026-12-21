// A list in sections with pinned headers, and system widgets.
// Up/down and the crank move the selection. The system menu can unpin the
// headers.

#include "demo.h"

#define SECTIONS 3
static const char* const section_names[SECTIONS] = { "Fruit", "Tools", "Places" };
static const int section_counts[SECTIONS] = { 5, 8, 6 };

static int selected; // counted across all sections
static int moved; // this frame
static float scroll;
static PduiQrCode qr;
static int pin_headers = 1;
static PduiWidget* sections;

static int flat_row(int section, int index) {
    for (int s = 0; s < section; s++)
        index += section_counts[s];
    return index;
}

static void init(Demo* d) {
    (void)d;
    static PduiMenuBinding binding;
    pdui_qr_encode(&qr, "https://play.date");
    pdui_menu_bind_checkmark(&binding, "pin headers", &pin_headers);
}

static void input(Demo* d) {
    static PduiCrankTicks crank;
    int previous = selected;
    int last = flat_row(SECTIONS, 0) - 1;
    selected += d->steps + pdui_crank_ticks(&crank, d->crank, DEMO_CRANK_TICKS);
    selected = (selected < 0) ? 0 : (selected > last) ? last : selected;
    moved = (selected != previous);
}

static PduiWidget* build_section_header(PduiArena* a, int section, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    return pdui_colored_box(a, kColorBlack,
        pdui_padding(a, pdui_edge_insets_symmetric(4.0f, 0.0f),
            pdui_draw_mode(a, kDrawModeFillWhite, pdui_text(a, section_names[section], d->font))));
}

static PduiWidget* build_section_item(PduiArena* a, int section, int index, void* userdata) {
    const Demo* d = (const Demo*)userdata;
    PduiWidget* row = pdui_padding(a, pdui_edge_insets_symmetric(4.0f, 0.0f),
        pdui_text(a, index % 2 ? "odd row" : "even row", d->font));
    return (flat_row(section, index) == selected) ? pdui_invert_box(a, row) : row;
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    static PDListScore rows[] = { { 1, 9001, "ada" }, { 2, 420, "you" }, { 3, 7, "zed" } };
    static PDScoresList scores = { .count = 3, .scores = rows };

    sections = pdui_section_view(a,
        (PduiSectionViewStyle){
            .item_extent = 18.0f,
            .header_extent = 18.0f,
            .main_spacing = 1.0f,
            .pin_headers = pin_headers,
        },
        section_counts, SECTIONS, scroll, build_section_header, build_section_item, d);

    PduiWidget* status_row = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PDUI_CHILDREN(pdui_text(a, d->title, NULL), pdui_spacer(a, 1), pdui_wifi(a),
            pdui_battery(a), pdui_clock(a, NULL)));
    PduiWidget* side = pdui_column(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 4.0f,
        },
        PDUI_CHILDREN(pdui_expanded(a, 1, pdui_center(a, pdui_qr_code(a, &qr))),
            pdui_leaderboard(a, &scores, "you", d->time, NULL)));
    PduiWidget* body = pdui_column(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 5.0f,
        },
        PDUI_CHILDREN(status_row,
            pdui_expanded(a, 1,
                pdui_row(a,
                    (PduiFlexStyle){
                        .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                        .spacing = 10.0f,
                    },
                    PDUI_CHILDREN(pdui_expanded(a, 1, side), pdui_expanded(a, 1, sections))))));
    PduiWidget* prompt = d->pd->system->isCrankDocked()
        ? pdui_positioned(a, PDUI_UNSET, PDUI_UNSET, 0.0f, 0.0f,
              pdui_crank_indicator(a, "Use the crank!", d->time))
        : NULL;
    return pdui_default_text_style(a, d->font,
        pdui_stack(
            a, PDUI_ALIGNMENT_TOP_LEFT, PDUI_CHILDREN(pdui_positioned_fill(a, body), prompt)));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)d;
    (void)root;
    if (!moved)
        return;
    moved = 0;
    int section = 0;
    int row = selected;
    while (row >= section_counts[section])
        row -= section_counts[section++];
    scroll = pdui_section_view_reveal_offset(sections, section, row);
}

const DemoPage page_system
    = { .init = init, .input = input, .build = build, .after_layout = after_layout };
