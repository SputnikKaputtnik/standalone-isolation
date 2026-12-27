#pragma once
// The game's wheel seen by itself, before a hand (src/viewer/wheel.h). Round it the game lays a dark, lines and a frame over its whole picture: some ten draws that begin in the
// same frame as the wheel. From before the game is asked for its wheel until it has faded, nothing but the wheel's own picture goes onto the finished one; and it is
// not to be shown before two whole frames in a row had it so: the headset may still have the picture before the last.
#include <stdint.h>

typedef struct {
    int up, seen;    // a hand has it; two frames had it by itself since
    int64_t until;   // milliseconds: and so long after, as it fades
    int here, in_row; // the frame being drawn has it; frames in a row that had
} WheelAlone;
enum { WHEEL_FADES = 350 };

// On the viewer's thread: `up`: a hand has it (once a frame, or as that changes).
static inline void wheel_up(WheelAlone* w, int up, int64_t now) {
    if (up) __atomic_store_n(&w->until, now + WHEEL_FADES, __ATOMIC_RELAXED);
    if (up == __atomic_load_n(&w->up, __ATOMIC_RELAXED)) return;
    __atomic_store_n(&w->seen, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&w->up, up, __ATOMIC_RELEASE);
}
static inline int wheel_seen(const WheelAlone* w) { return __atomic_load_n(&w->seen, __ATOMIC_ACQUIRE); }
// On the thread that draws: whether what is drawn onto the finished picture goes there. is_wheel: it is the wheel's own picture.
static inline int wheel_lets(WheelAlone* w, int is_wheel, int64_t now) {
    if (is_wheel) w->here = 1;
    return is_wheel || (!__atomic_load_n(&w->up, __ATOMIC_ACQUIRE) && now >= __atomic_load_n(&w->until, __ATOMIC_RELAXED));
}
static inline void wheel_frame_done(WheelAlone* w) { // it has gone to the headset
    const int up = __atomic_load_n(&w->up, __ATOMIC_ACQUIRE);
    w->in_row = up && w->here ? w->in_row + 1 : 0, w->here = 0;
    if (w->in_row >= 2) __atomic_store_n(&w->seen, 1, __ATOMIC_RELEASE);
}
