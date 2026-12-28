// For work on the PC alone (pc_own.c): the films that monitors, terminals and keypads show, which quest_ui.c gives the viewer on the headset. With ISO_FILMS=1 what is drawn
// into their textures is drawn, though nothing else is; and each that has changed goes to a file beside the live socket, <path>.film.<0..7>, that the viewer's side looks for (pc_live.c).
#define _GNU_SOURCE
#include "pc_own.h"
#include "scene.h"
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static LiveFilm wanted[PC_FILMS];
static int count;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void films_in(const LiveFilm* films, int n) {
    pthread_mutex_lock(&lock);
    count = n < PC_FILMS ? n : PC_FILMS, memcpy(wanted, films, (size_t)count * sizeof *films);
    pthread_mutex_unlock(&lock);
}
void pc_films_begin(void) { if (getenv("ISO_FILMS") && getenv("ISO_LIVE")) scene_films = films_in; }

static void* (*proc)(const char*);
static void* gl(const char* name) {
    if (!proc) proc = (void* (*)(const char*))dlsym(RTLD_NEXT, "SDL_GL_GetProcAddress");
    return proc(name);
}
// What is drawn into may be a view of the texture that the scene tells of, or the other way round.
enum { VIEWS = 1 << 16 };
static uint32_t of[VIEWS];
static void (*real_view)(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
static void view(unsigned name, unsigned target, unsigned from, unsigned format, unsigned level, unsigned levels, unsigned layer, unsigned layers) {
    if (name < VIEWS) of[name] = from;
    real_view(name, target, from, format, level, levels, layer, layers);
}
void* pc_films_view(void* real) { *(void**)&real_view = real; return (void*)view; }
static uint32_t whole_of(uint32_t name) { return name < VIEWS && of[name] ? of[name] : name; }

static struct Shown { LiveFilm is; int drawn; uint8_t* last; int width, height; } shown[PC_FILMS];
int pc_film_drawn(void) { // (on the thread that draws, as something is to be: is it into a film's?)
    static void (*get)(unsigned, int*), (*attached)(unsigned, unsigned, unsigned, int*);
    if (!scene_films) return 0;
    if (!get) *(void**)&get = gl("glGetIntegerv"), *(void**)&attached = gl("glGetFramebufferAttachmentParameteriv");
    int target = 0, kind = 0, name = 0, is = 0;
    get(0x8CA6, &target);
    if (target) attached(0x8CA9, 0x8CE0, 0x8CD0, &kind);
    if (kind != 0x1702) return 0;
    attached(0x8CA9, 0x8CE0, 0x8CD1, &name);
    pthread_mutex_lock(&lock);
    for (int i = 0; i < count; i++) if (whole_of(wanted[i].texture) == whole_of((uint32_t)name)) {
        int k = 0, none = -1;
        while (k < PC_FILMS && memcmp(&shown[k].is, &wanted[i], sizeof *wanted)) { if (!shown[k].is.texture && none < 0) none = k; k++; }
        if (k == PC_FILMS && none >= 0) shown[k = none].is = wanted[i];
        if (k < PC_FILMS) shown[k].drawn = 1, is = 1;
    }
    pthread_mutex_unlock(&lock);
    return is;
}
void pc_films_done(void) { // (a frame is)
    static void (*level)(unsigned, int, unsigned, int*), (*image)(unsigned, int, unsigned, unsigned, int, void*), (*bind)(unsigned, unsigned), (*get)(unsigned, int*);
    static unsigned long turn;
    if (!scene_films) return;
    if (!level) *(void**)&level = gl("glGetTextureLevelParameteriv"), *(void**)&image = gl("glGetTextureImage"), *(void**)&bind = gl("glBindBuffer"), *(void**)&get = gl("glGetIntegerv");
    turn++;
    for (int i = 0; i < PC_FILMS; i++) {
        struct Shown* const s = &shown[i];
        if (!s->is.texture) continue;
        int now = 0;
        pthread_mutex_lock(&lock);
        for (int k = 0; k < count; k++) now |= !memcmp(&wanted[k], &s->is, sizeof *wanted);
        pthread_mutex_unlock(&lock);
        PcFilm f = {s->is, 0, 0};
        uint8_t* p = NULL;
        if (now) {
            if (!s->drawn || turn % 4) continue;
            s->drawn = 0;
            int pack = 0;
            level(whole_of(s->is.texture), 0, 0x1000, &f.width), level(whole_of(s->is.texture), 0, 0x1001, &f.height);
            const size_t bytes = (size_t)f.width * (size_t)f.height * 4;
            if (!bytes || bytes > 1 << 24 || !(p = malloc(bytes))) continue;
            get(0x88ED, &pack), bind(0x88EB, 0), image(whole_of(s->is.texture), 0, 0x1908, 0x1401, (int)bytes, p), bind(0x88EB, (unsigned)pack);
            if (s->last && s->width == f.width && s->height == f.height && !memcmp(s->last, p, bytes)) { free(p); continue; }
            free(s->last), s->last = p, s->width = f.width, s->height = f.height;
        }
        char to[512], soon[520];
        snprintf(to, sizeof to, "%s.film.%d", getenv("ISO_LIVE"), i), snprintf(soon, sizeof soon, "%s.new", to);
        FILE* const file = fopen(soon, "wb");
        if (file) fwrite(&f, sizeof f, 1, file), p ? fwrite(p, 4, (size_t)f.width * (size_t)f.height, file) : 0, fclose(file), rename(soon, to);
        if (!now) free(s->last), memset(s, 0, sizeof *s);
    }
}
__attribute__((visibility("default"))) void SDL_GL_SwapWindow(void* window) {
    static void (*real)(void*);
    if (!real) *(void**)&real = dlsym(RTLD_NEXT, "SDL_GL_SwapWindow");
    pc_films_done();
    real(window);
}
