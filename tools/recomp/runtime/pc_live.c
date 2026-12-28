// libgame.so on the PC: what the viewer's GameHost loads (src/viewer/game_host.cpp), with the game in a process of its own (pc_own.c), which is waited
// for at <the folder of libraries>/live. Start it once the viewer says so: ISO_LIVE=<that path>, tools/recomp/run_pc.sh.
#include "pc_own.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#define OUT __attribute__((visibility("default")))
static int game = -1;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void says(const PcSays* what) {
    pthread_mutex_lock(&lock);
    if (game >= 0) (void)!send(game, what, sizeof *what, MSG_NOSIGNAL);
    pthread_mutex_unlock(&lock);
}
OUT void game_head(const LiveHead* head) { PcSays s = {.kind = PC_HEAD}; s.is.head = *head, says(&s); }
OUT void game_jump(const char* level, const char* start) { PcSays s = {.kind = PC_JUMP}; snprintf(s.is.names[0], 64, "%s", level), snprintf(s.is.names[1], 64, "%s", start), says(&s); }
OUT void game_sound(const char* event) { PcSays s = {.kind = PC_SOUND}; snprintf(s.is.names[0], 64, "%s", event), says(&s); }
OUT void player_pad(const int16_t* axes, uint32_t buttons) { // (told as it changes alone)
    static PcSays last;
    PcSays s = {.kind = PC_PAD};
    memcpy(s.is.pad.axes, axes, sizeof s.is.pad.axes), s.is.pad.buttons = buttons;
    if (memcmp(&s, &last, sizeof s)) last = s, says(&s);
}
static int all_of(void* data, size_t size) {
    for (char* p = data; size;) { const ssize_t n = recv(game, p, size, 0); if (n <= 0) return 0; p += n, size -= (size_t)n; }
    return 1;
}
// The films' pictures, as pc_films.c leaves them.
static void (*film_shown)(const LiveFilm*, int, int, const uint8_t*);
OUT void player_films(void (*to)(const LiveFilm*, int, int, const uint8_t*)) { film_shown = to; }
static void films(const char* live) {
    static struct timespec seen[PC_FILMS];
    for (int i = 0; film_shown && i < PC_FILMS; i++) {
        char at[512];
        struct stat is;
        snprintf(at, sizeof at, "%s.film.%d", live, i);
        if (stat(at, &is) || !memcmp(&is.st_mtim, &seen[i], sizeof seen[i])) continue;
        seen[i] = is.st_mtim;
        FILE* const f = fopen(at, "rb");
        PcFilm film;
        if (f && fread(&film, sizeof film, 1, f) == 1 && film.width >= 0 && film.height >= 0 && film.width <= 4096 && film.height <= 4096) {
            const size_t bytes = (size_t)film.width * (size_t)film.height * 4;
            uint8_t* const p = bytes ? malloc(bytes) : NULL;
            if (!bytes || (p && fread(p, 1, bytes, f) == bytes)) film_shown(&film.is, film.width, film.height, p);
            free(p);
        }
        if (f) fclose(f);
    }
}
OUT int game_run(int count, char** given, void (*to)(const LiveFrame*, const LiveLists*)) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    if (count < 2 || snprintf(at.sun_path, sizeof at.sun_path, "%s/live", given[1]) >= (int)sizeof at.sun_path) return 2;
    unlink(at.sun_path);
    for (int i = 0; i < PC_FILMS; i++) { char film[512]; snprintf(film, sizeof film, "%s.film.%d", at.sun_path, i), unlink(film); } // (of a game before)
    const int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0 || bind(s, (struct sockaddr*)&at, sizeof at) || listen(s, 1)) return perror("live"), 1;
    fprintf(stderr, "live: waiting for the game at %s\n", at.sun_path);
    const int one = accept(s, NULL, NULL);
    pthread_mutex_lock(&lock), game = one, pthread_mutex_unlock(&lock);
    fprintf(stderr, "live: the game is there\n");
    static struct { void* at; size_t size; } lists[6];
    for (LiveFrame f; all_of(&f, sizeof f);) {
        const size_t sizes[6] = {f.changed * sizeof(LiveObject), f.removed * sizeof(uint64_t), f.bones * 48ul, f.parts * sizeof(LivePart), f.clouds * sizeof(LiveCloud), f.puffs * sizeof(LivePuff)};
        for (int i = 0; i < 6; i++) {
            if (sizes[i] > lists[i].size && !(lists[i].at = realloc(lists[i].at, lists[i].size = sizes[i]))) return 1;
            if (sizes[i] && !all_of(lists[i].at, sizes[i])) return 1;
        }
        const LiveLists l = {lists[0].at, lists[1].at, lists[2].at, lists[3].at, lists[4].at, lists[5].at};
        to(&f, &l);
        films(at.sun_path);
    }
    return 0;
}
