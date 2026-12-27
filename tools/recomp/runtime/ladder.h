#pragma once
#include "../../../src/scene/live.h"
// Ladders, climbed hand over hand (src/viewer/ladder.h): docs/SCENE.md, "Ladders".
int is_ladder(uint64_t record);           // of what can be used: at a ladder's foot, or at its top
LiveLadder ladder_near(const float at[3]); // the nearest
// Before she is moved: she goes where the hands have her. How far up, metres (0 and `led` 0: she is not on one); by: her step over the floor, set to what it is to be.
float ladder_step(const LiveHead* h, uint64_t player, float by[2], int* led);
void ladder_begin(uint64_t (*call)(uint64_t to, const uint64_t with[8]));
