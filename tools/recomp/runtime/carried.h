#pragma once
#include "../../../src/scene/live.h"
void carried_begin(uint64_t (*how)(uint64_t, const uint64_t[8]), void (*floats)(float, float)); // floats: the first two of the next call
void carried_step(const LiveHead* head); // once a frame, by the game's own thread, as she is in control
LiveHeld carried_now(void);
uint32_t wheel_now(void); // LiveFrame::wheel
void wheel_says(void), wheel_said(void); // around the interface's 0xD06D70: what its film would have done
void health_shown(void), health_hidden(void); // around the interface's 0xCD8AA0 and 0xCD8AE0: no bar of her health (after wheel_begin)
void wheel_begin(uint64_t (*first)(void)); // guest_first
