// netimg — network image loading for pui (Flutter's Image.network idiom).
//
// The Playdate SDK ships an async HTTP API but no PNG decoder, so this
// loader fetches a tiny raw 1-bit format ("P1B": 4-byte magic 'P''1''B'\0,
// uint16 LE width, uint16 LE height, then rows packed MSB-first, 1 = white,
// rowbytes = (width+7)/8 — see scripts/gen_netimg.py) and turns it into an
// LCDBitmap.
//
// Usage is pui's caller-state pattern: keep one zero-initialized NetImage
// per image, kick it with netimg_fetch(), call netimg_poll() once per frame,
// and build your tree from the observable state:
//   img.bitmap != NULL           -> pui_image(&arena, img.bitmap)
//   img.state == NETIMG_LOADING  -> placeholder / progress
//   img.state == NETIMG_ERROR    -> error row (img.err)
// The OS asks the user for permission on the first fetch to a server.

#ifndef NETIMG_H
#define NETIMG_H

#include "pd_api.h"

typedef enum {
    NETIMG_IDLE, // nothing fetched yet
    NETIMG_ASKING, // waiting for the user to allow network access
    NETIMG_LOADING, // request in flight / body streaming in
    NETIMG_DONE, // bitmap ready
    NETIMG_ERROR, // see err / http_status
} NetImgState;

typedef struct {
    NetImgState state;
    LCDBitmap* bitmap; // owned; freed by netimg_free (or the next fetch)
    PDNetErr err; // valid in NETIMG_ERROR
    int http_status; // response code once headers arrived
    int read; // body bytes received so far
    int total; // Content-Length when known, else 0
    // internals
    PlaydateAPI* pd;
    HTTPConnection* conn;
    const char* server; // borrowed; must outlive the fetch
    int port;
    const char* path; // borrowed; must outlive the fetch
    uint8_t* buf; // growable body buffer (pd->system->realloc)
    size_t len;
    size_t cap;
    int complete; // request-complete callback fired
} NetImage;

// Starts fetching http://server:port/path into `img` (any previous result
// is released). Asks the OS for permission on first use of the server.
void netimg_fetch(NetImage* img, PlaydateAPI* pd, const char* server, int port, const char* path);

// Pump once per frame: drains available bytes and decodes when complete.
void netimg_poll(NetImage* img);

// Releases the connection, buffer, and bitmap; leaves the struct reusable.
void netimg_free(NetImage* img);

#endif // NETIMG_H
