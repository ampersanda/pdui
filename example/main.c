// pui demo: the widget tree is rebuilt from scratch every frame, Flutter
// style.
//
// Controls:
//   left/right  switch page (IndexedStack); on pages 4 and 6 they move
//               focus spatially, and walking off an edge with no button
//               that way changes page; page 5: left/right switch page;
//               page 7: step the focused option (keyboard up: move keys);
//               pages 8-10: left/right switch page
//   up/down     move list selection (page 1) — the list auto-scrolls;
//               pages 4/6: move focus spatially (pui_focus_move);
//               page 7: move focus down the form (keyboard up: move keys);
//               page 8: scroll the SingleChildScrollView;
//               page 10: move the section selection
//   crank       page 1: advance the selection (detented); page 2: scroll
//               grid; page 4: drive the slider; page 5: spin the cube;
//               page 6: scroll the builder grid; page 7: step the focused
//               option (detented); page 8: scroll; page 9: scroll the
//               tilemap; page 10: move the section selection (detented)
//   A           press the focused button (page 6: switch tab; page 7: open
//               the keyboard / type the highlighted key; page 8: toggle the
//               AnimatedBox target)
//   B           toggle the overlay dialog (page 7, keyboard up: backspace)

#include <stdio.h>

#include "netimg.h"
#include "p3d.h"
#include "pd_api.h"
#include "pui.h"

#define ARENA_CAPACITY ((size_t)96 * 1024)
#define LIST_ITEMS 12
#define CRANK_TICKS 12 // list-item steps per crank revolution

static uint8_t arena_buffer[ARENA_CAPACITY];
static PuiArena arena;
static LCDFont* font;
static LCDBitmap* icon;

static int page; // IndexedStack index
static PuiScrollSim lsim; // page 1 list scroll (eased reveal via scroll_to)
static int selected; // page 1 list selection
static float gscroll; // page 2 grid offset
static char status[32] = "press A on an item";
static char counter_label[32] = "A: 0 presses";
static char builder_label[32];
static int presses;

static LCDBitmap* panel; // 9-patch source
static float ticks; // frame counter (marquee + pager animation)
static float bscroll; // page 3 builder-list offset
static float pager_pos; // page 3 mini PageView position
static int focus_idx; // page 3 focus traversal index
static int focus_count = 1; // buttons reachable last frame
static int chk; // checkbox state
static int radio_sel; // radio group state
static int dialog_open; // overlay state

static PuiRepaintCache rb_cache; // page 2 RepaintBoundary cache (persists)
static char cached_label[40]; // rewritten every frame; only painted on bump

static float cube_yaw; // page 5 cube rotation (crank + auto-drift)
static float cube_pitch;

static int tab_active; // page 6 TabBar selection
static int focus6; // page 6 spatial focus index

static int p7_focus; // page 7 (input) focus: 0 theme, 1 speed, 2 name field
static int opt_theme; // option_selector demo state
static int opt_speed;
static PuiTextFieldState name_field; // TextField (Button + modal keyboard)
static char kb_text[16];
static float tscroll; // page 6 builder-grid offset
static LCDBitmap* snap; // render_to_bitmap result, made once at init
static PuiAnim shake_anim; // offset_box shake on the fx tab
static float shake_dx;
static NetImage netimg; // fx tab Image.network demo (zero-init = idle)
static char net_label[44];
static PlaydateAPI* g_pd; // for callbacks that only get userdata

static float slider_val = 0.5f; // page 4 slider (crank-driven)
static float prog_val; // page 4 progress bar (PuiAnim loop)
static char slider_label[8];
static int vis_on = 1; // page 4 Visibility row
static int focus4; // page 4 spatial focus index (pui_focus_move)
static char p4_status[32] = "d-pad moves focus";

static float sv_scroll; // page 8 SingleChildScrollView offset
static PuiAnimatedBoxState abox; // page 8 AnimatedBox eased extents
static int abox_big; // A toggles the AnimatedBox target size
static float spin; // page 8 Transform angle (degrees)

static LCDBitmap* arrow; // page 9: asymmetric, so flips are visible
static LCDBitmap* brick; // page 9 tiled background
static LCDBitmap* fade_mask; // page 9 stencil
static LCDBitmapTable* pulse_table; // page 9 AnimatedImage frames
static LCDTileMap* tilemap; // page 9
static float map_scroll;

#define SECTIONS 3
static const char* const section_names[SECTIONS] = { "Fruit", "Tools", "Places" };
static const int section_counts[SECTIONS] = { 5, 8, 6 };
static int sec_selected; // page 10: flat row index across sections
static float sec_scroll;
static PuiQrCode qr; // encoded once at init
static PuiMenuBinding pin_binding; // system menu: "pin" checkmark
static int pin_headers = 1;

static PDSynth* bump_synth; // short tick when a scroll hits its limit
static int bump_cooldown; // frames until the next tick may play

// Plays a soft square-wave tick, rate-limited so held overscroll ticks
// rhythmically instead of buzzing every frame.
static void play_bump(PlaydateAPI* pd) {
    if (bump_cooldown > 0 || bump_synth == NULL)
        return;
    pd->sound->synth->playNote(bump_synth, 180.0f, 0.35f, 0.03f, 0);
    bump_cooldown = 6;
}

// Clamps `value` to [0, max]; when the clamp actually clips an over-the-edge
// value AND the input was pushing that way, plays the boundary tick.
static float clamp_scroll(PlaydateAPI* pd, float value, float max, float delta) {
    if (value < 0.0f) {
        if (delta < -0.5f)
            play_bump(pd);
        return 0.0f;
    }
    if (value > max) {
        if (delta > 0.5f)
            play_bump(pd);
        return max;
    }
    return value;
}

static LCDPattern scrim_pattern = {
    0xAA,
    0x55,
    0xAA,
    0x55,
    0xAA,
    0x55,
    0xAA,
    0x55, // 50% checker
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF,
    0xFF, // opaque mask
};

static void item_pressed(void* userdata) {
    snprintf(status, sizeof(status), "pressed item %02d", (int)(uintptr_t)userdata + 1);
}

static void counter_pressed(void* userdata) {
    (void)userdata;
    presses++;
    snprintf(counter_label, sizeof(counter_label), "A: %d presses", presses);
}

// LayoutBuilder callback: shows the constraints it was given.
static PuiWidget* build_constraints_label(PuiArena* a, PuiConstraints c, void* userdata) {
    (void)userdata;
    snprintf(builder_label, sizeof(builder_label), "LayoutBuilder: max w %d", (int)c.max_width);
    return pui_text(a, builder_label, NULL); // NULL font -> DefaultTextStyle
}

static void chk_toggled(void* userdata) {
    (void)userdata;
    chk = !chk;
}

static void radio_selected(void* userdata) {
    radio_sel = (int)(uintptr_t)userdata;
}

static void dialog_ok(void* userdata) {
    (void)userdata;
    dialog_open = 0;
}

static void p4_pressed(void* userdata) {
    snprintf(p4_status, sizeof(p4_status), "pressed %s", (const char*)userdata);
}

static void p4_vis_toggled(void* userdata) {
    (void)userdata;
    vis_on = !vis_on;
}

static void tab_selected(int index, void* userdata) {
    (void)userdata;
    tab_active = index;
}

static void shake_pressed(void* userdata) {
    (void)userdata;
    pui_anim_start(&shake_anim, 0.4f);
}

static void fetch_pressed(void* userdata) {
    (void)userdata;
    netimg_fetch(&netimg, g_pd, "localhost", 8383, "/netimg.p1b");
}

// pui_grid_view_builder cell: numbered bordered box, built on demand.
static PuiWidget* build_grid_cell(PuiArena* a, int index, void* userdata) {
    (void)userdata;
    char* label = pui_arena_alloc(a, 12);
    if (label == NULL)
        return NULL;
    snprintf(label, 12, "%d", index + 1);
    return pui_decorated_box(a,
        (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack, .corner_radius = 2.0f },
        pui_center(a, pui_text(a, label, font)));
}

// pui_list_view_builder item: label built into the frame arena.
static PuiWidget* build_list_item(PuiArena* a, int index, void* userdata) {
    (void)userdata;
    char* label = pui_arena_alloc(a, 16);
    if (label == NULL)
        return NULL;
    snprintf(label, 16, "row %03d", index + 1);
    return pui_padding(a, (PuiEdgeInsets){ .left = 4.0f, .top = 1.0f }, pui_text(a, label, font));
}

static PuiWidget* build_page_list(PlaydateAPI* pd, PuiWidget** list_out) {
    // Flex factors: 1-share Expanded, fixed 60px, loose Flexible, 2-share.
    PuiWidget* flex_row = pui_sized_box(&arena, PUI_UNSET, 22.0f,
        pui_row(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(pui_expanded(&arena, 1, pui_colored_box(&arena, kColorBlack, NULL)),
                pui_sized_box(&arena, 60.0f, PUI_UNSET, pui_colored_box(&arena, kColorBlack, NULL)),
                pui_flexible(&arena, 1,
                    pui_sized_box(
                        &arena, 30.0f, PUI_UNSET, pui_colored_box(&arena, kColorBlack, NULL))),
                pui_expanded(&arena, 2, pui_colored_box(&arena, kColorBlack, NULL)))));

    // Stack: Positioned-fill base, centered white box, pinned corner marker.
    PuiWidget* stack_bar = pui_sized_box(&arena, PUI_UNSET, 28.0f,
        pui_stack(&arena, PUI_ALIGNMENT_CENTER,
            PUI_CHILDREN(pui_positioned_fill(&arena,
                             pui_decorated_box(&arena,
                                 (PuiDecoration){ .has_fill = 1, .fill = kColorBlack }, NULL)),
                pui_sized_box(&arena, 16.0f, 16.0f, pui_colored_box(&arena, kColorWhite, NULL)),
                pui_positioned(&arena, PUI_UNSET, 3.0f, 3.0f, PUI_UNSET,
                    pui_sized_box(
                        &arena, 6.0f, 6.0f, pui_colored_box(&arena, kColorWhite, NULL))))));

    // ConstrainedBox pins the bar height; FSB fills half of it, inset by
    // Padding.
    PuiWidget* fraction_bar
        = pui_constrained_box(&arena, pui_constraints(0.0f, PUI_INFINITY, 10.0f, 10.0f),
            pui_colored_box(&arena, kColorBlack,
                pui_fractionally_sized_box(&arena, 0.5f, 1.0f,
                    pui_padding_all(&arena, 2.0f, pui_colored_box(&arena, kColorWhite, NULL)))));

    PuiWidget* chips[8];
    for (int i = 0; i < 8; i++)
        chips[i] = pui_sized_box(&arena, 40.0f, 8.0f, pui_colored_box(&arena, kColorBlack, NULL));

    static const char* labels[LIST_ITEMS] = {
        "item 01",
        "item 02",
        "item 03",
        "item 04",
        "item 05",
        "item 06",
        "item 07",
        "item 08",
        "item 09",
        "item 10",
        "item 11",
        "item 12",
    };
    PuiWidget* items[3 + LIST_ITEMS];
    items[0] = fraction_bar;
    items[1] = pui_wrap(&arena, 4.0f, 4.0f, chips, 8);
    items[2] = pui_center(&arena, pui_text(&arena, status, font));
    for (int i = 0; i < LIST_ITEMS; i++)
        items[3 + i] = pui_button(&arena, selected == i, item_pressed, (void*)(uintptr_t)i,
            pui_padding_all(&arena, 4.0f, pui_text(&arena, labels[i], font)));

    PuiWidget* list = pui_list_view(
        &arena, (PuiListViewStyle){ .spacing = 5.0f }, lsim.offset, items, 3 + LIST_ITEMS);
    *list_out = list;

    (void)pd;
    return pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "pui 1/10 - core widgets", font), flex_row, stack_bar,
            pui_expanded(&arena, 1, list)));
}

static PuiWidget* build_page_extras(PuiWidget** grid_out) {
    // GridView cells: bordered boxes with centered labels.
    static const char* cell_labels[9] = { "a", "b", "c", "d", "e", "f", "g", "h", "i" };
    PuiWidget* cells[9];
    for (int i = 0; i < 9; i++)
        cells[i] = pui_decorated_box(&arena,
            (PuiDecoration){
                .border_width = 1.0f,
                .border_color = kColorBlack,
                .corner_radius = 3.0f,
            },
            pui_center(&arena, pui_text(&arena, cell_labels[i], NULL)));

    PuiWidget* grid = pui_grid_view(&arena,
        (PuiGridViewStyle){
            .cross_count = 3,
            .main_spacing = 5.0f,
            .cross_spacing = 5.0f,
            .aspect_ratio = 2.6f,
        },
        gscroll, cells, 9);
    *grid_out = grid;

    // The whole page inherits `font` via DefaultTextStyle (all pui_text
    // below pass NULL).
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(pui_row(&arena,
                             (PuiFlexStyle){
                                 .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                             },
                             PUI_CHILDREN(pui_image(&arena, icon),
                                 pui_padding(&arena, (PuiEdgeInsets){ .left = 6.0f },
                                     pui_text(&arena, "pui 2/10 - extras", NULL)),
                                 pui_spacer(&arena, 1), pui_text(&arena, "v0.1", NULL))),
                pui_layout_builder(&arena, build_constraints_label, NULL),
                // RepaintBoundary proof: cached_label is rewritten every
                // frame, but version only advances once per second, so the
                // blitted text freezes between bumps while drawFPS animates.
                pui_repaint_boundary(&arena, &rb_cache, (int)ticks / 50,
                    pui_decorated_box(&arena,
                        (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
                        pui_padding_all(&arena, 3.0f, pui_text(&arena, cached_label, NULL)))),
                pui_aspect_ratio(&arena, 24.0f,
                    pui_decorated_box(&arena, (PuiDecoration){ .has_fill = 1, .fill = kColorBlack },
                        pui_center(&arena,
                            pui_fractionally_sized_box(
                                &arena, 0.25f, 0.5f, pui_colored_box(&arena, kColorWhite, NULL))))),
                pui_center(&arena,
                    pui_button(&arena, 1, counter_pressed, NULL,
                        pui_padding_all(&arena, 4.0f, pui_text(&arena, counter_label, NULL)))),
                pui_expanded(&arena, 1, pui_clip_rect(&arena, grid)))));
}

static PuiWidget* build_page_new(PuiWidget** builder_list_out) {
    // NinePatch panel around a wrapped Paragraph.
    PuiWidget* np = pui_nine_patch(&arena, panel, pui_edge_insets_all(5.0f),
        pui_paragraph(
            &arena, "Paragraph wraps greedily across lines inside a NinePatch panel.", NULL));

    PuiWidget* controls = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_checkbox(&arena, chk, 0, chk_toggled, NULL, pui_text(&arena, "chk", NULL)),
            pui_radio(&arena, radio_sel == 0, 0, radio_selected, (void*)(uintptr_t)0,
                pui_text(&arena, "r1", NULL)),
            pui_radio(&arena, radio_sel == 1, 0, radio_selected, (void*)(uintptr_t)1,
                pui_text(&arena, "r2", NULL))));

    // Mini auto-sliding PageView of three dithered cells.
    PuiWidget* cells[3];
    for (int i = 0; i < 3; i++)
        cells[i] = pui_dither_box(&arena, 0.25f * (float)(i + 1), NULL);
    PuiWidget* pager
        = pui_sized_box(&arena, PUI_UNSET, 18.0f, pui_page_view(&arena, pager_pos, cells, 3));

    PuiWidget* blist = pui_list_view_builder(
        &arena, (PuiListViewStyle){ .spacing = 2.0f }, 16.0f, 200, bscroll, build_list_item, NULL);
    *builder_list_out = blist;

    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_marquee(&arena,
                             "pui 3/10 - builder list, nine-patch, toggles, pager, marquee, dither "
                             "- B opens the dialog",
                             NULL, ticks * 1.2f),
                np, controls, pager, pui_expanded(&arena, 1, blist))));
}

// Spatial-focus target: a labeled button; focus is stamped by
// pui_focus_apply, moved geometrically by pui_focus_move after layout.
static PuiWidget* p4_button(const char* label) {
    return pui_button(&arena, 0, p4_pressed, (void*)(uintptr_t)label,
        pui_padding_all(&arena, 4.0f, pui_text(&arena, label, NULL)));
}

static PuiWidget* build_page_controls(void) {
    // Slider follows the crank; the ProgressBar loops on a PuiAnim ease.
    PuiWidget* slider_row = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "crank", NULL),
            pui_expanded(&arena, 1, pui_slider(&arena, slider_val, 1)),
            pui_text(&arena, slider_label, NULL)));

    PuiWidget* progress_row = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "anim", NULL),
            pui_expanded(&arena, 1, pui_progress_bar(&arena, prog_val))));

    // FittedBox: the same 16x16 icon in a 44x18 box — contain / cover /
    // fill — after a VerticalDivider (the SizedBox bounds its height).
    static const PuiBoxFit fit_modes[3] = { PUI_FIT_CONTAIN, PUI_FIT_COVER, PUI_FIT_FILL };
    PuiWidget* fits[3];
    for (int i = 0; i < 3; i++)
        fits[i] = pui_decorated_box(&arena,
            (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pui_sized_box(&arena, 44.0f, 18.0f,
                pui_fitted_box(&arena, fit_modes[i], pui_image(&arena, icon))));
    PuiWidget* fit_row = pui_sized_box(&arena, PUI_UNSET, 20.0f,
        pui_row(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                .spacing = 6.0f,
            },
            PUI_CHILDREN(pui_text(&arena, "fit", NULL), pui_vertical_divider(&arena, 1.0f), fits[0],
                fits[1], fits[2])));

    // InvertBox: the selection highlight cycles across the cells by itself.
    int hot = ((int)ticks / 40) % 3;
    static const char* cell[3] = { "inv a", "inv b", "inv c" };
    PuiWidget* invs[3];
    for (int i = 0; i < 3; i++) {
        PuiWidget* c = pui_padding_all(&arena, 3.0f, pui_text(&arena, cell[i], NULL));
        invs[i] = (i == hot) ? pui_invert_box(&arena, c) : c;
    }
    PuiWidget* invert_row = pui_row(
        &arena, (PuiFlexStyle){ .spacing = 4.0f }, PUI_CHILDREN(invs[0], invs[1], invs[2]));

    // Spatial focus targets; "hide" collapses the Visibility row's paint
    // while maintain_size keeps its slot.
    PuiWidget* row1 = pui_row(&arena, (PuiFlexStyle){ .spacing = 8.0f },
        PUI_CHILDREN(p4_button("alpha"), p4_button("beta"), p4_button("gamma")));
    PuiWidget* row2 = pui_row(&arena, (PuiFlexStyle){ .spacing = 8.0f },
        PUI_CHILDREN(
            pui_button(&arena, 0, p4_vis_toggled, NULL,
                pui_padding_all(&arena, 4.0f, pui_text(&arena, vis_on ? "hide" : "show", NULL))),
            p4_button("delta")));

    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 3.0f,
            },
            PUI_CHILDREN(pui_text(&arena, "pui 4/10 - controls & focus", NULL), slider_row,
                progress_row, pui_divider(&arena, 1.0f), fit_row, invert_row,
                pui_visibility(
                    &arena, vis_on, 1, pui_text(&arena, "Visibility: hidden keeps this gap", NULL)),
                pui_divider(&arena, 1.0f), row1, row2,
                pui_center(&arena, pui_text(&arena, p4_status, NULL)))));
}

// ---------------------------------------------------------------------------
// Page 5: CustomPaint 3D — a p3d (mini three.js) scene inside the widget
// tree: a crank-driven hero mesh orbited by a shaded cube and a wireframe
// icosahedron, depth-sorted across all three.
// ---------------------------------------------------------------------------

// Geometry: faces wound so cross(v1-v0, v2-v0) points outward (see p3d.h).
static const float cube_v[8][3] = {
    { -1.0f, -1.0f, -1.0f },
    { 1.0f, -1.0f, -1.0f },
    { 1.0f, 1.0f, -1.0f },
    { -1.0f, 1.0f, -1.0f },
    { -1.0f, -1.0f, 1.0f },
    { 1.0f, -1.0f, 1.0f },
    { 1.0f, 1.0f, 1.0f },
    { -1.0f, 1.0f, 1.0f },
};
static const int cube_f[6][4] = {
    { 3, 2, 1, 0 }, // -z
    { 6, 7, 4, 5 }, // +z
    { 7, 3, 0, 4 }, // -x
    { 2, 6, 5, 1 }, // +x
    { 0, 1, 5, 4 }, // -y
    { 7, 6, 2, 3 }, // +y
};

#define ICO_P 1.618034f // golden ratio
static const float ico_v[12][3] = {
    { -1.0f, ICO_P, 0.0f },
    { 1.0f, ICO_P, 0.0f },
    { -1.0f, -ICO_P, 0.0f },
    { 1.0f, -ICO_P, 0.0f },
    { 0.0f, -1.0f, ICO_P },
    { 0.0f, 1.0f, ICO_P },
    { 0.0f, -1.0f, -ICO_P },
    { 0.0f, 1.0f, -ICO_P },
    { ICO_P, 0.0f, -1.0f },
    { ICO_P, 0.0f, 1.0f },
    { -ICO_P, 0.0f, -1.0f },
    { -ICO_P, 0.0f, 1.0f },
};
static const int ico_f[20][4] = {
    { 0, 11, 5, -1 },
    { 0, 5, 1, -1 },
    { 0, 1, 7, -1 },
    { 0, 7, 10, -1 },
    { 0, 10, 11, -1 },
    { 1, 5, 9, -1 },
    { 5, 11, 4, -1 },
    { 11, 10, 2, -1 },
    { 10, 7, 6, -1 },
    { 7, 1, 8, -1 },
    { 3, 9, 4, -1 },
    { 3, 4, 2, -1 },
    { 3, 2, 6, -1 },
    { 3, 6, 8, -1 },
    { 3, 8, 9, -1 },
    { 4, 9, 5, -1 },
    { 2, 4, 11, -1 },
    { 6, 2, 10, -1 },
    { 8, 6, 7, -1 },
    { 9, 8, 1, -1 },
};

#define TOR_MAJ 10
#define TOR_MIN 6
static float tor_v[TOR_MAJ * TOR_MIN][3];
static int tor_f[TOR_MAJ * TOR_MIN][4];

static const P3dGeometry geo_cube = { cube_v, 8, cube_f, 6 };
static const P3dGeometry geo_ico = { ico_v, 12, ico_f, 20 };
static P3dGeometry geo_torus = { NULL, 0, NULL, 0 }; // filled at init

// The hero mesh the A button cycles through: geometry + a per-model scale
// that normalizes their differing radii.
static const struct {
    const P3dGeometry* geo;
    float scale;
    const char* name;
} hero_models[3] = {
    { &geo_cube, 1.0f, "cube" },
    { &geo_ico, 0.9f, "icosahedron" },
    { &geo_torus, 1.1f, "torus" },
};
static int hero_idx = 2; // start on the showpiece torus
static int hero_wire; // up/down toggles the hero's material
static char hero_label[48];

static void scene_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    (void)userdata;
    float t = ticks * 0.02f;
    P3dMesh meshes[3] = {
        // Hero at the origin, crank-driven.
        {
            .geometry = hero_models[hero_idx].geo,
            .material = hero_wire ? P3D_WIREFRAME : P3D_SHADED,
            .rotation = { cube_pitch, cube_yaw, 0.0f },
            .scale = hero_models[hero_idx].scale,
        },
        // Shaded satellite cube on a tilted orbit.
        {
            .geometry = &geo_cube,
            .material = P3D_SHADED,
            .rotation = { t * 1.7f, t * 2.3f, 0.0f },
            .scale = 0.35f,
            .position = { cosf(t) * 2.4f, sinf(t * 0.7f) * 0.9f, sinf(t) * 2.4f },
        },
        // Wireframe satellite icosahedron on the opposite orbit.
        {
            .geometry = &geo_ico,
            .material = P3D_WIREFRAME,
            .rotation = { -t * 2.0f, t * 1.3f, 0.0f },
            .scale = 0.3f,
            .position = { -cosf(t) * 2.4f, -sinf(t * 0.7f) * 0.9f, -sinf(t) * 2.4f },
        },
    };
    P3dScene scene = { meshes, 3, { 0.40f, -0.60f, -0.69f } };
    P3dCamera camera = { .distance = 5.5f, .zoom = 2.4f };
    p3d_render(&scene, &camera, pd, b);
}

static PuiWidget* build_page_cube(void) {
    snprintf(hero_label, sizeof(hero_label), "%s%s - A model, up wire", hero_models[hero_idx].name,
        hero_wire ? " (wire)" : "");
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 4.0f,
            },
            PUI_CHILDREN(pui_text(&arena, "pui 5/10 - CustomPaint 3D (p3d)", NULL),
                pui_expanded(&arena, 1, pui_custom_paint(&arena, scene_paint, NULL)),
                pui_center(&arena, pui_text(&arena, hero_label, NULL)))));
}

// ---------------------------------------------------------------------------
// Page 6: TabBar + builder grid, ellipsis text, OffsetBox, render_to_bitmap.
// ---------------------------------------------------------------------------

static PuiWidget* build_tab_grid(PuiWidget** grid_out) {
    PuiWidget* g = pui_grid_view_builder(&arena,
        (PuiGridViewStyle){
            .cross_count = 4,
            .main_spacing = 4.0f,
            .cross_spacing = 4.0f,
            .aspect_ratio = 2.4f,
        },
        400, tscroll, build_grid_cell, NULL);
    *grid_out = g;
    return g;
}

static PuiWidget* build_tab_list(void) {
    // The same long string clipped (plain text) vs. truncated (ellipsis) at
    // two widths.
    static const char* long_str = "The quick brown fox jumps over the lazy dog";
    PuiWidget* boxed[3];
    static const float widths[3] = { 130.0f, 200.0f, PUI_UNSET };
    for (int i = 0; i < 3; i++)
        boxed[i] = pui_decorated_box(&arena,
            (PuiDecoration){ .border_width = 1.0f, .border_color = kColorBlack },
            pui_sized_box(&arena, widths[i], PUI_UNSET,
                pui_padding_all(&arena, 2.0f, pui_text_ellipsis(&arena, long_str, NULL))));
    return pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "pui_text_ellipsis at 130 / 200 / full:", NULL), boxed[0],
            boxed[1], boxed[2]));
}

static PuiWidget* build_tab_fx(void) {
    // OffsetBox: the button's painting shakes while its layout slot (and
    // focus geometry) stays put.
    PuiWidget* shaker = pui_offset_box(&arena, shake_dx, 0.0f,
        pui_button(&arena, 0, shake_pressed, NULL,
            pui_padding_all(&arena, 4.0f, pui_text(&arena, "shake (OffsetBox)", NULL))));

    // Image.network idiom: caller-owned NetImage state decides what to show.
    PuiWidget* net_row;
    if (netimg.bitmap != NULL) {
        net_row = pui_image(&arena, netimg.bitmap);
    } else {
        switch (netimg.state) {
        case NETIMG_ASKING:
            snprintf(net_label, sizeof(net_label), "waiting for permission...");
            break;
        case NETIMG_LOADING:
            snprintf(
                net_label, sizeof(net_label), "loading %d/%d bytes", netimg.read, netimg.total);
            break;
        case NETIMG_ERROR:
            snprintf(net_label, sizeof(net_label), "error %d (http %d)", (int)netimg.err,
                netimg.http_status);
            break;
        default:
            snprintf(net_label, sizeof(net_label), "(no image fetched)");
            break;
        }
        net_row = pui_text(&arena, net_label, NULL);
    }
    PuiWidget* fetch = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 6.0f,
        },
        PUI_CHILDREN(pui_button(&arena, 0, fetch_pressed, NULL,
                         pui_padding_all(&arena, 4.0f, pui_text(&arena, "fetch", NULL))),
            pui_text(&arena, "netimg (Image.network):", NULL)));

    return pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
            .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(shaker, pui_text(&arena, "pui_render_to_bitmap (made once at init):", NULL),
            pui_image(&arena, snap), fetch, net_row));
}

static PuiWidget* build_page_tabs(PuiWidget** grid_out) {
    static const char* tab_labels[3] = { "grid", "list", "fx" };
    *grid_out = NULL;
    PuiWidget* content = (tab_active == 0) ? build_tab_grid(grid_out)
        : (tab_active == 1)                ? build_tab_list()
                                           : build_tab_fx();
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(
                pui_row(&arena,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
                    },
                    PUI_CHILDREN(pui_tab_bar(&arena, tab_labels, 3, tab_active, tab_selected, NULL),
                        pui_spacer(&arena, 1), pui_text(&arena, "pui 6/10", NULL))),
                pui_expanded(&arena, 1, content))));
}

// --- page 7: OptionSelector + Switch-style Keyboard -------------------------

static const char* const theme_opts[] = { "light", "dark", "dither" };
#define THEME_COUNT 3
static const char* const speed_opts[] = { "slow", "normal", "fast", "turbo" };
#define SPEED_COUNT 4

// Settings row: fixed-width caption, selector filling the rest.
static PuiWidget* build_option_row(const char* caption, const char* value, int focused) {
    return pui_row(&arena,
        (PuiFlexStyle){ .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER },
        PUI_CHILDREN(pui_sized_box(&arena, 70.0f, PUI_UNSET, pui_text(&arena, caption, NULL)),
            pui_expanded(&arena, 1, pui_option_selector(&arena, value, focused, NULL))));
}

static PuiWidget* build_page_input(void) {
    PuiWidget* title = pui_row(&arena, (PuiFlexStyle){ 0 },
        PUI_CHILDREN(pui_text(&arena, "OptionSelector + TextField", NULL), pui_spacer(&arena, 1),
            pui_text(&arena, "pui 7/10", NULL)));
    // Settings-row TextField: caption + the field filling the rest. Pressing
    // it sets name_field.editing; pui_text_field_handle in update() then owns
    // all input until ok submits.
    PuiWidget* name_row
        = pui_row(&arena, (PuiFlexStyle){ .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER },
            PUI_CHILDREN(pui_sized_box(&arena, 70.0f, PUI_UNSET, pui_text(&arena, "name", NULL)),
                pui_expanded(&arena, 1,
                    pui_text_field(&arena, &name_field, "tap to type", p7_focus == 2, NULL))));
    if (name_field.editing) {
        // While typing, only the field being edited stays above the panel —
        // the keyboard slides over the rest of the form, Switch style.
        return pui_default_text_style(&arena, font,
            pui_stack(&arena, PUI_ALIGNMENT_TOP_LEFT,
                PUI_CHILDREN(pui_positioned_fill(&arena,
                                 pui_column(&arena,
                                     (PuiFlexStyle){
                                         .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                                         .spacing = 7.0f,
                                     },
                                     PUI_CHILDREN(title, name_row))),
                    pui_positioned(&arena, 0.0f, PUI_UNSET, 0.0f, 0.0f,
                        pui_text_field_keyboard(&arena, &name_field, font)))));
    }
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 7.0f,
            },
            PUI_CHILDREN(title, build_option_row("theme", theme_opts[opt_theme], p7_focus == 0),
                build_option_row("speed", speed_opts[opt_speed], p7_focus == 1), name_row,
                pui_text(&arena, "up/down focus   left/right change   A edit name", NULL))));
}

// --- page 8: SingleChildScrollView + Transform + AnimatedBox ----------------

static PuiWidget* build_page_motion(PuiWidget** sv_out) {
    // Transform: the icon spins and breathes inside a fixed layout slot.
    float pulse = 0.8f + 0.3f * sinf(ticks * 0.05f);
    PuiWidget* spin_row = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "Transform:", NULL),
            pui_sized_box(&arena, 26.0f, 26.0f,
                pui_center(
                    &arena, pui_transform(&arena, spin, pulse, pulse, pui_image(&arena, icon)))),
            pui_transform(&arena, -spin * 0.5f, 1.0f, 1.0f, pui_text(&arena, "tilt", NULL))));

    // AnimatedBox: A flips the target; the panel eases there by itself.
    PuiWidget* anim_panel = pui_animated_box(&arena, &abox, abox_big ? 220.0f : 60.0f,
        abox_big ? 34.0f : 14.0f, 0.02f,
        pui_decorated_box(&arena,
            (PuiDecoration){
                .has_fill = 1,
                .fill = kColorBlack,
                .corner_radius = 4.0f,
            },
            NULL));

    // Enough mixed content to overflow the viewport: the whole Column
    // scrolls as one (crank / up-down), no ListView item model needed.
    PuiWidget* body = pui_padding(&arena, (PuiEdgeInsets){ .right = 8.0f },
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
                .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
                .spacing = 7.0f,
            },
            PUI_CHILDREN(
                pui_paragraph(&arena,
                    "SingleChildScrollView: this whole column is one child on an unbounded "
                    "main axis - crank or up/down scrolls it.",
                    NULL),
                spin_row, pui_text(&arena, "AnimatedBox (A toggles the target):", NULL), anim_panel,
                pui_divider(&arena, 1.0f),
                pui_dither_box(&arena, 0.25f, pui_sized_box(&arena, PUI_UNSET, 18.0f, NULL)),
                pui_dither_box(&arena, 0.5f, pui_sized_box(&arena, PUI_UNSET, 18.0f, NULL)),
                pui_dither_box(&arena, 0.75f, pui_sized_box(&arena, PUI_UNSET, 18.0f, NULL)),
                pui_paragraph(&arena,
                    "The scrollbar is the same auto bar the ListView draws; "
                    "pui_scroll_view_max_scroll clamps the offset after layout.",
                    NULL),
                pui_text(&arena, "- end -", NULL))));

    PuiWidget* sv = pui_single_child_scroll_view(&arena, PUI_AXIS_VERTICAL, sv_scroll, body);
    *sv_out = sv;
    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_text(&arena, "pui 8/10 - scroll & motion", NULL),
                pui_expanded(&arena, 1, sv))));
}

// --- page 9: text styles + media --------------------------------------------

static PuiWidget* build_h_cell(PuiArena* a, int index, void* userdata) {
    (void)userdata;
    return pui_dither_box(a, (float)(index % 8) / 7.0f, NULL);
}

static PuiWidget* build_page_media(float time) {
    PuiWidget* centered
        = pui_paragraph_styled(&arena, "Centered, with two extra pixels between letters and lines.",
            NULL, (PuiTextStyle){ .align = kAlignTextCenter, .tracking = 2, .leading = 2 });

    PuiWidget* flips = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_image(&arena, arrow), pui_image_flipped(&arena, arrow, kBitmapFlippedX),
            pui_sized_box(&arena, 32.0f, 32.0f, pui_image_flipped(&arena, arrow, kBitmapFlippedXY)),
            pui_animated_image(&arena, pulse_table, time, 8.0f), pui_spinner(&arena, time),
            pui_visibility(
                &arena, pui_blink_on(time, 0.5f, 0.5f), 1, pui_text(&arena, "blink", NULL)),
            pui_stencil(&arena, fade_mask, 0,
                pui_colored_box(&arena, kColorBlack, pui_sized_box(&arena, 64.0f, 24.0f, NULL)))));

    PuiWidget* tiled = pui_tiled_image(&arena, brick,
        pui_center(&arena,
            pui_colored_box(&arena, kColorBlack,
                pui_padding_all(&arena, 4.0f,
                    pui_draw_mode(
                        &arena, kDrawModeFillWhite, pui_text(&arena, "draw mode", NULL))))));
    PuiWidget* boxes = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_expanded(&arena, 1, tiled),
            pui_expanded(&arena, 1, pui_tilemap(&arena, tilemap, map_scroll, 0.0f))));

    PuiWidget* hgrid = pui_grid_view_builder(&arena,
        (PuiGridViewStyle){
            .axis = PUI_AXIS_HORIZONTAL,
            .cross_count = 2,
            .main_spacing = 3.0f,
            .cross_spacing = 3.0f,
        },
        200, map_scroll, build_h_cell, NULL);

    return pui_default_text_style(&arena, font,
        pui_column(&arena,
            (PuiFlexStyle){
                .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PUI_CHILDREN(pui_text(&arena, "pui 9/10 - text styles & media", NULL), centered, flips,
                pui_sized_box(&arena, PUI_UNSET, 48.0f, boxes),
                pui_sized_box(&arena, PUI_UNSET, 46.0f, hgrid))));
}

// --- page 10: sections + system ---------------------------------------------

static int flat_row(int section, int index) {
    for (int s = 0; s < section; s++)
        index += section_counts[s];
    return index;
}

static PuiWidget* build_section_header(PuiArena* a, int section, void* userdata) {
    (void)userdata;
    return pui_colored_box(a, kColorBlack,
        pui_padding(a, pui_edge_insets_symmetric(4.0f, 0.0f),
            pui_draw_mode(a, kDrawModeFillWhite, pui_text(a, section_names[section], font))));
}

static PuiWidget* build_section_item(PuiArena* a, int section, int index, void* userdata) {
    (void)userdata;
    PuiWidget* row = pui_padding(a, pui_edge_insets_symmetric(4.0f, 0.0f),
        pui_text(a, index % 2 ? "odd row" : "even row", font));
    return (flat_row(section, index) == sec_selected) ? pui_invert_box(a, row) : row;
}

static PuiWidget* build_page_system(PlaydateAPI* pd, float time, PuiWidget** sections_out) {
    static PDListScore rows[] = { { 1, 9001, "ada" }, { 2, 420, "you" }, { 3, 7, "zed" } };
    static PDScoresList scores = { .count = 3, .scores = rows };

    PuiWidget* sections = pui_section_view(&arena,
        (PuiSectionViewStyle){
            .item_extent = 18.0f,
            .header_extent = 18.0f,
            .main_spacing = 1.0f,
            .pin_headers = pin_headers,
        },
        section_counts, SECTIONS, sec_scroll, build_section_header, build_section_item, NULL);
    *sections_out = sections;

    PuiWidget* status_row = pui_row(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PUI_CHILDREN(pui_text(&arena, "pui 10/10", NULL), pui_spacer(&arena, 1), pui_wifi(&arena),
            pui_battery(&arena), pui_clock(&arena, NULL)));
    PuiWidget* side = pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 4.0f,
        },
        PUI_CHILDREN(pui_expanded(&arena, 1, pui_center(&arena, pui_qr_code(&arena, &qr))),
            pui_leaderboard(&arena, &scores, "you", time, NULL)));
    PuiWidget* body = pui_column(&arena,
        (PuiFlexStyle){
            .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 5.0f,
        },
        PUI_CHILDREN(status_row,
            pui_expanded(&arena, 1,
                pui_row(&arena,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                        .spacing = 10.0f,
                    },
                    PUI_CHILDREN(
                        pui_expanded(&arena, 1, side), pui_expanded(&arena, 1, sections))))));
    PuiWidget* prompt = pd->system->isCrankDocked()
        ? pui_positioned(&arena, PUI_UNSET, PUI_UNSET, 0.0f, 0.0f,
              pui_crank_indicator(&arena, "Use the crank!", time))
        : NULL;
    return pui_default_text_style(&arena, font,
        pui_stack(&arena, PUI_ALIGNMENT_TOP_LEFT,
            PUI_CHILDREN(pui_positioned_fill(&arena, body), prompt)));
}

static PuiWidget* build_dialog(void) {
    if (!dialog_open)
        return NULL;
    return pui_sized_box(&arena, 240.0f, PUI_UNSET,
        pui_nine_patch(&arena, panel, pui_edge_insets_all(5.0f),
            pui_padding_all(&arena, 6.0f,
                pui_column(&arena,
                    (PuiFlexStyle){
                        .cross_axis_alignment = PUI_CROSS_AXIS_ALIGNMENT_START,
                        .main_axis_size = PUI_MAIN_AXIS_SIZE_MIN,
                        .spacing = 6.0f,
                    },
                    PUI_CHILDREN(
                        pui_paragraph(
                            &arena, "Overlay dialog: captures focus and presses while open.", font),
                        pui_button(&arena, 0, dialog_ok, NULL,
                            pui_padding_all(&arena, 4.0f, pui_text(&arena, "OK", font))))))));
}

static int update(void* userdata) {
    PlaydateAPI* pd = userdata;

    PDButtons current, pushed, released;
    pd->system->getButtonState(&current, &pushed, &released);

    ticks += 1.0f;
    if (bump_cooldown > 0)
        bump_cooldown--;
    float crank = pd->system->getCrankChange();
    // Written every frame, but the RepaintBoundary on page 2 only re-paints
    // it when (int)ticks/50 changes — so it visibly lags the live FPS.
    snprintf(cached_label, sizeof(cached_label), "RepaintBoundary cached t=%d", (int)ticks);

    // B toggles the dialog everywhere except while typing (keyboard uses B
    // as backspace, the Switch idiom).
    if ((pushed & kButtonB) && !(page == 6 && name_field.editing))
        dialog_open = !dialog_open;

    // Hold-to-repeat on up/down, like the Playdate keyboard. Feed the
    // repeaters current|pushed so a tap released between polls (its edge
    // only in `pushed`) still counts as one step.
    static PuiRepeat rep_up, rep_down;
    int up_steps = pui_repeat_step(&rep_up, ((current | pushed) & kButtonUp) != 0);
    int down_steps = pui_repeat_step(&rep_down, ((current | pushed) & kButtonDown) != 0);

    int selection_moved = 0;
    PDButtons nav4 = 0; // page 4 spatial-nav presses, applied after layout
    PDButtons nav6 = 0; // page 6 likewise
    if (!dialog_open) {
        int prev_page = page;
        if (page < 3) {
            if (pushed & kButtonRight)
                page++;
            if ((pushed & kButtonLeft) && page > 0)
                page--;
        }
        if (page == 0) {
            int prev = selected;
            // d-pad steps plus detented crank: every crank tick
            // advances the selection one item (Playdate-picker feel).
            static PuiCrankTicks list_crank;
            int step = down_steps - up_steps + pui_crank_ticks(&list_crank, crank, CRANK_TICKS);
            selected += step;
            if (selected < 0) {
                selected = 0;
                if (step < 0)
                    play_bump(pd); // hit the top edge
            }
            if (selected >= LIST_ITEMS) {
                selected = LIST_ITEMS - 1;
                if (step > 0)
                    play_bump(pd); // hit the bottom edge
            }
            selection_moved = (selected != prev);
            if (selection_moved)
                play_bump(pd); // soft click per item advance
        } else if (page == 1) {
            gscroll += crank;
        } else if (page == 2) {
            focus_idx = (focus_idx + focus_count + down_steps - up_steps) % focus_count;
            bscroll += crank;
        } else if (page == 4) {
            // 3D page: crank adds yaw on top of a slow auto-drift; A cycles
            // the hero model, up/down flips its material.
            cube_yaw += 0.010f + crank * 0.0174533f; // deg -> rad
            cube_pitch += 0.006f;
            if (pushed & kButtonA)
                hero_idx = (hero_idx + 1) % 3;
            if (pushed & (kButtonUp | kButtonDown))
                hero_wire = !hero_wire;
            if (pushed & kButtonLeft)
                page = 3;
            if (pushed & kButtonRight)
                page = 5;
        } else if (page == 5) {
            // Tabs page: spatial focus over the tabs (and the fx tab's
            // button); crank scrolls the builder grid.
            if (prev_page == 5)
                nav6 = pushed & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight);
            if (tab_active == 0)
                tscroll += crank;
        } else if (page == 6) {
            if (name_field.editing) {
                // The TextField owns all input while editing (held d-pad
                // repeats, A types, B deletes) — one call replaces the old
                // hand-rolled keyboard wiring.
                if (pui_text_field_handle(&name_field, current, pushed) == PUI_KEYBOARD_SUBMIT) {
                    // The closing A must not reach pui_dispatch_press below,
                    // or it would re-press the field and reopen us.
                    pushed &= ~kButtonA;
                }
            } else {
                // Vertical focus over the two selectors and the name button;
                // left/right (and a detented crank) step the focused
                // selector, left on the button leaves the page.
                if (pushed & kButtonUp)
                    p7_focus--;
                if (pushed & kButtonDown)
                    p7_focus++;
                p7_focus = (p7_focus < 0) ? 0 : (p7_focus > 2) ? 2 : p7_focus;
                static PuiCrankTicks opt_crank;
                int steps = pui_crank_ticks(&opt_crank, crank, CRANK_TICKS);
                if (p7_focus == 0) {
                    opt_theme = pui_option_selector_step(opt_theme, THEME_COUNT, pushed);
                    opt_theme = ((opt_theme + steps) % THEME_COUNT + THEME_COUNT) % THEME_COUNT;
                } else if (p7_focus == 1) {
                    opt_speed = pui_option_selector_step(opt_speed, SPEED_COUNT, pushed);
                    opt_speed = ((opt_speed + steps) % SPEED_COUNT + SPEED_COUNT) % SPEED_COUNT;
                } else if (pushed & kButtonLeft) {
                    page = 5;
                } else if (pushed & kButtonRight) {
                    page = 7;
                }
            }
        } else if (page == 7) {
            // Scroll & motion page: crank / up-down scroll the
            // SingleChildScrollView, A toggles the AnimatedBox target.
            spin += 1.5f;
            sv_scroll += crank + (float)(down_steps - up_steps) * 12.0f;
            if (pushed & kButtonA)
                abox_big = !abox_big;
            if (pushed & kButtonLeft)
                page = 6;
            if (pushed & kButtonRight)
                page = 8;
        } else if (page == 8) {
            map_scroll += crank;
            if (pushed & kButtonLeft)
                page = 7;
            if (pushed & kButtonRight)
                page = 9;
        } else if (page == 9) {
            static PuiCrankTicks sec_crank;
            int prev = sec_selected;
            sec_selected += down_steps - up_steps + pui_crank_ticks(&sec_crank, crank, CRANK_TICKS);
            int last = flat_row(SECTIONS, 0) - 1;
            sec_selected = (sec_selected < 0) ? 0 : (sec_selected > last) ? last : sec_selected;
            selection_moved = (sec_selected != prev);
            if (pushed & kButtonLeft)
                page = 8;
        } else if (prev_page == 3) {
            // Crank drives the slider (full sweep ~3/4 turn), with the edge
            // tick; d-pad presses feed pui_focus_move after layout.
            float sv = slider_val + crank / 270.0f;
            if (sv < 0.0f) {
                if (crank < -0.5f)
                    play_bump(pd);
                sv = 0.0f;
            } else if (sv > 1.0f) {
                if (crank > 0.5f)
                    play_bump(pd);
                sv = 1.0f;
            }
            slider_val = sv;
            nav4 = pushed & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight);
        }
    }

    snprintf(slider_label, sizeof(slider_label), "%d%%", (int)(slider_val * 100.0f + 0.5f));
    // Progress bar: a 3s PuiAnim eased in-out, restarted whenever it ends.
    static PuiAnim prog_anim;
    if (pui_anim_done(&prog_anim))
        pui_anim_start(&prog_anim, 3.0f);
    prog_val = pui_ease_in_out_quad(pui_anim_tick(&prog_anim, 0.02f));
    // OffsetBox shake: a decaying sine while the anim runs.
    if (!pui_anim_done(&shake_anim)) {
        float st = pui_anim_tick(&shake_anim, 0.02f);
        shake_dx = sinf(st * 18.85f) * 8.0f * (1.0f - st);
    } else {
        shake_dx = 0.0f;
    }
    netimg_poll(&netimg); // pump the async image fetch (no-op when idle)

    // Mini pager eases toward a target page that advances every ~1.5s.
    float pager_target = (float)(((int)(ticks / 75.0f)) % 3);
    pager_pos += (pager_target - pager_pos) * 0.15f;

    pd->graphics->clear(kColorWhite);
    pui_arena_reset(&arena);

    PuiWidget* list = NULL;
    PuiWidget* grid = NULL;
    PuiWidget* blist = NULL;
    PuiWidget* tgrid = NULL;
    PuiWidget* sv = NULL;
    PuiWidget* sections = NULL;
    float time = ticks * 0.02f;
    PuiWidget* body = pui_padding_all(&arena, 8.0f,
        pui_indexed_stack(&arena, page, PUI_ALIGNMENT_TOP_LEFT,
            PUI_CHILDREN(build_page_list(pd, &list), build_page_extras(&grid),
                build_page_new(&blist), build_page_controls(), build_page_cube(),
                build_page_tabs(&tgrid), build_page_input(), build_page_motion(&sv),
                build_page_media(time), build_page_system(pd, time, &sections))));
    PuiWidget* root = pui_overlay(
        &arena, body, build_dialog(), PUI_ALIGNMENT_CENTER, (LCDColor)(uintptr_t)scrim_pattern, 1);

    // Focus traversal: the dialog captures focus while open; page 3 uses
    // d-pad traversal; pages 1-2 manage their own focus flags.
    if (dialog_open) {
        pui_focus_apply(root, 0);
    } else if (page == 2) {
        focus_count = pui_focus_apply(root, focus_idx);
        if (focus_count < 1)
            focus_count = 1;
    } else if (page == 3) {
        pui_focus_apply(root, focus4);
    } else if (page == 5) {
        pui_focus_apply(root, focus6);
    }

    pui_render_frame(root, pd);
    pui_dispatch_press(root, pushed);
    pd->system->drawFPS(0, 0);

    // Spatial focus needs layout geometry, so it runs on the rendered tree;
    // the result applies next frame. Walking off the left edge (no button
    // that way) leaves the page.
    if (page == 3 && nav4 != 0 && !dialog_open) {
        int next = pui_focus_move(root, focus4, nav4);
        if (next == focus4 && (nav4 & kButtonLeft))
            page = 2;
        else if (next == focus4 && (nav4 & kButtonRight))
            page = 4; // walked off the right edge: on to the cube
        else
            focus4 = next;
    }
    if (page == 5 && nav6 != 0 && !dialog_open) {
        int next = pui_focus_move(root, focus6, nav6);
        if (next == focus6 && (nav6 & kButtonLeft))
            page = 4; // walked off the left edge: back to the 3D page
        else if (next == focus6 && (nav6 & kButtonRight))
            page = 6; // walked off the right edge: on to the input page
        else
            focus6 = next;
    }

    // Post-layout scroll bookkeeping for the next frame. Only the active
    // page's crank drives the boundary tick; the off-page scrollables (still
    // built inside the IndexedStack) clamp silently.
    if (sections != NULL && page == 9 && selection_moved) {
        int section = 0;
        int row = sec_selected;
        while (row >= section_counts[section])
            row -= section_counts[section++];
        sec_scroll = pui_section_view_reveal_offset(sections, section, row);
    }
    // 40 tiles of 16 px, minus the half-screen window they show through.
    map_scroll = clamp_scroll(pd, map_scroll, 450.0f, page == 8 ? crank : 0.0f);
    if (list != NULL) {
        // Scroll follows the selection: an eased scroll_to on move (snapping
        // to the very top on the first item so the header widgets above the
        // list come back into view), and the tick keeps easing/clamping.
        if (selection_moved && page == 0)
            pui_scroll_to(
                &lsim, (selected == 0) ? 0.0f : pui_list_view_reveal_offset(list, 3 + selected));
        pui_scroll_tick(&lsim, 0.02f, pui_list_view_max_scroll(list));
    }
    if (grid != NULL)
        gscroll
            = clamp_scroll(pd, gscroll, pui_grid_view_max_scroll(grid), page == 1 ? crank : 0.0f);
    if (blist != NULL)
        bscroll = clamp_scroll(
            pd, bscroll, pui_list_view_builder_max_scroll(blist), page == 2 ? crank : 0.0f);
    if (tgrid != NULL)
        tscroll = clamp_scroll(pd, tscroll, pui_grid_view_builder_max_scroll(tgrid),
            (page == 5 && tab_active == 0) ? crank : 0.0f);
    if (sv != NULL)
        sv_scroll
            = clamp_scroll(pd, sv_scroll, pui_scroll_view_max_scroll(sv), page == 7 ? crank : 0.0f);

    return 1;
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI* pd, PDSystemEvent event, uint32_t arg) {
    (void)arg;

    if (event == kEventInit) {
        g_pd = pd;
        const char* err = NULL;
        font = pd->graphics->loadFont("/System/Fonts/Asheville-Sans-14-Bold.pft", &err);
        if (font == NULL)
            pd->system->error("couldn't load font: %s", err);

        icon = pd->graphics->newBitmap(16, 16, kColorBlack);
        pd->graphics->pushContext(icon);
        pd->graphics->fillEllipse(2, 2, 12, 12, 0.0f, 360.0f, kColorWhite);
        pd->graphics->popContext();

        // 9-patch source: white panel, 2px rounded border, 5px slices.
        panel = pd->graphics->newBitmap(16, 16, kColorWhite);
        pd->graphics->pushContext(panel);
        pd->graphics->drawRoundRect(0, 0, 16, 16, 4, 2, kColorBlack);
        pd->graphics->popContext();

        arrow = pd->graphics->newBitmap(16, 16, kColorClear);
        pd->graphics->pushContext(arrow);
        pd->graphics->fillTriangle(0, 0, 15, 4, 0, 8, kColorBlack);
        pd->graphics->fillRect(0, 8, 2, 8, kColorBlack);
        pd->graphics->popContext();

        brick = pd->graphics->newBitmap(16, 16, kColorWhite);
        pd->graphics->pushContext(brick);
        pd->graphics->drawLine(0, 0, 15, 0, 1, kColorBlack);
        pd->graphics->drawLine(0, 8, 15, 8, 1, kColorBlack);
        pd->graphics->drawLine(4, 0, 4, 8, 1, kColorBlack);
        pd->graphics->drawLine(12, 8, 12, 15, 1, kColorBlack);
        pd->graphics->popContext();

        // Stencil: white shows, black hides.
        fade_mask = pd->graphics->newBitmap(64, 24, kColorBlack);
        pd->graphics->pushContext(fade_mask);
        pd->graphics->fillEllipse(0, 0, 24, 24, 0.0f, 0.0f, kColorWhite);
        pd->graphics->fillEllipse(32, 4, 32, 16, 0.0f, 0.0f, kColorWhite);
        pd->graphics->popContext();

        pulse_table = pd->graphics->loadBitmapTable("pulse", &err);
        if (pulse_table == NULL)
            pd->system->error("couldn't load pulse table: %s", err);

        uint16_t tiles[40 * 3];
        for (int i = 0; i < 40 * 3; i++)
            tiles[i] = (uint16_t)((i % 40 + i / 40) % 4);
        tilemap = pd->graphics->tilemap->newTilemap();
        pd->graphics->tilemap->setImageTable(tilemap, pulse_table);
        pd->graphics->tilemap->setSize(tilemap, 40, 3);
        pd->graphics->tilemap->setTiles(tilemap, tiles, 40 * 3, 40);

        bump_synth = pd->sound->synth->newSynth();
        pd->sound->synth->setWaveform(bump_synth, kWaveformSquare);

        p3d_make_torus(tor_v, tor_f, TOR_MAJ, TOR_MIN, 1.05f, 0.45f);
        geo_torus = (P3dGeometry){ tor_v, TOR_MAJ * TOR_MIN, tor_f, TOR_MAJ * TOR_MIN };

        pui_init(pd);
        pui_arena_init(&arena, arena_buffer, ARENA_CAPACITY);

        pui_qr_encode(&qr, "https://play.date");
        pui_menu_bind_checkmark(&pin_binding, "pin headers", &pin_headers);

        snprintf(kb_text, sizeof(kb_text), "crank");
        pui_text_field_init(&name_field, kb_text, sizeof(kb_text));

        // render_to_bitmap demo: a small card rendered once into a bitmap
        // (page 6 shows it via pui_image); the tree is frame-arena temp.
        PuiWidget* card = pui_decorated_box(&arena,
            (PuiDecoration){
                .has_fill = 1,
                .fill = kColorWhite,
                .border_width = 2.0f,
                .border_color = kColorBlack,
                .corner_radius = 4.0f,
            },
            pui_center(&arena, pui_text(&arena, "bitmap", font)));
        snap = pui_render_to_bitmap(card, pd, 100, 36);
        pui_arena_reset(&arena);
        pd->system->setUpdateCallback(update, pd);
        pd->display->setRefreshRate(50.0f);
    }

    return 0;
}
