#pragma once

// The game's wheel of what she carries, before the hand that asked for it: B held for the right one, Y for the left. The hand points at what it wants;
// the button let go of (or the grip closed) puts that into this hand, and in the middle nothing happens. The wheel itself, what is in it and what it is at
// are the game's: it is worked by the pad, as ever, only that a hand's ray is its stick. docs/VR_MOMENTS.md, "The wheel".

#include "render/math3d.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace iso {

class Wheel {
public:
    using V = gt3r::render::Vec3;
    static constexpr uint32_t kButton[2] = {1u << 3, 1u << 1}; // Y, B: the left hand's, the right one's
    static constexpr float kAhead = 0.45f;                     // metres: from the hand to its middle
    static constexpr float kRing = 0.16f;                      // from its middle to what is in it
    static constexpr float kOut = 0.45f, kIn = 0.35f;          // of that: farther out the hand points at something, nearer in at nothing (again)
    static constexpr float kFar = 2.5f;                        // and from here on it points past it
    static constexpr float kHold = 0.15f;                      // seconds: pressed for less it is a button as ever
    static constexpr float kTap = 0.12f;                       // how long the game is told of that one
    static constexpr float kSettles = 0.1f, kShuts = 0.3f;     // what was chosen is held for the game to see it; then it closes
    static constexpr float kLeash = 0.2f;                      // metres: the head goes so far before the wheel comes along
    static constexpr float kGrip = 0.6f, kLoose = 0.4f;

    struct Hand { bool is = false, free = false; V from, along; float grip = 0; }; // in the room, as the ray leaves it; it holds nothing that the wheel could not change

    bool to_hand = true; // it faces the hand, square to the way that points, so that the wrist turns as far to each side; else the eyes

    // Once a frame. `may`: she can choose now.
    void frame(float dt, uint32_t buttons, const Hand (&hands)[2], const V& head, bool may) {
        for (int h = 0; h < 2; h++) {
            const bool down = buttons & kButton[h];
            if (!down) {
                if (state_ == State::Asked && hand_ == h) state_ = State::Shut, tap_ = h, tap_for_ = kTap;
                own_[h] = false;
            } else if (!was_[h] && may && state_ == State::Shut && hands[h].is && hands[h].free) hand_ = h, state_ = State::Asked, at_ = 0, own_[h] = true; // (one at a time)
            was_[h] = down;
        }
        if (tap_for_ > 0 && (tap_for_ -= dt) <= 0) tap_ = -1;
        if (state_ == State::Shut) return;
        const Hand& by = hands[hand_];
        const bool down = buttons & kButton[hand_];
        at_ += dt;
        switch (state_) {
        case State::Asked:
            if (!may) { state_ = State::Shut; break; }
            if (at_ < kHold || !by.is) break;
            open(by, head);
            [[fallthrough]];
        case State::Open:
            follow(head);
            if (by.is) point(by);
            loose_ |= by.grip < kLoose;
            if (!may) points_ = false;
            if (!may || !down || (points_ && loose_ && by.grip > kGrip)) state_ = State::Settles, at_ = 0;
            break;
        case State::Settles:
            follow(head);
            if (at_ < kSettles) break;
            state_ = State::Shuts, at_ = 0;
            if (points_) chosen_ = hand_;
            break;
        case State::Shuts:
            follow(head);
            if (at_ >= kShuts) state_ = State::Shut;
            break;
        default: break;
        }
    }

    // The hands' two buttons, which are the wheel's now, taken off what a controller says;
    void mask(uint32_t& buttons) const { for (int h = 0; h < 2; h++) if (own_[h]) buttons &= ~kButton[h]; }
    // and what the game's pad is to say for them: the stick that turns is the wheel's while it is there.
    void pad(int16_t (&axes)[6], uint32_t& buttons) const {
        if (tap_ == 0) buttons |= kButton[0]; // (her torch. The other has no use of its own while she is in control)
        if (state_ == State::Open || state_ == State::Settles) buttons |= kButton[1];
        if (state_ == State::Open || state_ == State::Settles || state_ == State::Shuts) {
            const float far = points_ ? 32767.0f : 0.0f;
            axes[0] = axes[2] = int16_t(x_ * far), axes[1] = axes[3] = int16_t(-y_ * far);
        }
    }

    bool open() const { return state_ == State::Open || state_ == State::Settles; }
    bool shown() const { return open() || state_ == State::Shuts; } // (it fades by itself, in the game's picture)
    int hand() const { return shown() ? hand_ : -1; }
    bool points() const { return points_; }
    bool nothing() const { return !points_; }             // LiveHead::wheel
    int chosen() { return std::exchange(chosen_, -1); }   // the hand that has just chosen, once; else -1
    const V& middle() const { return middle_; }
    const V& right() const { return right_; }
    const V& top() const { return top_; }
    V face() const { return gt3r::render::cross(right_, top_); }
    V end() const { return middle_ + right_ * (ex_ * kRing) + top_ * (ey_ * kRing); } // where the ray meets it

private:
    enum class State { Shut, Asked, Open, Settles, Shuts };
    void open(const Hand& by, const V& head) {
        middle_ = by.from + by.along * kAhead, stood_ = head;
        const V eyes = head - middle_, to = to_hand ? by.along * -1.0f : eyes, other = to_hand ? eyes : by.along * -1.0f;
        const float level = std::hypot(to.x, to.z), most = to_hand ? 1.4f : 0.9f;
        const V& round = level < (to_hand ? 0.2f : 0.05f) ? other : to; // (straight up or down there is no telling which side of it is up)
        const float yaw = std::atan2(round.x, round.z), pitch = std::clamp(std::atan2(to.y, std::max(level, 0.05f)), -most, most);
        right_ = {std::cos(yaw), 0, -std::sin(yaw)};
        const V face{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
        top_ = gt3r::render::cross(face, right_);
        state_ = State::Open, points_ = false, loose_ = by.grip < kLoose, ex_ = ey_ = 0;
    }
    void follow(const V& head) { // (she walks by the stick with all of the room; these are the player's own steps)
        const V off{head.x - stood_.x, 0, head.z - stood_.z};
        const float far = std::hypot(off.x, off.z);
        if (far <= kLeash) return;
        const V by = off * ((far - kLeash) / far);
        middle_ = middle_ + by, stood_ = stood_ + by;
    }
    void point(const Hand& by) {
        const V n = face();
        const float down = gt3r::render::dot(by.along, n), far = down < -0.05f ? gt3r::render::dot(middle_ - by.from, n) / down : -1;
        if (far <= 0) { points_ = false; return; }
        const V to = by.from + by.along * far - middle_;
        const float x = gt3r::render::dot(to, right_) / kRing, y = gt3r::render::dot(to, top_) / kRing, r = std::hypot(x, y);
        points_ = r > (points_ ? kIn : kOut) && r < kFar;
        if (points_) x_ = x / r, y_ = y / r;
        const float most = std::min(r, 1.3f) / std::max(r, 1e-3f);
        ex_ = x * most, ey_ = y * most;
    }

    State state_ = State::Shut;
    int hand_ = 1, chosen_ = -1, tap_ = -1;
    bool was_[2] = {}, own_[2] = {}, points_ = false, loose_ = false; // the buttons; those that are the wheel's until they are let go of; the grip was open since it is there
    float at_ = 0, tap_for_ = 0, x_ = 0, y_ = 0, ex_ = 0, ey_ = 0;
    V middle_, right_{1, 0, 0}, top_{0, 1, 0}, stood_;
};

} // namespace iso
