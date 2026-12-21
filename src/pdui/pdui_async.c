// Snapshots, the async builder, permissions and HTTP fetches.

#include "pdui_internal.h"

#include <stdio.h>

#define PDUI_FETCH_MAX_SIZE (64 * 1024) // bytes, when the game sets none
#define PDUI_FETCH_TIMEOUT 15000 // ms, to reach the server

// NET_CONNECTION_CLOSED is -18 in the SDK header, but -19 in its docs.
#define PDUI_NET_CLOSED(error) ((error) == NET_CONNECTION_CLOSED || (int)(error) == -19)

// ---------------------------------------------------------------------------
// Snapshots
// ---------------------------------------------------------------------------

void pdui_snapshot_set(PduiSnapshot* snapshot, const void* data) {
    snapshot->state = PDUI_ASYNC_DATA;
    snapshot->data = data;
    snapshot->error = NULL;
}

void pdui_snapshot_fail(PduiSnapshot* snapshot, const char* error) {
    snapshot->state = PDUI_ASYNC_ERROR;
    snapshot->error = error;
}

PduiWidget* pdui_async_builder(
    PduiArena* arena, const PduiSnapshot* snapshot, PduiAsyncBuilderFn fn, void* userdata) {
    static const PduiSnapshot waiting; // zeroed

    return (fn != NULL) ? fn(arena, (snapshot != NULL) ? snapshot : &waiting, userdata) : NULL;
}

// ---------------------------------------------------------------------------
// Permissions
// ---------------------------------------------------------------------------

static void pdui_permission_answered(bool allowed, void* userdata) {
    *(PduiPermission*)userdata = allowed ? PDUI_PERMISSION_GRANTED : PDUI_PERMISSION_DENIED;
}

// The callback may run before the request returns, so only a final reply counts.
static void pdui_permission_reply(PduiPermission* permission, enum accessReply reply) {
    if (reply != kAccessAsk)
        pdui_permission_answered(reply == kAccessAllow, permission);
}

void pdui_request_network(PduiPermission* permission, const char* server, const char* purpose) {
    if (pdui_pd == NULL || *permission == PDUI_PERMISSION_ASKING)
        return;
    *permission = PDUI_PERMISSION_ASKING;
    pdui_permission_reply(permission,
        pdui_pd->network->http->requestAccess(
            server, 443, true, purpose, pdui_permission_answered, permission));
}

void pdui_request_microphone(PduiPermission* permission, const char* purpose) {
    if (pdui_pd == NULL || *permission == PDUI_PERMISSION_ASKING)
        return;
    *permission = PDUI_PERMISSION_ASKING;
    pdui_permission_reply(permission,
        pdui_pd->sound->requestMicAccess(purpose, pdui_permission_answered, permission));
}

// ---------------------------------------------------------------------------
// Fetch
// ---------------------------------------------------------------------------

static void* pdui_resize(void* memory, size_t size) {
    return pdui_pd->system->realloc(memory, size);
}

static void pdui_release(void* memory) {
    if (memory != NULL)
        pdui_resize(memory, 0);
}

// Ends the request. NULL `error` = the whole body is in `body`.
static void pdui_fetch_finish(PduiFetch* f, const char* error) {
    if (!f->loading)
        return; // closing calls back once more
    f->loading = 0;

    if (f->connection != NULL)
        pdui_pd->network->http->close(f->connection);

    if (error != NULL) {
        pdui_release(f->body);
        pdui_snapshot_fail(&f->snapshot, error);
    } else {
        pdui_release(f->data);
        f->data = f->body;
        f->size = f->received;
        pdui_snapshot_set(&f->snapshot, f->data);
    }
    f->body = NULL;
}

static void pdui_fetch_fail_with(PduiFetch* f, const char* what, int code) {
    snprintf(f->message, sizeof(f->message), "%s %d", what, code);
    pdui_fetch_finish(f, f->message);
}

static void pdui_fetch_net_error(PduiFetch* f, PDNetErr error) {
    if (error == NET_NOT_CONNECTED_TO_AP || error == NET_NO_DEVICE)
        pdui_fetch_finish(f, "No Wi-Fi");
    else
        pdui_fetch_fail_with(f, "Network error", error);
}

static void pdui_fetch_read(HTTPConnection* connection) {
    const struct playdate_http* http = pdui_pd->network->http;
    PduiFetch* f = http->getUserdata(connection);
    int limit = (f->max_size > 0) ? f->max_size : PDUI_FETCH_MAX_SIZE;
    size_t available;
    while (f->loading && (available = http->getBytesAvailable(connection)) > 0) {
        if (available > (size_t)(limit - f->received)) {
            pdui_fetch_finish(f, "Response too large");
            return;
        }
        char* body = pdui_resize(f->body, (size_t)f->received + available + 1);

        if (body == NULL) {
            pdui_fetch_finish(f, "Out of memory");
            return;
        }
        f->body = body;
        int n = http->read(connection, body + f->received, (unsigned int)available);

        if (n < 0)
            pdui_fetch_net_error(f, (PDNetErr)n);

        if (n <= 0)
            return; // 0 = nothing yet, or only the end of a chunked response
        f->received += n;
        body[f->received] = '\0';
    }
}

// The request is complete, has timed out, or the server closed the connection.
static void pdui_fetch_end(HTTPConnection* connection) {
    const struct playdate_http* http = pdui_pd->network->http;
    PduiFetch* f = http->getUserdata(connection);
    pdui_fetch_read(connection);

    if (!f->loading)
        return;
    int status = http->getResponseStatus(connection);
    PDNetErr error = http->getError(connection);
    int read = 0;
    int total = 0; // stays 0 when the server does not say
    http->getProgress(connection, &read, &total);
    int cut_short = (total > 0) ? f->received < total : error != NET_OK && !PDUI_NET_CLOSED(error);

    if (status == 0 || (status >= 200 && status <= 299 && cut_short)) {
        pdui_fetch_net_error(f, error);
        return;
    }

    if (status < 200 || status > 299) {
        pdui_fetch_fail_with(f, "HTTP", status);
        return;
    }

    if (f->body == NULL)
        f->body = pdui_resize(NULL, 1);

    if (f->body != NULL)
        f->body[f->received] = '\0';
    pdui_fetch_finish(f, (f->body != NULL) ? NULL : "Out of memory");
}

static void pdui_fetch_start(bool allowed, void* userdata) {
    PduiFetch* f = userdata;

    if (!f->loading || f->connection != NULL)
        return; // canceled, or started by an earlier answer

    if (!allowed) {
        pdui_fetch_finish(f, "Permission denied");
        return;
    }
    const struct playdate_http* http = pdui_pd->network->http;
    f->connection = http->newConnection(f->server, 443, true);

    if (f->connection == NULL) {
        pdui_fetch_finish(f, "Could not connect");
        return;
    }
    http->setUserdata(f->connection, f);
    http->setConnectTimeout(f->connection, PDUI_FETCH_TIMEOUT);
    http->setResponseCallback(f->connection, pdui_fetch_read);
    http->setRequestCompleteCallback(f->connection, pdui_fetch_end);
    http->setConnectionClosedCallback(f->connection, pdui_fetch_end);
    PDNetErr error = http->get(f->connection, f->path, NULL, 0);

    if (error != NET_OK)
        pdui_fetch_net_error(f, error);
}

// Not from a connection's own callback, where the SDK still uses the connection.
static void pdui_fetch_stop(PduiFetch* f) {
    int open = f->loading;
    f->loading = 0;

    if (f->connection != NULL) {
        if (open)
            pdui_pd->network->http->close(f->connection);
        pdui_pd->network->http->release(f->connection);
        f->connection = NULL;
    }
    pdui_release(f->body);
    f->body = NULL;
    f->received = 0;
}

void pdui_fetch(PduiFetch* fetch, const char* server, const char* path) {
    if (pdui_pd == NULL)
        return;
    pdui_fetch_stop(fetch);
    fetch->server = server;
    fetch->path = path;
    fetch->loading = 1;
    fetch->snapshot.state = PDUI_ASYNC_WAITING;
    fetch->snapshot.error = NULL;
    enum accessReply reply = pdui_pd->network->http->requestAccess(
        server, 443, true, fetch->purpose, pdui_fetch_start, fetch);

    if (reply != kAccessAsk)
        pdui_fetch_start(reply == kAccessAllow, fetch);
}

void pdui_fetch_free(PduiFetch* fetch) {
    if (pdui_pd == NULL)
        return;
    pdui_fetch_stop(fetch);
    pdui_release(fetch->data);
    fetch->data = NULL;
    fetch->size = 0;
    fetch->snapshot = (PduiSnapshot){ 0 };
}
