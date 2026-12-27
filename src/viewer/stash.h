#pragma once

// How the player is told that what shines violet goes into her pockets at the chest, with the first such thing in the hand (a flare aside): violet sparks fly from it to a violet
// frame at her chest; words only for who does not do it by those. docs/VR_MOMENTS.md, "What she takes along".

#include "render/level_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace iso {

class StashLesson {
public:
    using V = gr::Vec3;
    static constexpr float kWords = 4, kStays = 0.8f; // seconds in the hand until the words; held at the chest for so long it needs those, too, if there were none before
    static constexpr float kEvery = 0.55f; // seconds between bursts of them
    static constexpr int kBurst = 7;
    enum class Says { Nothing, Stash, LetGo };

    // Once a frame. thing: which one is held that can teach it (-1: none, or it is known); at: where; chest: where the spot is; there: let go of now, it would be hers; beat: 0..1, the thing's own pulse.
    void frame(float dt, int thing, const V& at, const V& eye, const V& chest, bool there, float beat) {
        if (thing != thing_) thing_ = thing, held_ = there_ = 0, told_ = false, next_ = 0.45f; // (it comes to the hand first)
        const bool is = thing >= 0;
        seen_ = std::clamp(seen_ + (is ? dt / 0.35f : -dt / 0.25f), 0.0f, 1.0f);
        chest_ = chest, eye_ = eye;
        if (is) {
            held_ += dt, there_ = there ? there_ + dt : 0;
            told_ = told_ || held_ > kWords || there_ > kStays;
            const float x = std::clamp((0.55f - gr::length(at - chest)) / 0.4f, 0.0f, 1.0f);
            near_ += (x * x * (3 - 2 * x) - near_) * (1 - std::exp(-dt / 0.08f));
            if ((next_ -= dt) <= 0 && !there && gr::length(at - chest) > 0.2f) next_ = kEvery, burst(at);
        }
        lit_ = there ? 1 : (0.3f + 0.45f * beat) * (1 + 0.35f * near_);
        for (Spark& s : sparks_) s.age += dt / s.goes;
    }
    void clear() { *this = {}; }

    // The words there are to be now, beside the hand that has it.
    Says says() const { return !told_ || thing_ < 0 ? Says::Nothing : there_ > 0 ? Says::LetGo : Says::Stash; }
    float seen() const { return seen_; }

    // As it is drawn; light: how much of anything is seen now.
    LevelRenderer::Stash drawn(float light) const {
        LevelRenderer::Stash s;
        s.eye = eye_, s.much = seen_ * light, s.spot = {chest_.x, chest_.y, chest_.z, lit_};
        if (s.much > 0) for (size_t i = 0; i < kSparks; i++) {
            const Spark& one = sparks_[i];
            if (one.age <= 0 || one.age >= 1) continue;
            const V tip = one.at(one.age, chest_), tail = one.at(std::max(one.age - 0.09f, 0.0f), chest_);
            const float flicker = 0.75f + 0.25f * std::sin(one.age * 61 + one.turn * 9);
            s.tip[i] = {tip.x, tip.y, tip.z, flicker * std::min((1 - one.age) * 8, 1.0f)}, s.tail[i] = {tail.x, tail.y, tail.z, 0};
        }
        return s;
    }

private:
    static constexpr int kSparks = LevelRenderer::Stash::kSparks;
    struct Spark {
        V from;
        float age = 1, turn = 0, wide = 0, goes = 1; // below 0: not yet, 0..1: on its way; which way aside, and how far, metres; seconds
        V at(float age, const V& to) const { // (thrown aside as it leaves, then drawn in, ever faster)
            const float out = age * 5 / (1 + 4 * age) * (1 - age) * wide;
            return from + (to - from) * (0.5f * age + 0.5f * age * age) + V{std::cos(turn) * out, 0.8f * out, std::sin(turn) * out};
        }
    };
    float chance() { return float((dice_ = dice_ * 1664525u + 1013904223u) >> 16) / 65536; }
    void burst(const V& at) {
        for (int i = 0; i < kBurst; i++, turn_ = (turn_ + 1) % kSparks) sparks_[size_t(turn_)] = {at, -0.25f * chance(), 6.2831853f * chance(), 0.03f + 0.07f * chance(), 0.5f + 0.35f * chance()};
    }
    std::array<Spark, size_t(kSparks)> sparks_;
    uint32_t dice_ = 1;
    V chest_, eye_;
    int thing_ = -1, turn_ = 0;
    float held_ = 0, there_ = 0, next_ = 0, seen_ = 0, near_ = 0, lit_ = 0;
    bool told_ = false;
};

} // namespace iso
