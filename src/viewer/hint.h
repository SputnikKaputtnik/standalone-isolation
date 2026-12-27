#pragma once

// "RT IGNITE": how a flare in the hand is lit, as a small picture beside that hand until one was. Drawn here in blocks, as the game's own lettering is.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace iso {

struct Hint {
    static constexpr int kBlock = 4, kWide = 62 * kBlock, kHigh = 17 * kBlock; // pixels
    static constexpr float kWidth = 0.115f;                                    // metres

    // Premultiplied RGBA: white letters on a faint dark ground, the trigger's name dark on a white key as rounded as a trigger is.
    static std::vector<uint8_t> picture(bool right) {
        std::vector<uint8_t> all(size_t(kWide * kHigh) * 4);
        const auto put = [&](int x, int y, uint8_t light, uint8_t cover) { // a block
            for (int j = y * kBlock; j < (y + 1) * kBlock; j++) for (int i = x * kBlock; i < (x + 1) * kBlock; i++) {
                uint8_t* const p = &all[size_t(j * kWide + i) * 4];
                p[0] = p[1] = p[2] = light, p[3] = cover;
            }
        };
        for (int y = 0; y < kHigh / kBlock; y++) for (int x = 0; x < kWide / kBlock; x++) put(x, y, 0, 110);
        for (int y = 2; y < 15; y++) for (int x = 2; x < 19; x++) { // (its outer top corner is the round one)
            const int in = right ? 18 - x : x - 2, down = y - 2, off = in + down < 4 ? 1 : (x == 2 || x == 18) && (y == 2 || y == 14);
            if (!off) put(x, y, 255, 255);
        }
        const auto word = [&](const char* w, int x, uint8_t light) {
            for (; *w; w++, x += 6) for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++) if (letter(*w)[j] >> (4 - i) & 1) put(x + i, 5 + j, light, 255);
        };
        word(right ? "RT" : "LT", 5, 0);
        word("IGNITE", 24, 255);
        return all;
    }

    // Fades in and out; `is`: there is something to tell.
    float frame(float dt, bool is) { return much_ = std::clamp(much_ + (is ? dt : -dt) / 0.2f, 0.0f, 1.0f); }

private:
    static const uint8_t* letter(char c) { // five by seven, a row a byte
        static constexpr uint8_t kR[7] = {30, 17, 17, 30, 20, 18, 17}, kL[7] = {16, 16, 16, 16, 16, 16, 31}, kT[7] = {31, 4, 4, 4, 4, 4, 4}, kI[7] = {31, 4, 4, 4, 4, 4, 31}, kG[7] = {31, 16, 16, 23, 17, 17, 31},
                                 kN[7] = {17, 25, 25, 21, 19, 19, 17}, kE[7] = {31, 16, 16, 30, 16, 16, 31};
        return c == 'R' ? kR : c == 'L' ? kL : c == 'T' ? kT : c == 'I' ? kI : c == 'G' ? kG : c == 'N' ? kN : kE;
    }
    float much_ = 0;
};

} // namespace iso
