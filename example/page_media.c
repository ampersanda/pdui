// Text styles, flipped and animated images, stencils, a tilemap and a
// horizontal grid. The crank scrolls.

#include "demo.h"

#define MAP_COLUMNS 40
#define MAP_ROWS 3
#define CELLS 68 // ends just before the tilemap does

static LCDBitmap* arrow; // asymmetric, so flips show
static LCDBitmap* brick;
static LCDBitmap* fade_mask;
static LCDBitmapTable* pulse_table;
static LCDTileMap* tilemap;
static PduiWidget* grid;
static float scroll; // for the tilemap and the grid

static LCDBitmap* begin_bitmap(PlaydateAPI* pd, int width, int height, LCDColor background) {
    LCDBitmap* bitmap = pd->graphics->newBitmap(width, height, background);
    pd->graphics->pushContext(bitmap);

    return bitmap;
}

static void init(Demo* d) {
    PlaydateAPI* pd = d->pd;

    arrow = begin_bitmap(pd, 16, 16, kColorClear);
    pd->graphics->fillTriangle(0, 0, 15, 4, 0, 8, kColorBlack);
    pd->graphics->fillRect(0, 8, 2, 8, kColorBlack);
    pd->graphics->popContext();

    brick = begin_bitmap(pd, 16, 16, kColorWhite);
    pd->graphics->drawLine(0, 0, 15, 0, 1, kColorBlack);
    pd->graphics->drawLine(0, 8, 15, 8, 1, kColorBlack);
    pd->graphics->drawLine(4, 0, 4, 8, 1, kColorBlack);
    pd->graphics->drawLine(12, 8, 12, 15, 1, kColorBlack);
    pd->graphics->popContext();

    fade_mask = begin_bitmap(pd, 64, 24, kColorBlack);
    pd->graphics->fillEllipse(0, 0, 24, 24, 0.0f, 0.0f, kColorWhite);
    pd->graphics->fillEllipse(32, 4, 32, 16, 0.0f, 0.0f, kColorWhite);
    pd->graphics->popContext();

    const char* err = NULL;
    pulse_table = pd->graphics->loadBitmapTable("pulse", &err);

    if (pulse_table == NULL)
        pd->system->error("couldn't load pulse table: %s", err);

    uint16_t tiles[MAP_COLUMNS * MAP_ROWS];
    for (int i = 0; i < MAP_COLUMNS * MAP_ROWS; i++)
        tiles[i] = (uint16_t)((i % MAP_COLUMNS + i / MAP_COLUMNS) % 4);
    tilemap = pd->graphics->tilemap->newTilemap();
    pd->graphics->tilemap->setImageTable(tilemap, pulse_table);
    pd->graphics->tilemap->setSize(tilemap, MAP_COLUMNS, MAP_ROWS);
    pd->graphics->tilemap->setTiles(tilemap, tiles, MAP_COLUMNS * MAP_ROWS, MAP_COLUMNS);
}

static void input(Demo* d) {
    scroll += d->crank;
}

static PduiWidget* build_cell(PduiArena* a, int index, void* userdata) {
    (void)userdata;

    return pdui_dither_box(a, (float)(index % 8) / 7.0f, NULL);
}

static PduiWidget* build(Demo* d) {
    PduiArena* a = &d->arena;
    PduiWidget* centered
        = pdui_paragraph_styled(a, "Centered, with two extra pixels between letters and lines.",
            NULL, (PduiTextStyle){ .align = kAlignTextCenter, .tracking = 2, .leading = 2 });

    PduiWidget* flips = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_CENTER,
            .spacing = 8.0f,
        },
        PDUI_CHILDREN(pdui_image(a, arrow), pdui_image_flipped(a, arrow, kBitmapFlippedX),
            pdui_sized_box(a, 32.0f, 32.0f, pdui_image_flipped(a, arrow, kBitmapFlippedXY)),
            pdui_animated_image(a, pulse_table, d->time, 8.0f), pdui_spinner(a, d->time),
            pdui_visibility(a, pdui_blink_on(d->time, 0.5f, 0.5f), 1, pdui_text(a, "blink", NULL)),
            pdui_stencil(a, fade_mask, 0,
                pdui_colored_box(a, kColorBlack, pdui_sized_box(a, 64.0f, 24.0f, NULL)))));

    PduiWidget* tiled = pdui_tiled_image(a, brick,
        pdui_center(a,
            pdui_colored_box(a, kColorBlack,
                pdui_padding_all(a, 4.0f,
                    pdui_draw_mode(a, kDrawModeFillWhite, pdui_text(a, "draw mode", NULL))))));
    PduiWidget* boxes = pdui_row(a,
        (PduiFlexStyle){
            .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
            .spacing = 8.0f,
        },
        PDUI_CHILDREN(pdui_expanded(a, 1, tiled),
            pdui_expanded(a, 1, pdui_tilemap(a, tilemap, scroll, 0.0f))));

    grid = pdui_grid_view_builder(a,
        (PduiGridViewStyle){
            .axis = PDUI_AXIS_HORIZONTAL,
            .cross_count = 2,
            .main_spacing = 3.0f,
            .cross_spacing = 3.0f,
        },
        CELLS, scroll, build_cell, NULL);

    return pdui_default_text_style(a, d->font,
        pdui_column(a,
            (PduiFlexStyle){
                .cross_axis_alignment = PDUI_CROSS_AXIS_ALIGNMENT_STRETCH,
                .spacing = 5.0f,
            },
            PDUI_CHILDREN(pdui_text(a, d->title, NULL), centered, flips,
                pdui_sized_box(a, PDUI_UNSET, 48.0f, boxes),
                pdui_sized_box(a, PDUI_UNSET, 46.0f, grid))));
}

static void after_layout(Demo* d, PduiWidget* root) {
    (void)root;
    scroll = demo_clamp_scroll(d, scroll, pdui_grid_view_builder_max_scroll(grid));
}

const DemoPage page_media = { .name = "text styles & media",
    .init = init,
    .input = input,
    .build = build,
    .after_layout = after_layout };
