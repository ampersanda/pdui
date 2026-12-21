// AnimatedImage, Tilemap and Video.

#include "pdui_internal.h"

// Without `loop`, stays on the last frame.
static int pdui_frame_at(float time, float fps, int count, int loop) {
    int frame = (int)floorf(time * fps);

    if (!loop)
        return (frame < 0) ? 0 : (frame >= count) ? count - 1 : frame;

    return (frame % count + count) % count;
}

PduiWidget* pdui_animated_image(PduiArena* arena, LCDBitmapTable* table, float time, float fps) {
    int count = 0;

    if (pdui_pd != NULL && table != NULL)
        pdui_pd->graphics->getBitmapTableInfo(table, &count, NULL);

    if (count <= 0)
        return NULL;

    return pdui_image(
        arena, pdui_pd->graphics->getTableBitmap(table, pdui_frame_at(time, fps, count, 1)));
}

typedef struct {
    LCDTileMap* map;
    float scroll_x;
    float scroll_y;
} PduiTilemapPaint;

static void pdui_tilemap_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    const PduiTilemapPaint* t = (const PduiTilemapPaint*)userdata;
    // Whole pixels, so the map does not shimmer against the rest of the tree.
    pd->graphics->tilemap->drawAtPoint(t->map, (float)(pdui_px(b.x) - pdui_px(t->scroll_x)),
        (float)(pdui_px(b.y) - pdui_px(t->scroll_y)));
}

PduiWidget* pdui_tilemap(PduiArena* arena, LCDTileMap* map, float scroll_x, float scroll_y) {
    if (pdui_pd == NULL || map == NULL)
        return NULL;
    PduiTilemapPaint* t = (PduiTilemapPaint*)pdui_arena_alloc(arena, sizeof(PduiTilemapPaint));

    if (t == NULL)
        return NULL;
    *t = (PduiTilemapPaint){ map, scroll_x, scroll_y };
    uint32_t w = 0, h = 0;
    pdui_pd->graphics->tilemap->getPixelSize(map, &w, &h);

    return pdui_sized_box(
        arena, (float)w, (float)h, pdui_custom_paint(arena, pdui_tilemap_paint, t));
}

PduiWidget* pdui_video(PduiArena* arena, LCDVideoPlayer* player, float time, int loop) {
    if (pdui_pd == NULL || player == NULL)
        return NULL;
    const struct playdate_video* video = pdui_pd->graphics->video;
    float fps = 0.0f;
    int count = 0;
    video->getInfo(player, NULL, NULL, &fps, &count, NULL);

    if (count <= 0)
        return NULL;
    LCDBitmap* target = video->getContext(player);

    if (target == NULL || !video->renderFrame(player, pdui_frame_at(time, fps, count, loop)))
        return NULL;

    return pdui_image(arena, target);
}

PduiWidget* pdui_video_stream(PduiArena* arena, LCDStreamPlayer* stream) {
    if (pdui_pd == NULL || stream == NULL)
        return NULL;
    pdui_pd->graphics->videostream->update(stream);
    LCDVideoPlayer* player = pdui_pd->graphics->videostream->getVideoPlayer(stream);
    LCDBitmap* target = (player != NULL) ? pdui_pd->graphics->video->getContext(player) : NULL;

    return (target != NULL) ? pdui_image(arena, target) : NULL;
}
