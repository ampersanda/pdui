// netimg — async HTTP image loader (see netimg.h).

#include "netimg.h"

#include <string.h>

// P1B header: 'P' '1' 'B' 0, u16 LE width, u16 LE height.
#define P1B_HEADER 8

static void netimg_fail(NetImage* img, PDNetErr err) {
    img->state = NETIMG_ERROR;
    img->err = err;
    if (img->conn != NULL) {
        img->pd->network->http->close(img->conn);
        img->pd->network->http->release(img->conn);
        img->conn = NULL;
    }
}

static void netimg_decode(NetImage* img) {
    const uint8_t* b = img->buf;
    if (img->len < P1B_HEADER || b[0] != 'P' || b[1] != '1' || b[2] != 'B' || b[3] != 0) {
        netimg_fail(img, NET_BAD_RESPONSE);
        return;
    }
    int w = b[4] | (b[5] << 8);
    int h = b[6] | (b[7] << 8);
    size_t src_rowbytes = (size_t)((w + 7) / 8);
    if (w <= 0 || h <= 0 || img->len < P1B_HEADER + src_rowbytes * (size_t)h) {
        netimg_fail(img, NET_BAD_RESPONSE);
        return;
    }
    LCDBitmap* bmp = img->pd->graphics->newBitmap(w, h, kColorBlack);
    if (bmp == NULL) {
        netimg_fail(img, NET_BAD_RESPONSE);
        return;
    }
    int bw = 0, bh = 0, rowbytes = 0;
    uint8_t* data = NULL;
    img->pd->graphics->getBitmapData(bmp, &bw, &bh, &rowbytes, NULL, &data);
    for (int row = 0; row < h; row++)
        memcpy(data + (size_t)row * (size_t)rowbytes, b + P1B_HEADER + (size_t)row * src_rowbytes,
            src_rowbytes);
    img->bitmap = bmp;
    img->state = NETIMG_DONE;
}

static void netimg_start(NetImage* img) {
    const struct playdate_http* http = img->pd->network->http;
    img->conn = http->newConnection(img->server, img->port, false);
    if (img->conn == NULL) {
        netimg_fail(img, NET_NO_DEVICE);
        return;
    }
    http->setUserdata(img->conn, img);
    http->setConnectTimeout(img->conn, 5000);
    PDNetErr err = http->get(img->conn, img->path, NULL, 0);
    if (err != NET_OK) {
        netimg_fail(img, err);
        return;
    }
    img->state = NETIMG_LOADING;
}

static void netimg_access_cb(bool allowed, void* userdata) {
    NetImage* img = (NetImage*)userdata;
    if (!allowed) {
        netimg_fail(img, NET_NOT_CONNECTED_TO_AP);
        return;
    }
    netimg_start(img);
}

void netimg_fetch(NetImage* img, PlaydateAPI* pd, const char* server, int port, const char* path) {
    netimg_free(img);
    img->pd = pd;
    img->server = server;
    img->port = port;
    img->path = path;
    img->err = NET_OK;
    img->http_status = 0;
    img->read = 0;
    img->total = 0;
    img->complete = 0;

    enum accessReply reply = pd->network->http->requestAccess(
        server, port, false, "Load a demo image for the pui toolkit.", netimg_access_cb, img);
    if (reply == kAccessAllow)
        netimg_start(img);
    else if (reply == kAccessDeny)
        netimg_fail(img, NET_NOT_CONNECTED_TO_AP);
    else
        img->state = NETIMG_ASKING; // kAccessAsk: netimg_access_cb decides
}

void netimg_poll(NetImage* img) {
    if (img->state != NETIMG_LOADING || img->conn == NULL)
        return;
    const struct playdate_http* http = img->pd->network->http;

    PDNetErr err = http->getError(img->conn);
    if (err != NET_OK && err != NET_CONNECTION_CLOSED) {
        netimg_fail(img, err);
        return;
    }
    img->http_status = http->getResponseStatus(img->conn);
    http->getProgress(img->conn, &img->read, &img->total);

    // Drain whatever arrived this frame into the growable buffer.
    size_t avail;
    while ((avail = http->getBytesAvailable(img->conn)) > 0) {
        if (img->len + avail > img->cap) {
            size_t cap = (img->cap == 0) ? 4096 : img->cap * 2;
            while (cap < img->len + avail)
                cap *= 2;
            uint8_t* grown = img->pd->system->realloc(img->buf, cap);
            if (grown == NULL) {
                netimg_fail(img, NET_READ_OVERFLOW);
                return;
            }
            img->buf = grown;
            img->cap = cap;
        }
        int got = http->read(img->conn, img->buf + img->len, (unsigned int)avail);
        if (got < 0) {
            netimg_fail(img, (PDNetErr)got);
            return;
        }
        if (got == 0)
            break;
        img->len += (size_t)got;
    }

    // Finished when the whole body is here (Content-Length reached) or the
    // server closed the connection after sending it.
    int done = (img->total > 0 && img->read >= img->total && img->len > 0)
        || (err == NET_CONNECTION_CLOSED && img->len > 0);
    if (done) {
        if (img->http_status != 200) {
            netimg_fail(img, NET_ERROR_RESPONSE);
            return;
        }
        netimg_decode(img);
        http->close(img->conn);
        http->release(img->conn);
        img->conn = NULL;
    }
}

void netimg_free(NetImage* img) {
    if (img->conn != NULL) {
        img->pd->network->http->close(img->conn);
        img->pd->network->http->release(img->conn);
        img->conn = NULL;
    }
    if (img->buf != NULL) {
        img->pd->system->realloc(img->buf, 0);
        img->buf = NULL;
    }
    img->len = 0;
    img->cap = 0;
    if (img->bitmap != NULL) {
        img->pd->graphics->freeBitmap(img->bitmap);
        img->bitmap = NULL;
    }
    img->state = NETIMG_IDLE;
}
