// The game's OpenGL thread asks for its next command up to 100,000 times in a row (sem_trywait, its only use in the game) before it sleeps: some 470,000 times a
// frame for about 1,100 commands. On a PC that is a core nobody misses. On the Quest it was 15 to 17 ms of one a frame, beside a main thread that has not enough.
// Here it looks for a short while, as the main thread waits for its answer to many of them, and then sleeps until there is one.
//   ISO_PATIENCE=<us>: for so long (0: as the game has it)
#pragma once
#include <errno.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

static int patient_trywait(sem_t* s) {
    static __thread int64_t since; // it has had nothing since then; 0: it had something
    static int64_t longest = -1;
    if (longest < 0) longest = getenv("ISO_PATIENCE") ? atoll(getenv("ISO_PATIENCE")) * 1000 : 100000;
    if (!sem_trywait(s)) { since = 0; return 0; }
    if (!longest) return -1;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    const int64_t now = t.tv_sec * 1000000000ll + t.tv_nsec;
    if (!since) since = now;
    if (now - since < longest) return -1;
    while (sem_wait(s)) if (errno != EINTR) return -1;
    since = 0;
    return 0;
}
