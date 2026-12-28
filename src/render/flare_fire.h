#pragma once

// A burning flare's fire, our own: what comes off it, how it is lit and glows, from the moment it is struck. Its numbers are those of the game's scripts and of one of its flares that was
// written down from being struck on (2026-12-28; docs/SCENE.md, "A flare's fire"). What it is drawn with is the level's (formats/flare.h), and it is drawn as the game's own is.

#include "formats/flare.h"
#include "render/math3d.h"
#include "scene/live.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace iso {

class FlareFire {
public:
    using V = gt3r::render::Vec3;
    using S = FlareSurfaces;
    static constexpr float kStrikes = 3, kBurns = 120, kFades = 10, kDies = 1.5f; // seconds: a weak light and sparks first; till it is out; of those, it goes down; and goes out
    static bool burns(float age) { return age >= kStrikes && age < kBurns; }

    // What it throws off, from where on it (metres from its middle, along it). Sparks fly: they are the world's as soon as they are struck. The rest is as the game has it, of a flare
    // that stands upright, in its own space (z the way its burning end points); how it bends upwards of one that does not is the renderer's (LevelRenderer::let_out).
    enum Kind { Flies, Burns, Smokes };
    struct Jet { S::Part part; float along, from, until, rate, life, vary, slow, fast, spread, area, falls_least, falls_most, drags; int at_once; Kind kind; }; // seconds since it was struck; a second;
        // seconds, a share more or less; m/s; degrees; metres; how strongly it is drawn down, of 9.8 m/s2; how fast it is stopped, a second; so many as it begins
    static constexpr int kJets = 7;
    static const std::array<Jet, kJets>& jets() {
        static const std::array<Jet, kJets> all{{
            {S::Struck, 0.094f, 0, 0.01f, 0, 0.3f, 0.33f, 0, 2.3f, 24, 0.002f, 0.1f, 0.5f, 3, 100, Flies},
            {S::Spray, 0.094f, 0, kStrikes, 200, 0.2f, 0.5f, 0, 0.75f, 45, 0.002f, 0.1f, 0.5f, 1.5f, 0, Flies},
            {S::Sparks, 0.104f, kStrikes, kBurns, 24, 0.6f, 0.66f, 0, 2.3f, 28, 0.015f, 0.1f, 0.5f, 1.5f, 0, Flies},
            {S::Flame, 0.133f, kStrikes, kBurns, 48, 0.5f, 0.2f, 0.39f, 0.97f, 7, 0, 0.005f, 0.005f, 0, 0, Burns},
            {S::Smoke, 0.136f, kStrikes, kBurns, 50, 2, 0.1f, 0.46f, 0.87f, 2, 0, 0, -0.065f, 0, 0, Smokes},
            {S::Hot, 0.105f, kStrikes, kBurns, 10, 1, 0.2f, 0.52f, 0.72f, 2, 0, -0.03f, -0.08f, 0, 0, Smokes},
            {S::Tail, -0.112f, kStrikes, kBurns, 10, 1, 0.2f, 0, 0.05f, 10, 0, -0.01f, -0.02f, 0, 0, Smokes},
        }};
        return all;
    }

    explicit FlareFire(uint32_t seed = 1) : dice_(seed * 2654435761u | 1) {}
    float age() const { return age_; }
    const std::vector<LivePuff>& puffs(int jet) const { return puffs_[size_t(jet)]; }

    // As of `age` seconds after it was struck. rows: how it is (its middle; its y the way its burning end points).
    void step(float age, const float (&rows)[12], bool smoke) {
        const float dt = std::clamp(age - age_, 0.0f, 0.1f), was = age_;
        age_ = age;
        for (int j = 0; j < kJets; j++) {
            const Jet& jet = jets()[size_t(j)];
            auto& of = puffs_[size_t(j)];
            const int down = jet.kind == Flies ? 1 : 2; // (the world's y; its own z)
            const float slower = std::exp(-jet.drags * dt);
            for (LivePuff& p : of) {
                for (int k = 0; k < 3; k++) p.goes[k] *= slower;
                p.goes[down] -= (jet.part == S::Tail ? -9.8f : 9.8f) * p.unused * dt;
                for (int k = 0; k < 3; k++) p.at[k] += p.goes[k] * dt;
                p.age += dt;
            }
            std::erase_if(of, [](const LivePuff& p) { return p.age >= p.life; });
            if (jet.kind == Smokes && !smoke) { of.clear(), due_[size_t(j)] = 0; continue; }
            if (was < jet.from && age >= jet.from && age < jet.from + 0.5f) for (int k = 0; k < jet.at_once; k++) of.push_back(puff(jet, 0, rows)); // (one that is met later has done so)
            if (age < jet.from || age >= jet.until) continue;
            due_[size_t(j)] += jet.rate * dt * strength(age);
            for (; due_[size_t(j)] >= 1; due_[size_t(j)] -= 1) of.push_back(puff(jet, dt * roll(), rows));
        }
    }

    // How strongly it burns: down over its last seconds, unevenly, and out.
    static float strength(float age) {
        if (age >= kBurns) return 0;
        const float left = kBurns - age;
        if (left >= kFades) return 1;
        const float down = left / kFades, wavers = 0.12f * std::sin(age * 11) * std::sin(age * 4.3f) * (1 - down);
        return (0.45f + 0.55f * down + wavers) * std::min(left / kDies, 1.0f);
    }
    // Its great light, that lights the room: times (1, 0.0273, 0.003). The others: how bright, of what they are at their brightest.
    static float great(float age) {
        if (age < 0) return 0;
        const float slow = 0.5f * (std::sin(age * 5.1f) + std::sin(age * 8.3f + 1)), quick = std::sin(age * 41) * std::sin(age * 17.3f);
        if (age < kStrikes) return 0.135f * (1 + 0.18f * slow + 0.12f * quick);
        const float comes = std::min((age - kStrikes) / 0.25f, 1.0f);
        return (0.15f + (2.65f * (1 + 0.14f * slow + 0.12f * quick) - 0.15f) * comes) * strength(age);
    }
    static float struck(float age) { return age < 0 || age >= kStrikes ? 0 : 0.7f * (1 + 0.45f * std::sin(age * 47) * std::sin(age * 13.7f)); }
    static float flash(float age) { const float t = age >= kStrikes ? age - kStrikes : age; return t < 0 || t > 0.6f || age >= kStrikes + 0.6f ? 0 : std::exp(-t * 6); }
    static float glow(float age) { return burns(age) ? std::min(0.1f + (age - kStrikes) / 0.2f, 0.972f) * strength(age) : 0; } // (also where the game had it by then)

private:
    float roll() { dice_ ^= dice_ << 13, dice_ ^= dice_ >> 17, dice_ ^= dice_ << 5; return float(dice_ >> 8) / 16777216.0f; }
    LivePuff puff(const Jet& j, float age, const float (&rows)[12]) {
        const float round = 6.2831853f * roll(), off = 0.0174533f * j.spread * std::sqrt(roll()), fast = j.slow + (j.fast - j.slow) * roll();
        const V goes{std::sin(off) * std::cos(round) * fast, std::sin(off) * std::sin(round) * fast, std::cos(off) * fast};
        V at = goes * age;
        at.x += j.area * (roll() - 0.5f), at.y += j.area * (roll() - 0.5f), at.z += j.area * (roll() - 0.5f);
        LivePuff p{};
        if (j.kind == Flies) for (int r = 0; r < 3; r++) {
            const float* const m = rows + r * 4;
            p.at[r] = m[3] + m[0] * at.x + m[2] * at.y + m[1] * (at.z + j.along), p.goes[r] = m[0] * goes.x + m[2] * goes.y + m[1] * goes.z;
        } else p.at[0] = at.x, p.at[1] = at.y, p.at[2] = at.z, p.goes[0] = goes.x, p.goes[1] = goes.y, p.goes[2] = goes.z;
        p.number = roll(), p.age = age, p.life = j.life * (1 + j.vary * (roll() * 2 - 1)) + 1e-3f, p.unused = j.falls_least + (j.falls_most - j.falls_least) * roll();
        return p;
    }
    std::array<std::vector<LivePuff>, size_t(kJets)> puffs_;
    std::array<float, size_t(kJets)> due_{};
    float age_ = -1;
    uint32_t dice_;
};

} // namespace iso
