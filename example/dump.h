// Simulator-only frame dump for docs/sim_capture.py, built with -DPDUI_DUMP=ON.
// Each frame goes to the game's Data folder as its time (a float) followed by
// the 52 x 240 bytes of the screen. Stands in for docs/capture.py and
// docs/film.py when no Playdate is connected.

#ifndef DUMP_H
#define DUMP_H

#include "pd_api.h"

void dump_frame(PlaydateAPI* pd, const char* name, float t); // after drawing
void dump_bytes(PlaydateAPI* pd, const char* name, const void* data, int size);
int dump_read(PlaydateAPI* pd, const char* name, char* out, int size); // a text file
void dump_done(PlaydateAPI* pd); // writes "done"

#endif
