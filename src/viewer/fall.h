#pragma once

// A fall as a headset can bear it, for one that the game tells with a thrown camera: she falls, lands, slides down the sloping floor to where she will stand, and
// lies low there for a while. The eyes stay open and level, the head is free, and they only ever go along two straight lines, down and then along, each at one speed:
// it is the change of speed that is felt. (docs/VR_MOMENTS.md, "A fall")

#include <algorithm>
#include <cmath>

namespace iso {

struct Fall {
    static constexpr float kBeat = 0.4f;   // seconds that what she stands on is seen to give way,
    static constexpr float kGains = 0.25f; // that the fall takes to gain its speed,
    static constexpr float kSpeed = 5;     // m/s, and keeps it
    static constexpr float kKnees = 1.13f; // metres that her knees take as she lands: there it is slowed to nothing
    static constexpr float kStep = 0.55f;  // seconds that her last step goes on, slower and slower, to where the way down is clear
    // The game's scene has one recording of 20 seconds for all of it. These go by its crashes: 1.6 s in the loudest, as she lands; from 2.8 to 3.6 on the way; 5.7 at the end of it.
    static constexpr float kSlides = 2.4f, kRests = 5.7f; // seconds: she slides from here, and lies there
    static constexpr float kOff = 0.5f, kStops = 0.7f;    // seconds that the slide takes to gain its speed, and to lose it
    static constexpr float kDone = kRests + 2.7f;         // then she gets up
    static constexpr float kFast = 3.5f;                  // times as fast the game goes from the slide on, to have her on her feet by then: it takes 18.5 s
    static constexpr float kMost = 25;                    // seconds: if it never has, what it shows is seen
    static constexpr float kHushes = kRests + 0.5f;       // seconds: the rest of the recording fades from here on, as it would go on for 13 more over the game; and she gasps
    static constexpr const char* kEnds = "-Play_NIS_M04_Ripley_FallsThroughFloor@1000";
    static constexpr const char* kGasps = "Player_Gasp_Scared_Oneshot";
    // Where the eyes are once she has landed, and where they come to rest, 0.55 m over the floor: between the two, under the slab, a straight line that nothing is nearer to than 0.46 m.
    static constexpr float kLands[3] = {-110.95f, 11.12f, -34.2f}, kLies[3] = {-105.86f, 9.02f, -30.61f};

    // Metres down, so long after it gave way, of `deep` in all.
    static float down(float since, float deep) {
        const float t = std::max(since - kBeat, 0.0f), falls = t < kGains ? kSpeed * t * t / (2 * kGains) : kSpeed * (t - kGains / 2);
        const float knees = std::min(kKnees, deep / 2), touches = lands(deep) - kBeat, slows = 2 * knees / kSpeed;
        if (t <= touches) return falls;
        const float left = 1 - std::min((t - touches) / slows, 1.0f);
        return deep - knees * left * left;
    }
    // When her feet are on the ledge.
    static float lands(float deep) { return kBeat + kGains / 2 + (deep - std::min(kKnees, deep / 2)) / kSpeed; }
    // The share of the slide.
    static float along(float since) {
        const float t = std::clamp(since - kSlides, 0.0f, kRests - kSlides), all = kRests - kSlides, speed = 1 / (all - (kOff + kStops) / 2);
        if (t < kOff) return speed * t * t / (2 * kOff);
        if (t < all - kStops) return speed * (t - kOff / 2);
        return 1 - speed * (all - t) * (all - t) / (2 * kStops);
    }
    // Where the eyes are then, that were at `from` as it gave way.
    static void eyes(float since, const float from[3], float to[3]) {
        const float left = 1 - std::clamp(since / kStep, 0.0f, 1.0f), slid = along(since);
        for (int k = 0; k < 3; k++) to[k] = kLands[k] + (kLies[k] - kLands[k]) * slid;
        for (const int k : {0, 2}) to[k] += (from[k] - kLands[k]) * left * left;
        to[1] += (from[1] - kLands[1]) - down(since, from[1] - kLands[1]);
    }
};

} // namespace iso
