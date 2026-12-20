// Loads an image over HTTP, like Flutter's Image.network.
//
// The SDK has no PNG decoder, so this reads "P1B", made by
// scripts/gen_netimg.py: the magic "P1B\0", width and height as little-endian
// uint16, then rows packed MSB first, 1 = white.
//
// Zero-initialize a NetImage, call netimg_fetch once and netimg_poll every
// frame, and build the tree from `state`.

#ifndef NETIMG_H
#define NETIMG_H

#include "pd_api.h"

typedef enum {
    NETIMG_IDLE,
    NETIMG_ASKING, // waiting for the user to allow network access
    NETIMG_LOADING,
    NETIMG_DONE, // `bitmap` is set
    NETIMG_ERROR, // see `err` and `http_status`
} NetImgState;

typedef struct {
    NetImgState state;
    LCDBitmap* bitmap; // freed by netimg_free and the next fetch
    PDNetErr err;
    int http_status;
    int read; // body bytes so far
    int total; // 0 when unknown

    // Private
    PlaydateAPI* pd;
    HTTPConnection* conn;
    const char* server;
    int port;
    const char* path;
    uint8_t* buf;
    size_t len;
    size_t cap;
} NetImage;

// Fetches http://server:port/path. The system asks the player for permission
// the first time. `server` and `path` must outlive the fetch.
void netimg_fetch(NetImage* img, PlaydateAPI* pd, const char* server, int port, const char* path);

void netimg_poll(NetImage* img);

// The struct can be used again afterwards.
void netimg_free(NetImage* img);

#endif // NETIMG_H
