// Media: AnimatedImage, Spinner, Tilemap, Video. All are compositions over
// Image and CustomPaint.

#include "pui_internal.h"

// Frame to show at `time`; loops, or holds the last frame.
static int pui_frame_at(float time, float fps, int count, int loop) {
    int frame = (int)floorf(time * fps);
    if (!loop)
        return (frame < 0) ? 0 : (frame >= count) ? count - 1 : frame;
    return (frame % count + count) % count;
}

PuiWidget* pui_animated_image(PuiArena* arena, LCDBitmapTable* table, float time, float fps) {
    int count = 0;
    if (pui_pd != NULL && table != NULL)
        pui_pd->graphics->getBitmapTableInfo(table, &count, NULL);
    if (count <= 0)
        return NULL;
    return pui_image(
        arena, pui_pd->graphics->getTableBitmap(table, pui_frame_at(time, fps, count, 1)));
}

static void pui_spinner_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    float start = *(const float*)userdata;
    float d = (b.width < b.height) ? b.width : b.height;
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

typedef struct {
    LCDTileMap* map;
    float scroll_x;
    float scroll_y;
} PuiTilemapPaint;

static void pui_tilemap_paint(PlaydateAPI* pd, PuiRect b, void* userdata) {
    const PuiTilemapPaint* t = (const PuiTilemapPaint*)userdata;
    // Whole pixels, so the map never shimmers against the rest of the tree.
    pd->graphics->tilemap->drawAtPoint(
        t->map, floorf(b.x) - floorf(t->scroll_x), floorf(b.y) - floorf(t->scroll_y));
}

PuiWidget* pui_tilemap(PuiArena* arena, LCDTileMap* map, float scroll_x, float scroll_y) {
    if (pui_pd == NULL || map == NULL)
        return NULL;
    PuiTilemapPaint* t = (PuiTilemapPaint*)pui_arena_alloc(arena, sizeof(PuiTilemapPaint));
    if (t == NULL)
        return NULL;
    *t = (PuiTilemapPaint){ map, scroll_x, scroll_y };
    uint32_t w = 0, h = 0;
    pui_pd->graphics->tilemap->getPixelSize(map, &w, &h);
    return pui_sized_box(arena, (float)w, (float)h, pui_custom_paint(arena, pui_tilemap_paint, t));
}

PuiWidget* pui_video(PuiArena* arena, LCDVideoPlayer* player, float time, int loop) {
    if (pui_pd == NULL || player == NULL)
        return NULL;
    const struct playdate_video* video = pui_pd->graphics->video;
    float fps = 0.0f;
    int count = 0;
    video->getInfo(player, NULL, NULL, &fps, &count, NULL);
    if (count <= 0)
        return NULL;
    LCDBitmap* target = video->getContext(player); // allocated on first use
    if (target == NULL || !video->renderFrame(player, pui_frame_at(time, fps, count, loop)))
        return NULL;
    return pui_image(arena, target);
}

PuiWidget* pui_video_stream(PuiArena* arena, LCDStreamPlayer* stream) {
    if (pui_pd == NULL || stream == NULL)
        return NULL;
    pui_pd->graphics->videostream->update(stream);
    LCDVideoPlayer* player = pui_pd->graphics->videostream->getVideoPlayer(stream);
    LCDBitmap* target = (player != NULL) ? pui_pd->graphics->video->getContext(player) : NULL;
    return (target != NULL) ? pui_image(arena, target) : NULL;
}
