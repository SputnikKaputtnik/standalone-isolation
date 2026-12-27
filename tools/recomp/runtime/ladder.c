// The game's ladders are one prefab in all of its levels, ARCHETYPES\TRAVERSAL\LADDER_SCALABLE: used by a button, they have an animation carry her. Here her hands do
// (src/viewer/ladder.h): she is put where they have her, and falls by the game's own rules once they let go. docs/SCENE.md, "Ladders".
#include "ladder.h"
#include "own_view.h"
#include "terminal.h"
#include <math.h>
#include <string.h>

#define AT(type, address) (*(type*)(uintptr_t)(address))
enum { USES = 0x4024C60, COUNT = 1024, SIZE = 0xB0 };
enum { CROUCH = 0xC14390, STAND = 0xC14410 };
enum { FOOT_ICON = (int)0xA66736D8, TOP_ICON = (int)0xAC4C0267 };
static uint64_t (*call)(uint64_t, const uint64_t[8]);
void ladder_begin(uint64_t (*how)(uint64_t, const uint64_t[8])) { call = how; }

int is_ladder(uint64_t record) { const uint32_t is = AT(uint32_t, record + 0x58); return is == (uint32_t)FOOT_ICON || is == (uint32_t)TOP_ICON; }
LiveLadder ladder_near(const float at[3]) {
    LiveLadder l = {0};
    const uint64_t uses = AT(uint64_t, USES);
    float least = 3; // metres over the floor; from its foot as from its top, which only the level's own things tell
    if (uses && own_first_person()) for (int i = 0; i < COUNT; i++) {
        const uint64_t r = uses + 0x78 + SIZE * (uint64_t)i;
        if (!(AT(uint8_t, r + 0xA6) & 4) || !is_ladder(r)) continue;
        const float* const foot = (const float*)(uintptr_t)(r + 0x40);
        const float x = foot[0] - at[0], z = foot[2] - at[2], off = sqrtf(x * x + z * z);
        if (off >= least || at[1] < foot[1] - 1 || at[1] > foot[1] + 18) continue;
        least = off, l.is = (uint32_t)i + 1, memcpy(l.foot, foot, 12), l.may = 0;
    }
    // (It has a record for each of its ends, and either may be the one that can be used now.)
    if (l.is) for (int i = 0; i < COUNT; i++) {
        const uint64_t r = uses + 0x78 + SIZE * (uint64_t)i;
        if ((AT(uint8_t, r + 0xA6) & 7) == 7 && is_ladder(r) && !memcmp((const void*)(uintptr_t)(r + 0x40), l.foot, 12)) l.may = 1;
    }
    return l;
}

static const float kMost = .3f; // metres in a step
float ladder_step(const LiveHead* h, uint64_t player, float by[2], int* led) {
    const float* const body = (const float*)(uintptr_t)(player + 0x70);
    *led = 0;
    if (!h->climbs || !call) return 0;
    const int crouched = AT(uint8_t, player + 0x2B3);
    if (crouched != (h->climbs == 2)) call(crouched ? STAND : CROUCH, (const uint64_t[8]){player});
    if (!she_floats(player)) return 0;
    float to[3];
    for (int k = 0; k < 3; k++) to[k] = h->climb[k] - body[k];
    const float far = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]), share = far > kMost ? kMost / far : 1;
    by[0] = to[0] * share, by[1] = to[2] * share, *led = 1;
    return to[1] * share;
}
