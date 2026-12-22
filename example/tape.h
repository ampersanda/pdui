// Records what the Playdate plays, and prints it over USB as hex, because the
// console has no way to hear the Playdate. docs/record.py and docs/film.py
// read it.

#ifndef TAPE_H
#define TAPE_H

#include "pd_api.h"

void tape_init(PlaydateAPI* pd, float seconds); // the longest recording
void tape_start(float seconds);
int tape_is_full(void); // recorded all of it
int tape_send(void); // call each frame once full; returns 1 when all is sent

#ifdef PDUI_DUMP
const int16_t* tape_samples(int* count); // the recording, in the Simulator
#endif

#endif
