// How the game's frames lie in time, said every five seconds: it waits for the headset's word, works to where the scene is handed over, and works on to its end.
// One that begins with no wait began late: the one before it had taken all the time there was.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static struct { double ends, begins, scene, said, waited, to_scene, most_to_scene, whole, most_whole, paused; int frames, late, long_; } times_;
static double times_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
// Before the wait, and after it; `paused`: how long the main thread has waited for its own others by now, ms.
static void times_end(double paused) {
    const double now = times_now(), whole = now - times_.begins;
    static double paused_before;
    times_.ends = now;
    if (times_.begins > 0 && whole < 1000) {
        times_.whole += whole, times_.frames++, times_.long_ += whole > 27.8, times_.paused += paused - paused_before;
        if (whole > times_.most_whole) times_.most_whole = whole;
    }
    paused_before = paused;
    if (now - times_.said < 5000) return;
    if (times_.said > 0 && times_.frames)
        dprintf(2, "frame: %d, each works %.1f ms (at most %.1f; %d over 27.8), of it %.1f waiting for its own threads; the scene is there after %.1f (at most %.1f); waits %.1f for the headset; %d began late\n",
                times_.frames, times_.whole / times_.frames, times_.most_whole, times_.long_, times_.paused / times_.frames, times_.to_scene / times_.frames, times_.most_to_scene, times_.waited / times_.frames, times_.late);
    times_.said = now, times_.waited = times_.to_scene = times_.most_to_scene = times_.whole = times_.most_whole = times_.paused = 0, times_.frames = times_.late = times_.long_ = 0;
}
static void times_begin(void) {
    times_.begins = times_now();
    const double waited = times_.begins - times_.ends;
    times_.waited += waited, times_.late += waited < 0.2;
}
static void times_scene(void) {
    const double to = times_now() - times_.begins;
    if (times_.begins <= 0 || to > 1000) return;
    times_.to_scene += to;
    if (to > times_.most_to_scene) times_.most_to_scene = to;
}
