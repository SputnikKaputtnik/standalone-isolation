#pragma once

// What a lever or a door that a hand moves sounds like, made here and driven by how it moves: docs/VR_MOMENTS.md, "Levers". Its hinge sticks and slips; each slip
// strikes the metal around it. So nothing is heard while nothing moves, and faster is louder, denser and higher. Where it is stiff hangs on where it stands, not on
// chance: the same way back sounds the same. And a stroke for what comes to its stop. Nothing in it is from the game.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace iso {

class Creak {
public:
    // slips: a radian, so many; tone: how high its hinge sings, Hz at a radian a second; sings: how much of its way it does (0..1), and how loud; rings: what the metal rings at, Hz; lasts: seconds; loud: at its most.
    struct Kind { float slips, tone, sings, song, rings[4], lasts, loud, breath, thud; };
    static constexpr Kind kLever{34, 1050, 0.30f, 0.30f, {870, 1430, 2380, 3650}, 0.010f, 0.20f, 0.05f, 78};
    static constexpr Kind kDoor{26, 430, 0.62f, 0.75f, {520, 1180, 1970, 3240}, 0.014f, 0.26f, 0.03f, 62};
    static constexpr Kind kPump{22, 240, 0.45f, 0.45f, {460, 910, 1690, 2760}, 0.016f, 0.24f, 0.05f, 66};
    static constexpr float kStill = 0.06f, kFull = 5; // radians a second: no more than that is no movement; as loud as it gets
    static constexpr float kJump = 0.5f; // radians in one frame: it was put there, and did not go

    explicit Creak(const Kind& kind) : kind_(kind) {}

    // From the frame: where it stands now (radians) and how fast it goes; which side it is on (-1 left, 1 right).
    void moves(float angle, float dt, float side) {
        const float before = said_.exchange(angle, std::memory_order_relaxed);
        const float speed = dt > 0 && before > -10 && std::abs(angle - before) < kJump ? std::min(std::abs(angle - before) / dt, 12.0f) : 0;
        angle_.store(angle, std::memory_order_relaxed), speed_.store(speed, std::memory_order_relaxed), side_.store(std::clamp(side, -1.0f, 1.0f), std::memory_order_relaxed);
    }
    void still() { said_.store(-100, std::memory_order_relaxed), speed_.store(0, std::memory_order_relaxed); }
    // It struck something, 0..1 hard: its stop; or a hand took it (light, and higher).
    void strikes(float hard, bool light = false) { hard_.store(hard, std::memory_order_relaxed), light_.store(light, std::memory_order_relaxed), struck_.fetch_add(1, std::memory_order_release); }

    // On the thread of sound: added to `out`, two channels.
    void add(float* out, int frames, float rate) {
        const float want = speed_.load(std::memory_order_relaxed), at = angle_.load(std::memory_order_relaxed), side = side_.load(std::memory_order_relaxed);
        if (const uint32_t now = struck_.load(std::memory_order_acquire); now != heard_) {
            heard_ = now, hit_ = hard_.load(std::memory_order_relaxed), since_ = 0, tap_ = light_.load(std::memory_order_relaxed);
        }
        if (want <= kStill && level_ < 1e-5f && hit_ <= 0 && rest() < 1e-5f) { for (Ring& r : rings_) r = {}; return; }
        const float left = std::sqrt(0.5f - 0.35f * side), right = std::sqrt(0.5f + 0.35f * side), follow = 1 - std::exp(-1 / (0.012f * rate)), turns = 1 - std::exp(-1 / (0.02f * rate));
        std::array<float, 4> back, turn, fall;
        const float tight = 0.86f + 0.10f * std::sqrt(std::min(pace_, 6.0f)) + 0.16f * wave(place_ * 7.1f); // (the metal is strained as it is pushed: what it rings at is never quite the same)
        for (size_t k = 0; k < 4; k++) {
            const float w = 6.2831853f * kind_.rings[k] * tight / rate, r = std::exp(-1 / (kind_.lasts * (1 - 0.15f * float(k)) * rate));
            back[k] = -r * r, turn[k] = 2 * r * std::cos(w), fall[k] = std::sin(w);
        }
        for (int i = 0; i < frames; i++) {
            pace_ += (std::max(want - kStill, 0.0f) - pace_) * follow;
            place_ += (at - place_) * turns; // (a frame's step is spread out)
            const float quick = std::min(pace_ / kFull, 1.0f), loud = std::pow(quick, 0.6f);
            level_ += (loud - level_) * follow;
            // How stiff it is just here, 0..1.
            const float stiff = 0.35f + 0.65f * wave(place_ * 5.3f) * wave(place_ * 11.9f + 3.1f);
            // The slips: a pulse each, uneven, sharper where it is stiff.
            float push = 0;
            slip_ += pace_ * kind_.slips * (0.7f + 0.6f * uneven_) / rate;
            if (slip_ >= 1) slip_ -= std::floor(slip_), uneven_ = chance(), push = (0.5f + 0.5f * uneven_) * stiff;
            const float hiss = 2 * chance() - 1;
            push += hiss * kind_.breath * level_ * 0.12f;
            // The hinge that sings: a tone that goes up with the speed and wavers with the place, on only where it is stiff.
            const float here = wave(place_ * 4.3f + 0.7f), where = std::clamp((here - (1 - kind_.sings)) * 6, 0.0f, 1.0f);
            if (where > 0) shakes_ += (hiss - shakes_) * 0.002f; // (a slow unevenness)
            const float high = kind_.tone * (0.60f + 0.42f * std::sqrt(std::min(pace_, 6.0f))) * (0.80f + 0.40f * here) * (1 + 0.8f * shakes_);
            sings_ += high / rate, sings_ -= std::floor(sings_);
            const float saw = 2 * sings_ - 1, song = (saw - saw * saw * saw) * where; // (it sticks, then slips; bent, so that it does not buzz)
            float sum = 0;
            for (size_t k = 0; k < 4; k++) {
                Ring& r = rings_[k];
                const float y = turn[k] * r.one + back[k] * r.two + (push + song * 0.10f) * fall[k];
                r.two = r.one, r.one = y, sum += y * (1.0f - 0.18f * float(k));
            }
            float sound = (sum + song * kind_.song * 2.6f) * kind_.loud * level_;
            if (hit_ > 0) sound += strike(rate, hiss);
            sound = std::tanh(sound);
            out[2 * i] += sound * left, out[2 * i + 1] += sound * right;
        }
    }

private:
    struct Ring { float one = 0, two = 0; };
    float strike(float rate, float hiss) { // the stop: something heavy, and the metal it shakes. A hand's touch: that metal alone, dull
        const float t = since_;
        since_ += 1 / rate;
        if (t > 0.6f) { hit_ = 0; return 0; }
        const float begins = std::min(t / 0.0012f, 1.0f), turn = 6.2831853f * t;
        if (tap_) return hit_ * begins * (0.10f * hiss * std::exp(-t / 0.006f) + 0.09f * std::sin(turn * 310) * std::exp(-t / 0.018f) + 0.05f * std::sin(turn * 1240) * std::exp(-t / 0.012f));
        const float low = std::sin(turn * kind_.thud * (1 + 0.5f * std::exp(-t / 0.02f))) * std::exp(-t / 0.085f);
        float metal = 0;
        for (size_t k = 0; k < 4; k++) metal += std::sin(turn * kind_.rings[k] * 0.61f) * std::exp(-t / (0.055f - 0.01f * float(k)));
        return hit_ * begins * (0.55f * low + 0.055f * metal + 0.20f * hiss * std::exp(-t / 0.009f));
    }
    float rest() const { float most = 0; for (const Ring& r : rings_) most = std::max({most, std::abs(r.one), std::abs(r.two)}); return most; }
    float chance() { seed_ = seed_ * 1664525u + 1013904223u; return float(seed_ >> 8) * (1.0f / 16777216.0f); }
    static float wave(float x) { return 0.5f + 0.5f * std::sin(x + 1.7f * std::sin(x * 0.61f)); }

    Kind kind_;
    std::atomic<float> said_{-100}, angle_{0}, speed_{0}, side_{0}, hard_{0};
    std::atomic<bool> light_{false};
    std::atomic<uint32_t> struck_{0};
    // The thread of sound's own:
    uint32_t heard_ = 0, seed_ = 22222;
    float pace_ = 0, level_ = 0, place_ = 0, slip_ = 0, uneven_ = 0.5f, sings_ = 0, shakes_ = 0, hit_ = 0, since_ = 0;
    bool tap_ = false;
    std::array<Ring, 4> rings_{};
};

} // namespace iso
