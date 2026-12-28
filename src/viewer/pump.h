#pragma once

// The starting lever of a generator in a wall: docs/VR_MOMENTS.md, "Generators". A short bar with its hinge at one end, taken hold of and pulled down so many times. It is heavy: it
// comes after the hand, faster the farther that is ahead of it, but never fast. It goes back up with the hand, or slowly by itself, and only from up there does it pull again.

#include "render/hand_rig.h"
#include "render/math3d.h"

#include <algorithm>
#include <cmath>

namespace iso {

class Pump {
public:
    using V = gt3r::render::Vec3;
    static constexpr float kGrip = 0.55f, kLoose = 0.35f;             // a grip closes, and opens
    static constexpr float kNear = 0.13f, kFar = 0.9f, kLost = 0.35f; // metres: a hand is at its bar; points at it from no farther; has gone too far from it to have it still
    static constexpr float kStuck = 0.06f, kGives = 2.6f, kFast = 1.05f; // radians that the hand is ahead before it moves at all; radians a second for each more; and at most
    static constexpr float kLifts = 5, kCreeps = 1.0f;                // radians a second: up with the hand; and by itself
    static constexpr float kAgain = 0.45f, kNotch = 0.1f;             // radians from its rest, so near it pulls again; between two ticks
    static constexpr float kHeld = 0.09f;                             // metres from the hinge: the middle of a hand on it
    // It goes from `along` towards `down`, `end` radians; out: towards who pulls it.
    struct Shape { V hinge, along, down, out; float end = 1; };
    struct Hand { bool is = false, free = true; V at, from, along, palm; float grip = 0; }; // free: it holds nothing else; palm: the way out of it

    // Once a frame; there: it can be pulled now; charged: all its strokes are done, and it hangs loose. True, once for each: a stroke, to its end.
    bool frame(float dt, bool there, bool charged, const Shape& s, const Hand (&hands)[2]) {
        using namespace gt3r::render;
        shape_ = s, ticks_ = -1, strength_ = 0, taken_ = strains_ = false;
        flash_ = std::max(flash_ - dt / 0.6f, 0.0f);
        const bool can = there && !charged;
        for (int h = 0; h < 2; h++) {
            const Hand& hand = hands[h];
            const bool was = closed_[h];
            closed_[h] = hand.is && hand.grip > (was ? kLoose : kGrip);
            const bool may = can && holder_ < 0 && hand.is && hand.free && before(hand), near = may && away(hand.at) < kNear;
            if (near && !near_[h] && !closed_[h]) ticks_ = h, strength_ = 0.3f; // (there it is)
            near_[h] = near;
            takes_[h] = near || (may && points(hand));
            if (!takes_[h] || was || !closed_[h]) continue; // (a hand closed elsewhere takes nothing as it passes)
            holder_ = h, ticks_ = h, strength_ = 0.65f, taken_ = true, ahead_ = 0;
            off_ = grip() - hand.at, off_ = off_ - s.out * dot(off_, s.out); // (from wherever it was taken, it is its way that counts)
        }
        bool done = false;
        if (holder_ >= 0) {
            const Hand& hand = hands[holder_];
            const V d = hand.at + off_ - s.hinge;
            const float x = dot(d, s.along), y = dot(d, s.down);
            if (!hand.is || !closed_[holder_] || (!there && !charged) || length(hand.at + off_ - grip()) > kLost) holder_ = -1;
            else {
                const float to = std::hypot(x, y) > 0.03f ? std::clamp(std::atan2(y, x), -0.5f, s.end + 1.2f) : angle_;
                ahead_ = to - angle_;
                if (ahead_ < 0) angle_ = std::max(angle_ - std::min(kLifts * dt, -ahead_), 0.0f);
                else if (charged) angle_ = std::min(angle_ + std::min(kLifts * dt, ahead_), s.end); // (nothing holds it back any more)
                else if (spent_) ahead_ = 0;                                                        // (down there, until it has been up)
                else if (const float more = ahead_ - kStuck; more > 0) {
                    if (angle_ < kAgain && !pulls_) pulls_ = strains_ = true;
                    angle_ = std::min(angle_ + std::min(kGives * more, kFast) * dt, s.end);
                    // The more it is pulled at, and the farther down it is, the more it is felt; and a tick for each notch.
                    ticks_ = holder_, strength_ = 0.06f + 0.22f * load() + 0.12f * angle_ / s.end;
                    if (const int n = int(angle_ / kNotch); n != notch_) notch_ = n, strength_ = 0.6f;
                    if (angle_ >= s.end - 0.02f) done = spent_ = true, strength_ = 1;
                }
            }
        }
        if (holder_ < 0) angle_ = std::max(angle_ - kCreeps * dt, 0.0f), ahead_ = 0;
        if (angle_ < kAgain) {
            if (spent_ && holder_ >= 0 && !charged) ticks_ = holder_, strength_ = 0.45f; // (it has caught again)
            spent_ = false;
            if (ahead_ <= 0) pulls_ = false;
        }
        if (ticks_ < 0 || strength_ < 0.3f) notch_ = int(angle_ / kNotch);
        return done;
    }
    void clear() { *this = Pump{}; }
    void flash() { flash_ = 1; } // what comes after it was tried first: it shines up, to say so

    float angle() const { return angle_; }
    float share() const { return shape_.end > 0 && !spent_ ? angle_ / shape_.end : 0; } // of the stroke that is being pulled
    float load() const { return std::clamp((ahead_ - kStuck) * kGives / kFast, 0.0f, 1.0f); }
    float flashes() const { return flash_; }
    bool moved() const { return angle_ > 0.001f; }
    bool takes(int hand) const { return takes_[hand] || holder_ == hand; } // nothing else is that hand's now
    int holder() const { return holder_; }
    int ticks() const { return ticks_; }          // the hand that feels it now; -1: none
    float strength() const { return strength_; }
    bool taken() const { return taken_; }         // just now
    bool strains() const { return strains_; }     // a stroke just begins
    V along() const { return shape_.along * std::cos(angle_) + shape_.down * std::sin(angle_); } // the bar, from its hinge
    V grip() const { return shape_.hinge + along() * kHeld; }
    // How a hand has it: a fist from the front, the back of it to the eyes, its fingers over the bar's upper edge, down behind it and back under it, the thumb closed below against the first of them.
    // There is no other way: the bar is flat (23 mm by 10) and in a slot, with 17 mm over it and 27 mm behind it, which is as much as a finger is thick. Fitted to the skin of her hands: 0.7 mm of it at
    // most is in the bar, 4 mm in the slot's walls, unseen. The hand turns with the bar; so the one whose arm that would bring across her (its thumb towards the hinge) has it aslant, the arm out to its own side.
    // turn: from a palm before the bar (0) to one on top; ahead, gap: the middle of the hand is so far below the bar and before it; lean: the knuckles so far towards the thumb.
    struct Hold { float turn, ahead, gap, lean, bent[5][3], across; };
    static constexpr Hold kHolds[2] = {
        {0.95f, 0.0310f, -0.0034f, 0.038f, {{0.09f, 0.69f, 0.78f}, {0.70f, 1, 0.76f}, {0.71f, 1, 0.71f}, {0.61f, 1, 0.77f}, {0.40f, 1, 0.84f}}, 0.12f},
        {0.95f, 0.0251f, -0.0038f, 0.310f, {{0.11f, 0.66f, 0.82f}, {0.48f, 1, 0.90f}, {0.72f, 1, 0.82f}, {0.83f, 0.94f, 0.75f}, {0.90f, 0.96f, 0.69f}}, 0.15f},
    };
    const Hold& hold(int hand) const { return kHolds[gt3r::render::dot(thumb_side(hand), along()) < 0]; }
    HandPose pose(int hand, float size) const {
        using namespace gt3r::render;
        constexpr float kFitted = 1.2f, kOut = 0.0065f, kThick = 0.0048f, kHigh = 0.0095f;
        const V up = upper(), side = thumb_side(hand); // (up: to the bar's upper edge)
        const Hold& w = hold(hand);
        const V palm = up * -std::sin(w.turn) - shape_.out * std::cos(w.turn), ahead = up * std::cos(w.turn) - shape_.out * std::sin(w.turn);
        const float larger = size / kFitted;
        HandPose to;
        to.is = true, to.size = size;
        to.ahead = ahead * std::cos(w.lean) + side * std::sin(w.lean), to.thumb = side * std::cos(w.lean) - ahead * std::sin(w.lean);
        to.at = grip() + shape_.out * kOut - palm * (kThick + (w.gap - kThick) * larger) - ahead * ((w.ahead + kHigh) * larger - kHigh);
        for (int f = 0; f < 5; f++) std::copy_n(w.bent[f], 3, to.bent[f]);
        to.across = w.across;
        return to;
    }

private:
    V upper() const { return shape_.along * std::sin(angle_) - shape_.down * std::cos(angle_); }
    V thumb_side(int hand) const { return gt3r::render::cross(shape_.out * -1.0f, upper()) * (hand ? 1.0f : -1.0f); }
    // It is before the wall, points at it, and does not have its palm to the eyes: from behind there is no taking it.
    bool before(const Hand& hand) const {
        using namespace gt3r::render;
        return dot(hand.at - shape_.hinge, shape_.out) > -0.05f && dot(hand.along, shape_.out) < -0.1f && dot(hand.palm, shape_.out) < 0.5f;
    }
    float away(const V& at) const {
        using namespace gt3r::render;
        const V d = at - shape_.hinge;
        return length(d - along() * std::clamp(dot(d, along()), 0.0f, 0.135f));
    }
    bool points(const Hand& hand) const {
        using namespace gt3r::render;
        const V to = grip() - hand.from;
        const float ahead = dot(to, hand.along);
        return ahead > 0 && ahead < kFar && dot(hand.along, shape_.out) < 0 && length(to - hand.along * ahead) < 0.1f;
    }

    Shape shape_;
    float angle_ = 0, strength_ = 0, ahead_ = 0, flash_ = 0;
    V off_{};
    int holder_ = -1, ticks_ = -1, notch_ = 0;
    bool closed_[2] = {true, true}, takes_[2] = {}, near_[2] = {}, spent_ = false, pulls_ = false, taken_ = false, strains_ = false;
};

} // namespace iso
