#pragma once
#include <stdint.h>
// Where the radios are, in all of the game's levels: one prefab (AYZ\_PROPS_\DYNAMIC\HABITATION\BOOMBOX), and a record's +0x5C for the icon of each. That is made of the numbers of
// the entities it is in, from the level down (docs/SCENE.md, "Buttons for a finger"). In order.
static const uint32_t radios[] = {
    0x0D983926, 0x0DAFE007, 0x0EBFC67A, 0x11EA5B22, 0x14D8828F, 0x174B2C81, 0x1AA8340A, 0x2181DD81, 0x22B68CBF, 0x23BAC233,
    0x298FBB05, 0x29D0CB04, 0x2A6CB84E, 0x30560923, 0x316E6808, 0x39DAD2CA, 0x40C6A3E6, 0x40E13D56, 0x44C48FFC, 0x45ADBD23,
    0x468F3CB7, 0x5324C91C, 0x590C67DD, 0x5B0536A2, 0x5D126336, 0x63051D03, 0x638F4405, 0x6CBFCAEC, 0x6F36218E, 0x6FDD2427,
    0x8097F0B7, 0x86E802CE, 0x88D49D1A, 0x8B29CD80, 0x8D9778AA, 0x96FEB386, 0x9733DC6B, 0x9B089FCC, 0x9D6EE63B, 0xA7710CCB,
    0xABD54BAB, 0xAC5299C4, 0xAF9BE129, 0xB610F91E, 0xBC86089B, 0xBF927E27, 0xC5173EDB, 0xCA0AE5A6, 0xD2ECB439, 0xDB557F63,
    0xDDA553B4, 0xE71E1896, 0xEDF23007, 0xF8296F61, 0xFB47CB5D, 0xFEBDA1AF,
};
static int is_radio(uint32_t where) {
    int from = 0, to = (int)(sizeof radios / sizeof *radios);
    while (from < to) {
        const int half = (from + to) / 2;
        if (radios[half] == where) return 1;
        if (radios[half] < where) from = half + 1; else to = half;
    }
    return 0;
}
