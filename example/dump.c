#include "dump.h"

#include <string.h>

static SDFile* file;
static char open_name[64];

static SDFile* file_for(PlaydateAPI* pd, const char* name) {
    if (file != NULL && strcmp(open_name, name) == 0)
        return file;

    if (file != NULL)
        pd->file->close(file);
    strncpy(open_name, name, sizeof(open_name) - 1);
    file = pd->file->open(name, kFileWrite);

    return file;
}

void dump_frame(PlaydateAPI* pd, const char* name, float t) {
    SDFile* f = file_for(pd, name);
    pd->file->write(f, &t, sizeof(t));
    pd->file->write(f, pd->graphics->getFrame(), LCD_ROWSIZE * LCD_ROWS);
}

void dump_bytes(PlaydateAPI* pd, const char* name, const void* data, int size) {
    pd->file->write(file_for(pd, name), data, (unsigned int)size);
}

int dump_read(PlaydateAPI* pd, const char* name, char* out, int size) {
    SDFile* f = pd->file->open(name, kFileReadData);
    int n = (f != NULL) ? pd->file->read(f, out, (unsigned int)size - 1) : 0;

    if (f != NULL)
        pd->file->close(f);
    out[n > 0 ? n : 0] = '\0';

    return n;
}

void dump_done(PlaydateAPI* pd) {
    if (file != NULL)
        pd->file->close(file);
    file = NULL;
    SDFile* f = pd->file->open("done", kFileWrite);
    pd->file->write(f, "done", 4);
    pd->file->close(f);
}
