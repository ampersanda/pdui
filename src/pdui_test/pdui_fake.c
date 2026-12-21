// The fake Playdate: the SDK functions pdui calls, without a device.

#include "pdui_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PduiFake pdui_fake;

// Stands for an SDK object that nothing looks inside.
static char object[8];
#define OBJECT ((void*)object)

// ---------------------------------------------------------------------------
// System
// ---------------------------------------------------------------------------

static void* fake_realloc(void* memory, size_t size) {
    if (size == 0) {
        pdui_fake.allocations -= (memory != NULL);
        free(memory);
        return NULL;
    }
    pdui_fake.allocations += (memory == NULL);

    return realloc(memory, size);
}

static void fake_log(const char* format, ...) {
    (void)format;
}

static void fake_buttons(PDButtons* current, PDButtons* pushed, PDButtons* released) {
    if (current != NULL)
        *current = pdui_fake.pushed;

    if (pushed != NULL)
        *pushed = pdui_fake.pushed;

    if (released != NULL)
        *released = (PDButtons)0;
}

static float fake_crank_change(void) {
    return pdui_fake.crank_change;
}

static float fake_crank_angle(void) {
    return pdui_fake.crank_angle;
}

static int fake_crank_docked(void) {
    return pdui_fake.crank_docked;
}

static void fake_set_update(PDCallbackFunction* update, void* userdata) {
    pdui_fake.update = update;
    pdui_fake.update_userdata = userdata;
}

static unsigned int fake_milliseconds(void) {
    return pdui_fake.milliseconds;
}

static unsigned int fake_epoch(unsigned int* milliseconds) {
    if (milliseconds != NULL)
        *milliseconds = pdui_fake.milliseconds % 1000;

    return pdui_fake.epoch + pdui_fake.milliseconds / 1000;
}

static int32_t fake_timezone(void) {
    return 0;
}

static int fake_24_hours(void) {
    return 1;
}

static void fake_date_time(uint32_t epoch, struct PDDateTime* now) { // the time only
    *now = (struct PDDateTime){ .year = 2000,
        .month = 1,
        .day = 1,
        .weekday = 6,
        .hour = (uint8_t)(epoch / 3600 % 24),
        .minute = (uint8_t)(epoch / 60 % 60),
        .second = (uint8_t)(epoch % 60) };
}

static int fake_reduce_flashing(void) {
    return pdui_fake.reduce_flashing;
}

static float fake_battery(void) {
    return pdui_fake.battery;
}

static PDPowerStatus fake_power(void) {
    return (PDPowerStatus)0;
}

static char* fake_translate(const char* key, PDLanguage language) {
    (void)key, (void)language;

    return NULL; // no .strings file
}

static struct {
    int value;
} menu_items[3];
static int menu_count;

static PDMenuItem* fake_menu_item(int value) {
    if (menu_count == 3)
        return NULL;
    menu_items[menu_count].value = value;

    return (PDMenuItem*)&menu_items[menu_count++];
}

static PDMenuItem* fake_checkmark(
    const char* title, int value, PDMenuItemCallbackFunction* fn, void* userdata) {
    (void)title, (void)fn, (void)userdata;

    return fake_menu_item(value);
}

static PDMenuItem* fake_options(const char* title, const char** options, int count,
    PDMenuItemCallbackFunction* fn, void* userdata) {
    (void)title, (void)options, (void)count, (void)fn, (void)userdata;

    return fake_menu_item(0);
}

static int fake_menu_value(PDMenuItem* item) {
    return *(int*)item;
}

static void fake_set_menu_value(PDMenuItem* item, int value) {
    *(int*)item = value;
}

static void fake_menu_image(LCDBitmap* bitmap, int x) {
    (void)bitmap, (void)x;
}

static void fake_auto_lock(int disable) {
    (void)disable;
}

static void fake_serial(void (*callback)(const char* data)) {
    (void)callback;
}

static void fake_refresh_rate(float rate) {
    (void)rate;
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static int codepoint_bytes(const char* s, size_t count) { // the SDK counts codepoints
    int i = 0;
    while (count > 0 && s[i] != '\0') {
        unsigned char lead = (unsigned char)s[i++];
        // Not past the last codepoint: the text may end there without a '\0'.
        for (int more = (lead >= 0xC0) + (lead >= 0xE0) + (lead >= 0xF0); more > 0; more--)
            i += pdui_is_continuation(s[i]);
        count--;
    }

    return i;
}

static int fake_text_width(
    LCDFont* font, const void* text, size_t len, PDStringEncoding encoding, int tracking) {
    (void)font, (void)encoding;
    int chars = 0;
    for (int i = 0, n = codepoint_bytes(text, len); i < n; i++)
        chars += !pdui_is_continuation(((const char*)text)[i]);

    return chars * (8 + tracking);
}

static uint8_t fake_font_height(LCDFont* font) {
    (void)font;

    return 10;
}

static int fake_draw_text(const void* text, size_t len, PDStringEncoding encoding, int x, int y) {
    enum { MAX = sizeof(pdui_fake.drawn) / sizeof(pdui_fake.drawn[0]) };
    (void)encoding;

    if (pdui_fake.drawn_count < MAX) {
        PduiDrawnText* d = &pdui_fake.drawn[pdui_fake.drawn_count];
        snprintf(d->text, sizeof(d->text), "%.*s", codepoint_bytes(text, len), (const char*)text);
        d->x = x;
        d->y = y;
    }
    pdui_fake.drawn_count++;

    return 0;
}

static LCDFont* fake_load_font(const char* path, const char** error) {
    (void)path, (void)error;

    return OBJECT;
}

static void fake_set_font(LCDFont* font) {
    pdui_fake.font = font;
}

static void fake_set_tracking(int tracking) {
    pdui_fake.tracking = tracking;
}

static int fake_get_tracking(void) {
    return pdui_fake.tracking;
}

// ---------------------------------------------------------------------------
// Bitmaps
// ---------------------------------------------------------------------------

typedef struct {
    int width;
    int height;
    uint8_t pixels[]; // all white
} FakeBitmap;

static LCDBitmap* fake_new_bitmap(int width, int height, LCDColor color) {
    (void)color;
    size_t size = (size_t)((width + 31) / 32 * 4) * (size_t)height;
    FakeBitmap* b = malloc(sizeof(*b) + size);

    if (b == NULL)
        return NULL;
    b->width = width;
    b->height = height;
    memset(b->pixels, 0xFF, size);

    return (LCDBitmap*)b;
}

static void fake_free_bitmap(LCDBitmap* bitmap) {
    free(bitmap);
}

static void fake_bitmap_data(
    LCDBitmap* bitmap, int* width, int* height, int* row, uint8_t** mask, uint8_t** data) {
    FakeBitmap* b = (FakeBitmap*)bitmap;

    if (width != NULL)
        *width = b->width;

    if (height != NULL)
        *height = b->height;

    if (row != NULL)
        *row = (b->width + 31) / 32 * 4;

    if (mask != NULL)
        *mask = NULL;

    if (data != NULL)
        *data = b->pixels;
}

static LCDBitmap* frame_16(void) {
    static struct {
        int width;
        int height;
        uint8_t pixels[64];
    } frame = { .width = 16, .height = 16 };

    return (LCDBitmap*)&frame;
}

static LCDBitmap* fake_load_bitmap(const char* path, const char** error) {
    (void)path, (void)error;

    return fake_new_bitmap(16, 16, kColorWhite);
}

static LCDBitmapTable* fake_load_table(const char* path, const char** error) {
    (void)path, (void)error;

    return OBJECT;
}

static LCDBitmap* fake_table_bitmap(LCDBitmapTable* table, int index) {
    (void)table;

    return (index >= 0 && index < 4) ? frame_16() : NULL;
}

static void fake_table_info(LCDBitmapTable* table, int* count, int* width) {
    (void)table;

    if (count != NULL)
        *count = 4;

    if (width != NULL)
        *width = 4;
}

// ---------------------------------------------------------------------------
// Drawing: nothing to see, so nothing to do
// ---------------------------------------------------------------------------

static void fake_clear(LCDColor color) {
    (void)color;
}

static LCDBitmapDrawMode fake_draw_mode(LCDBitmapDrawMode mode) {
    static LCDBitmapDrawMode current;
    LCDBitmapDrawMode last = current;
    current = mode;

    return last;
}

static void fake_clip(int x, int y, int width, int height) {
    (void)x, (void)y, (void)width, (void)height;
}

static void fake_clear_clip(void) {
}

static void fake_line_cap(LCDLineCapStyle style) {
    (void)style;
}

static void fake_push_context(LCDBitmap* target) {
    (void)target;
}

static void fake_pop_context(void) {
}

static void fake_stencil(LCDBitmap* stencil, int tile) {
    (void)stencil, (void)tile;
}

static void fake_bitmap(LCDBitmap* b, int x, int y, LCDBitmapFlip flip) {
    (void)b, (void)x, (void)y, (void)flip;
}

static void fake_tile(LCDBitmap* b, int x, int y, int width, int height, LCDBitmapFlip flip) {
    (void)b, (void)x, (void)y, (void)width, (void)height, (void)flip;
}

static void fake_scaled(LCDBitmap* b, int x, int y, float scale_x, float scale_y) {
    (void)b, (void)x, (void)y, (void)scale_x, (void)scale_y;
}

static void fake_rotated(LCDBitmap* b, int x, int y, float angle, float center_x, float center_y,
    float scale_x, float scale_y) {
    (void)b, (void)x, (void)y, (void)angle, (void)center_x, (void)center_y;
    (void)scale_x, (void)scale_y;
}

static void fake_line(int x1, int y1, int x2, int y2, int width, LCDColor color) {
    (void)x1, (void)y1, (void)x2, (void)y2, (void)width, (void)color;
}

static void fake_triangle(int x1, int y1, int x2, int y2, int x3, int y3, LCDColor color) {
    (void)x1, (void)y1, (void)x2, (void)y2, (void)x3, (void)y3, (void)color;
}

static void fake_rect(int x, int y, int width, int height, LCDColor color) {
    (void)x, (void)y, (void)width, (void)height, (void)color;
}

static void fake_round_rect(
    int x, int y, int width, int height, int radius, int line_width, LCDColor color) {
    (void)x, (void)y, (void)width, (void)height, (void)radius, (void)line_width, (void)color;
}

static void fake_fill_round_rect(int x, int y, int width, int height, int radius, LCDColor color) {
    (void)x, (void)y, (void)width, (void)height, (void)radius, (void)color;
}

static void fake_ellipse(
    int x, int y, int width, int height, int line_width, float start, float end, LCDColor color) {
    (void)x, (void)y, (void)width, (void)height, (void)line_width, (void)start, (void)end;
    (void)color;
}

static void fake_fill_ellipse(
    int x, int y, int width, int height, float start, float end, LCDColor color) {
    (void)x, (void)y, (void)width, (void)height, (void)start, (void)end, (void)color;
}

// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static void fake_polygon(int count, int* points, LCDColor color, LCDPolygonFillRule rule) {
    (void)count, (void)points, (void)color, (void)rule;
}

static void fake_pixel(int x, int y, LCDColor color) {
    (void)x, (void)y, (void)color;
}

// ---------------------------------------------------------------------------
// Video and tilemaps
// ---------------------------------------------------------------------------

static LCDVideoPlayer* fake_load_video(const char* path) {
    (void)path;

    return OBJECT;
}

static int fake_render_video(LCDVideoPlayer* player, int frame) {
    (void)player, (void)frame;

    return 1;
}

static LCDBitmap* fake_video_context(LCDVideoPlayer* player) {
    (void)player;

    return frame_16();
}

static void fake_video_info(
    LCDVideoPlayer* player, int* width, int* height, float* rate, int* count, int* current) {
    (void)player;

    if (width != NULL)
        *width = 16;

    if (height != NULL)
        *height = 16;

    if (rate != NULL)
        *rate = 10.0f;

    if (count != NULL)
        *count = 10;

    if (current != NULL)
        *current = 0;
}

static LCDStreamPlayer* fake_new_stream(void) {
    return OBJECT;
}

static LCDVideoPlayer* fake_stream_video(LCDStreamPlayer* stream) {
    (void)stream;

    return OBJECT;
}

static bool fake_stream_update(LCDStreamPlayer* stream) {
    (void)stream;

    return true;
}

static LCDTileMap* fake_new_tilemap(void) {
    return OBJECT;
}

static void fake_tile_table(LCDTileMap* map, LCDBitmapTable* table) {
    (void)map, (void)table;
}

static void fake_tile_size(LCDTileMap* map, int columns, int rows) {
    (void)map, (void)columns, (void)rows;
}

// NOLINTNEXTLINE(readability-non-const-parameter): the SDK sets the signature
static void fake_set_tiles(LCDTileMap* map, uint16_t* tiles, int count, int row) {
    (void)map, (void)tiles, (void)count, (void)row;
}

static void fake_tilemap_size(LCDTileMap* map, uint32_t* width, uint32_t* height) {
    (void)map;
    *width = *height = 256;
}

static void fake_draw_tilemap(LCDTileMap* map, float x, float y) {
    (void)map, (void)x, (void)y;
}

// ---------------------------------------------------------------------------
// Sound
// ---------------------------------------------------------------------------

static uint32_t fake_sound_time(void) {
    return pdui_fake.sound_time;
}

static SoundChannel* fake_default_channel(void) {
    return OBJECT;
}

static int fake_add_source(SoundChannel* channel, SoundSource* source) {
    (void)channel, (void)source;

    return 1;
}

static int fake_add_effect(SoundChannel* channel, SoundEffect* effect) {
    (void)channel, (void)effect;

    return 1;
}

static SoundEffect* fake_new_effect(effectProc* fn, void* userdata) {
    (void)fn, (void)userdata;

    return OBJECT;
}

static PDSynth* fake_new_synth(void) {
    return OBJECT;
}

static void fake_waveform(PDSynth* synth, SoundWaveform waveform) {
    (void)synth, (void)waveform;
}

static void fake_envelope(PDSynth* synth, float value) {
    (void)synth, (void)value;
}

static PDSynthInstrument* fake_new_instrument(void) {
    return OBJECT;
}

static int fake_add_voice(
    PDSynthInstrument* instrument, PDSynth* synth, MIDINote from, MIDINote to, float transpose) {
    (void)instrument, (void)synth, (void)from, (void)to, (void)transpose;

    return 1;
}

static PDSynth* fake_play_note(
    PDSynthInstrument* instrument, MIDINote note, float volume, float seconds, uint32_t when) {
    (void)instrument, (void)note, (void)volume, (void)seconds, (void)when;
    pdui_fake.notes_played++;

    return OBJECT;
}

// ---------------------------------------------------------------------------
// Network and permissions
// ---------------------------------------------------------------------------

typedef struct {
    int used;
    int sent;
    int frames; // since the request was sent
    int taken; // bytes of the body
    void* userdata;
    HTTPConnectionCallback* on_data;
    HTTPConnectionCallback* on_complete;
} FakeConnection;
static FakeConnection connections[4]; // as many as the Playdate has

static int response_status;
static const char* response_body;

static enum accessReply permission;
static struct {
    AccessRequestCallback* fn;
    void* userdata;
} questions[8];
static int question_count;

void pdui_fake_response(int status, const char* body) {
    response_status = status;
    response_body = body;
}

void pdui_fake_permission(enum accessReply reply) {
    permission = reply;
}

void pdui_fake_answer(bool allowed) {
    int count = question_count;
    question_count = 0;
    permission = allowed ? kAccessAllow : kAccessDeny; // the Playdate remembers
    for (int i = 0; i < count; i++)
        questions[i].fn(allowed, questions[i].userdata);
}

static enum accessReply fake_mic_access(
    const char* purpose, AccessRequestCallback* fn, void* userdata) {
    (void)purpose;

    if (permission == kAccessAsk && question_count < 8) {
        questions[question_count].fn = fn;
        questions[question_count++].userdata = userdata;
    }

    return permission;
}

static enum accessReply fake_access(const char* server, int port, bool ssl, const char* purpose,
    AccessRequestCallback* fn, void* userdata) {
    (void)server, (void)port, (void)ssl;

    return fake_mic_access(purpose, fn, userdata);
}

static WifiStatus fake_wifi(void) {
    return pdui_fake.wifi;
}

static HTTPConnection* fake_connection(const char* server, int port, bool ssl) {
    (void)server, (void)port, (void)ssl;
    for (int i = 0; i < 4; i++) {
        if (!connections[i].used) {
            connections[i] = (FakeConnection){ .used = 1 };
            return (HTTPConnection*)&connections[i];
        }
    }

    return NULL;
}

static void fake_release(HTTPConnection* c) {
    ((FakeConnection*)c)->used = 0;
}

static void fake_close(HTTPConnection* c) {
    ((FakeConnection*)c)->sent = 0;
}

static void fake_connect_timeout(HTTPConnection* c, int ms) {
    (void)c, (void)ms;
}

static void fake_set_userdata(HTTPConnection* c, void* userdata) {
    ((FakeConnection*)c)->userdata = userdata;
}

static void* fake_get_userdata(HTTPConnection* c) {
    return ((FakeConnection*)c)->userdata;
}

static void fake_on_data(HTTPConnection* c, HTTPConnectionCallback* fn) {
    ((FakeConnection*)c)->on_data = fn;
}

static void fake_on_complete(HTTPConnection* c, HTTPConnectionCallback* fn) {
    ((FakeConnection*)c)->on_complete = fn;
}

static void fake_on_closed(HTTPConnection* c, HTTPConnectionCallback* fn) {
    (void)c, (void)fn;
}

static PDNetErr fake_get(HTTPConnection* c, const char* path, const char* headers, size_t len) {
    (void)path, (void)headers, (void)len;
    ((FakeConnection*)c)->sent = 1;

    return NET_OK;
}

static PDNetErr fake_net_error(HTTPConnection* c) {
    (void)c;

    return (response_status == 0) ? NET_NOT_CONNECTED_TO_AP : NET_OK;
}

static void fake_progress(HTTPConnection* c, int* read, int* total) {
    *read = ((FakeConnection*)c)->taken;
    *total = (int)strlen(response_body);
}

static int fake_status(HTTPConnection* c) {
    (void)c;

    return response_status;
}

static size_t fake_available(HTTPConnection* c) {
    if (response_status == 0)
        return 0;

    return strlen(response_body) - (size_t)((FakeConnection*)c)->taken;
}

static int fake_read(HTTPConnection* c, void* buffer, unsigned int size) {
    FakeConnection* f = (FakeConnection*)c;
    size_t available = fake_available(c);
    size_t n = (size < available) ? size : available;

    if (buffer != NULL)
        memcpy(buffer, response_body + f->taken, n);
    f->taken += (int)n;

    return (int)n;
}

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------

// Answers before the tree is built, so that the tree never holds data that a
// new response has just freed.
void pdui_fake_begin_frame(void) {
    pdui_fake.milliseconds += 20;
    pdui_fake.sound_time += 44100 / 50;
    for (int i = 0; i < 4; i++) {
        FakeConnection* f = &connections[i];

        if (!f->used || !f->sent || f->frames == 0)
            continue;
        HTTPConnection* c = (HTTPConnection*)f;

        if (fake_available(c) > 0 && f->on_data != NULL)
            f->on_data(c);

        if (f->sent && f->on_complete != NULL)
            f->on_complete(c);
        f->sent = 0;
    }
}

void pdui_fake_end_frame(void) {
    pdui_fake.pushed = (PDButtons)0;
    pdui_fake.crank_change = 0.0f;
    for (int i = 0; i < 4; i++)
        connections[i].frames += connections[i].sent;
}

// ---------------------------------------------------------------------------
// Reset
// ---------------------------------------------------------------------------

static void not_faked(void) {
    puts("A Playdate function without a fake was called. The call stack shows which one; set\n"
         "that function in pdui_fake, for example pdui_fake.system.getLanguage = my_language.");
    fflush(stdout);
    abort();
}

// Every SDK struct holds only pointers, so each slot can point to not_faked.
static void fill(void* table, size_t size) {
    void (*fn)(void) = not_faked;
    for (size_t i = 0; i + sizeof(fn) <= size; i += sizeof(fn))
        memcpy((char*)table + i, (void*)&fn, sizeof(fn));
}

void pdui_fake_reset(void) {
    static void* other[256]; // for the parts of the SDK that pdui does not use
    PduiFake* f = &pdui_fake;
    memset(f, 0, sizeof(*f));
    memset(connections, 0, sizeof(connections));
    fill((void*)other, sizeof(other));
    menu_count = 0;
    question_count = 0;
    pdui_fake_response(400, "");
    pdui_fake_permission(kAccessAllow);
    f->battery = 100.0f;
    f->wifi = kWifiConnected;
    f->crank_docked = 1;

    fill(&f->system, sizeof(f->system));
    f->system.realloc = fake_realloc;
    f->system.logToConsole = fake_log;
    f->system.getButtonState = fake_buttons;
    f->system.getCrankChange = fake_crank_change;
    f->system.getCrankAngle = fake_crank_angle;
    f->system.isCrankDocked = fake_crank_docked;
    f->system.setUpdateCallback = fake_set_update;
    f->system.getCurrentTimeMilliseconds = fake_milliseconds;
    f->system.getSecondsSinceEpoch = fake_epoch;
    f->system.getTimezoneOffset = fake_timezone;
    f->system.shouldDisplay24HourTime = fake_24_hours;
    f->system.convertEpochToDateTime = fake_date_time;
    f->system.getReduceFlashing = fake_reduce_flashing;
    f->system.getBatteryPercentage = fake_battery;
    f->system.getPowerStatus = fake_power;
    f->system.getLocalizedText = fake_translate;
    f->system.addCheckmarkMenuItem = fake_checkmark;
    f->system.addOptionsMenuItem = fake_options;
    f->system.getMenuItemValue = fake_menu_value;
    f->system.setMenuItemValue = fake_set_menu_value;
    f->system.setMenuImage = fake_menu_image;
    f->system.setAutoLockDisabled = fake_auto_lock;
    f->system.setSerialMessageCallback = fake_serial;

    fill(&f->display, sizeof(f->display));
    f->display.setRefreshRate = fake_refresh_rate;

    fill(&f->graphics, sizeof(f->graphics));
    f->graphics.video = &f->video;
    f->graphics.videostream = &f->videostream;
    f->graphics.tilemap = &f->tilemap;
    f->graphics.getTextWidth = fake_text_width;
    f->graphics.getFontHeight = fake_font_height;
    f->graphics.drawText = fake_draw_text;
    f->graphics.loadFont = fake_load_font;
    f->graphics.setFont = fake_set_font;
    f->graphics.setTextTracking = fake_set_tracking;
    f->graphics.getTextTracking = fake_get_tracking;
    f->graphics.newBitmap = fake_new_bitmap;
    f->graphics.freeBitmap = fake_free_bitmap;
    f->graphics.getBitmapData = fake_bitmap_data;
    f->graphics.loadBitmap = fake_load_bitmap;
    f->graphics.loadBitmapTable = fake_load_table;
    f->graphics.getTableBitmap = fake_table_bitmap;
    f->graphics.getBitmapTableInfo = fake_table_info;
    f->graphics.clear = fake_clear;
    f->graphics.setDrawMode = fake_draw_mode;
    f->graphics.setClipRect = fake_clip;
    f->graphics.clearClipRect = fake_clear_clip;
    f->graphics.setLineCapStyle = fake_line_cap;
    f->graphics.pushContext = fake_push_context;
    f->graphics.popContext = fake_pop_context;
    f->graphics.setStencilImage = fake_stencil;
    f->graphics.drawBitmap = fake_bitmap;
    f->graphics.tileBitmap = fake_tile;
    f->graphics.drawScaledBitmap = fake_scaled;
    f->graphics.drawRotatedBitmap = fake_rotated;
    f->graphics.drawLine = fake_line;
    f->graphics.fillTriangle = fake_triangle;
    f->graphics.drawRect = fake_rect;
    f->graphics.fillRect = fake_rect;
    f->graphics.drawRoundRect = fake_round_rect;
    f->graphics.fillRoundRect = fake_fill_round_rect;
    f->graphics.drawEllipse = fake_ellipse;
    f->graphics.fillEllipse = fake_fill_ellipse;
    f->graphics.fillPolygon = fake_polygon;
    f->graphics.setPixel = fake_pixel;

    fill(&f->video, sizeof(f->video));
    f->video.loadVideo = fake_load_video;
    f->video.renderFrame = fake_render_video;
    f->video.getContext = fake_video_context;
    f->video.getInfo = fake_video_info;
    fill(&f->videostream, sizeof(f->videostream));
    f->videostream.newPlayer = fake_new_stream;
    f->videostream.getVideoPlayer = fake_stream_video;
    f->videostream.update = fake_stream_update;
    fill(&f->tilemap, sizeof(f->tilemap));
    f->tilemap.newTilemap = fake_new_tilemap;
    f->tilemap.setImageTable = fake_tile_table;
    f->tilemap.setSize = fake_tile_size;
    f->tilemap.setTiles = fake_set_tiles;
    f->tilemap.getPixelSize = fake_tilemap_size;
    f->tilemap.drawAtPoint = fake_draw_tilemap;

    fill(&f->sound, sizeof(f->sound));
    f->sound.channel = &f->channel;
    f->sound.synth = &f->synth;
    f->sound.instrument = &f->instrument;
    f->sound.effect = &f->effect;
    f->sound.fileplayer = (void*)other;
    f->sound.sample = (void*)other;
    f->sound.sampleplayer = (void*)other;
    f->sound.sequence = (void*)other;
    f->sound.lfo = (void*)other;
    f->sound.envelope = (void*)other;
    f->sound.source = (void*)other;
    f->sound.controlsignal = (void*)other;
    f->sound.track = (void*)other;
    f->sound.signal = (void*)other;
    f->sound.getCurrentTime = fake_sound_time;
    f->sound.getDefaultChannel = fake_default_channel;
    f->sound.requestMicAccess = fake_mic_access;
    fill(&f->channel, sizeof(f->channel));
    f->channel.addSource = fake_add_source;
    f->channel.addEffect = fake_add_effect;
    fill(&f->effect, sizeof(f->effect));
    f->effect.newEffect = fake_new_effect;
    fill(&f->synth, sizeof(f->synth));
    f->synth.newSynth = fake_new_synth;
    f->synth.setWaveform = fake_waveform;
    f->synth.setAttackTime = fake_envelope;
    f->synth.setDecayTime = fake_envelope;
    f->synth.setSustainLevel = fake_envelope;
    f->synth.setReleaseTime = fake_envelope;
    fill(&f->instrument, sizeof(f->instrument));
    f->instrument.newInstrument = fake_new_instrument;
    f->instrument.addVoice = fake_add_voice;
    f->instrument.playMIDINote = fake_play_note;

    f->network.http = &f->http;
    f->network.tcp = (void*)other;
    f->network.getStatus = fake_wifi;
    fill(&f->http, sizeof(f->http));
    f->http.requestAccess = fake_access;
    f->http.newConnection = fake_connection;
    f->http.release = fake_release;
    f->http.close = fake_close;
    f->http.setConnectTimeout = fake_connect_timeout;
    f->http.setUserdata = fake_set_userdata;
    f->http.getUserdata = fake_get_userdata;
    f->http.setResponseCallback = fake_on_data;
    f->http.setRequestCompleteCallback = fake_on_complete;
    f->http.setConnectionClosedCallback = fake_on_closed;
    f->http.get = fake_get;
    f->http.getError = fake_net_error;
    f->http.getProgress = fake_progress;
    f->http.getResponseStatus = fake_status;
    f->http.getBytesAvailable = fake_available;
    f->http.read = fake_read;

    f->api = (PlaydateAPI){
        .system = &f->system,
        .file = (void*)other,
        .graphics = &f->graphics,
        .sprite = (void*)other,
        .display = &f->display,
        .sound = &f->sound,
        .lua = (void*)other,
        .json = (void*)other,
        .scoreboards = (void*)other,
        .network = &f->network,
    };
    pdui_init(&f->api);
}
