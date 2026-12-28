#pragma once

// A ladder climbed hand over hand: docs/VR_MOMENTS.md, "Ladders". A hand that has gripped a rung stays where it is in the world, and what it does in the room moves the
// player instead. Of two hands the one that gripped last has the player; the other only holds on, and takes over from where it then is as that one lets go. With both
// open the player falls, but at the top, where a place on the floor beyond is shown: then it is a step up there, behind a blink. Gripped from up there it is the same the
// other way: a blink, and the player hangs on its top rungs, facing it.

#include "render/math3d.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace iso {

class Ladder {
public:
    using V = gt3r::render::Vec3;
    using Triangle = std::array<V, 3>;
    static constexpr float kGrip = 0.55f, kLoose = 0.35f;     // a grip closes, and opens
    static constexpr float kNear = 0.16f, kPast = 0.1f;       // metres: a hand is at its rungs, before or behind them, and past their ends
    static constexpr float kStep = 0.4f, kHalf = 0.27f;       // from rung to rung; half as wide as it is: the game's are all alike
    static constexpr float kBeside = 0.14f;                   // the middle of a hand on a rung is no farther out: there are the rails
    static constexpr float kLost = 0.6f;                      // a hand so far from the rung it only holds on to has let go
    float upright = 1.49f, crouched = 0.87f;     // the eyes over the feet, upright and crouched (Comfort's)
    static constexpr float kSees = 0.35f, kStillSees = 0.2f;  // the eyes so far over the upper floor: the place on it is shown; and until then
    static constexpr float kClose = 0.13f, kOpen = 0.3f, kBlack = 0.08f, kWaits = 1.0f; // seconds: the blink's; the longest that the game is waited for in it
    static constexpr float kFromTop = 1.9f;                   // metres: up there a hand points at its top from no farther

    static constexpr float kShift = 6;                        // m/s: over the top without a blink

    // Where it is. `way` is climbed towards; the rungs are in the plane through the foot.
    struct Shape {
        V foot, out, side;       // on the floor below; towards who climbs it; along the rungs
        std::vector<float> rungs; // their heights in the world, upwards
        float top = 0;           // the upper floor's height
        V lands;                 // where one stands up there,
        bool low = false;        // crouched, as there is no room
        float roof = 0;          // the height of what is over that place
        bool is() const { return rungs.size() > 1; }
    };
    struct Hand { bool is = false, free = true; V at, from, along; float grip = 0; }; // in the world; free: it holds nothing else

    // Once a frame, before the eyes are put anywhere: `eyes` as they are, `middle` without what the head does in the room meanwhile, `feet` where the game has her.
    void frame(float dt, const Shape* there, bool may, const Hand (&hands)[2], const V& eyes, const V& middle, const V& feet) {
        using namespace gt3r::render;
        ticks_ = -1, gripped_ = -1, stepped_ = turns_ = false;
        if (there && state_ == None) shape_ = *there;
        const bool near = there && may;
        at_ += dt;
        const float up = eyes.y - shape_.top, before = dot(eyes - shape_.foot, shape_.out);
        const bool above = near && up > 0.3f && before < 0.05f; // on the upper floor
        for (int h = 0; h < 2; h++) {
            const Hand& hand = hands[h];
            const bool was = closed_[h];
            closed_[h] = hand.is && hand.grip > (was ? kLoose : kGrip);
            if (rung_[h] >= 0 && (!closed_[h] || !hand.free || !may)) lets_go(h, hands);
            const bool could = near && hand.is && hand.free && rung_[h] < 0 && (state_ == None || state_ == Hangs);
            const int at = !could ? -1 : state_ != None ? at_rung(hand.at) : above ? points_at_top(hand) : before > 0.05f ? at_rung(hand.at) : -1; // (not from behind it)
            if (at >= 0 && takes_[h] < 0 && !closed_[h]) ticks_ = h, strength_ = 0.2f; // (there it is)
            takes_[h] = at;
            if (at < 0 || was || !closed_[h]) continue; // (a hand closed elsewhere takes nothing as it passes)
            rung_[h] = at, slid_[h] = std::clamp(dot(hand.at - shape_.foot, shape_.side), -kBeside, kBeside), anchor_[h] = hand.at, takes_[h] = -1;
            gripped_ = ticks_ = h, strength_ = 0.6f, has_ = h;
            if (state_ == None) {
                to_ = middle;
                if (above) state_ = Mounts, at_ = 0;
                else state_ = Hangs, climbed_ = to_.y;
            }
        }
        const bool holds = rung_[0] >= 0 || rung_[1] >= 0;
        V heads = eyes - middle; // what the head does over that, in the room
        if (state_ == Hangs) {
            if (has_ >= 0) to_ = to_ + anchor_[has_] - hands[has_].at;
            to_ = to_ + kept_in(to_ + heads);
            // (The other hand holds on; it has let go once it is far from there.)
            for (int h = 0; h < 2; h++) if (h != has_ && rung_[h] >= 0 && length(hands[h].at - held_at(h)) > kLost + (std::abs(to_.y - middle.y))) lets_go(h, hands), ticks_ = h, strength_ = 0.3f;
            const float seen = to_.y + heads.y - shape_.top;
            sees_ = shape_.roof > 0 && seen > (sees_ ? kStillSees : kSees);
            if (std::abs(to_.y - climbed_) > kStep) stepped_ = true, climbed_ = to_.y;
            if (!may) state_ = None; // (the game has her: no fall of ours)
            else if (!holds) {
                if (sees_) {
                    state_ = Leaves, at_ = 0, sees_ = false, shifts_ = shift;
                    from_ = to_, feet_from_ = body(to_ + V{heads.x, 0, heads.z});
                    goal_ = {shape_.lands.x - heads.x, shape_.lands.y + (shape_.low ? crouched : upright), shape_.lands.z - heads.z}; // (the eyes over that place, wherever the head is)
                    takes_time_ = shifts_ ? length(goal_ - from_) / kShift : kClose + kBlack;
                }
                else state_ = None, falls_ = true;
            }
        } else if (state_ == Mounts && at_ >= kClose && !dark_) {
            // In the dark: facing it, where the hand that took it has its uppermost rung in it.
            dark_ = turns_ = true, heads = {0, heads.y, 0}; // (it begins anew over there)
            const int h = has_ >= 0 ? has_ : 1;
            anchor_[h] = rung_at(int(shape_.rungs.size()) - 1, slid_[h] * -1.0f); // (it is seen from its other side now)
            if (rung_[h] >= 0) rung_[h] = int(shape_.rungs.size()) - 1, slid_[h] *= -1.0f;
            to_ = shape_.foot + shape_.out * 0.42f, to_.y = shape_.top + 0.42f;
            places_ = h;
        } else if (state_ == Mounts && dark_) {
            // (Now the hand is where it is with the room turned: so that it has the rung. Only up and down and a little aside: it may be held anywhere.)
            if (places_ >= 0 && hands[places_].is) {
                const V off = anchor_[places_] - hands[places_].at;
                to_ = to_ + shape_.side * std::clamp(dot(off, shape_.side), -0.2f, 0.2f), to_.y = std::max(to_.y + std::clamp(off.y, -0.35f, 0.35f), shape_.top + kSees + 0.02f - heads.y); // (let go of at once, it is the step back up)
                to_ = to_ + kept_in(to_ + heads);
            }
            if (places_ >= 0) for (int h = 0; h < 2; h++) anchor_[h] = hands[h].at + (h == places_ ? to_ - middle : V{});
            places_ = -1;
            if (at_ > kClose + kBlack && (length(feet - this->feet()) < 0.15f || at_ > kClose + kWaits)) state_ = Hangs, dark_ = false, opens_ = 0, climbed_ = to_.y, sees_ = true;
        } else if (state_ == Leaves) {
            if (shifts_) to_ = from_ + (goal_ - from_) * gone();
            else if (at_ >= kClose) dark_ = true, shown_ = 0, to_ = goal_;
            if (at_ - dt >= takes_time_ && (length(feet - shape_.lands) < 0.15f || at_ > takes_time_ + kWaits)) state_ = None, opens_ = shifts_ ? 1.0f : 0.0f, dark_ = false; // (they were there for a frame)
        }
        if (state_ == None) sees_ = false, has_ = -1, rung_[0] = rung_[1] = -1;
        aside_ = {heads.x, 0, heads.z};
        opens_ = std::min(opens_ + dt / kOpen, 1.0f);
        shown_ = std::clamp(shown_ + (sees_ ? dt / 0.25f : -dt / 0.15f), 0.0f, 1.0f);
    }
    void clear() { *this = Ladder{}; }
    bool shift = false; // over the top without a blink (but not on to it from up there, where one is turned round)
    // Where it leads was found out only now.
    void leads(const Shape& s) { shape_.lands = s.lands, shape_.low = s.low, shape_.roof = s.roof; }

    bool on() const { return state_ != None; }            // the player goes as the hands (or the blink) have it: the eyes' middle to eyes(),
    const V& eyes() const { return to_; }
    V feet() const {                                       // and the game's body there,
        using namespace gt3r::render;
        if (state_ == Leaves) return dark_ ? shape_.lands : shifts_ ? feet_from_ + (shape_.lands - feet_from_) * gone() : feet_from_;
        return body(to_ + aside_);
    }
    bool low() const { return state_ == Leaves && (dark_ || shifts_) && shape_.low; } // crouched
    bool turns() const { return turns_; }                 // once: the room is to be turned, so that the head looks at the ladder:
    float way() const { return std::atan2(-shape_.out.x, -shape_.out.z); }
    bool falls() { return std::exchange(falls_, false); }   // once: both hands are open
    bool holds(int hand) const { return rung_[hand] >= 0; }
    bool takes(int hand) const { return takes_[hand] >= 0 || rung_[hand] >= 0; } // nothing else is that hand's now
    V held_at(int hand) const { return rung_at(rung_[hand], slid_[hand]); }     // where it is seen
    const Shape& shape() const { return shape_; }
    float light() const { return state_ == Mounts || (state_ == Leaves && !shifts_) ? dark_ ? 0.0f : std::max(1 - at_ / kClose, 0.0f) : opens_; }
    float spot() const { return shown_; }                  // how much of the place up there is seen
    int ticks() const { return ticks_; }                   // the hand that feels it now; -1: none
    float strength() const { return strength_; }
    int gripped() const { return gripped_; }              // the hand that just took a rung; -1: none
    bool stepped() const { return stepped_; }              // as far as from a rung to the next: her feet are heard
    // The rung that could be taken now, or that one would look for: where it shines.
    V shines(const V& eyes) const {
        for (int h = 0; h < 2; h++) if (takes_[h] >= 0) return rung_at(takes_[h], 0);
        int best = 0;
        for (int i = 1; i < int(shape_.rungs.size()); i++) if (std::abs(shape_.rungs[size_t(i)] - (eyes.y - 0.25f)) < std::abs(shape_.rungs[size_t(best)] - (eyes.y - 0.25f))) best = i;
        return rung_at(best, 0);
    }

    // Where one stands at its top: floor, room for a body and how much over it, from what is solid there. Else as far beyond as the game's own go.
    static bool find_top(Shape& s, const std::vector<Triangle>& solid) {
        using namespace gt3r::render;
        s.lands = {s.foot.x - s.out.x * 0.85f, s.top, s.foot.z - s.out.z * 0.85f}, s.low = true, s.roof = s.top + 1.2f;
        float best = -1;
        for (int k = 0; k < 9; k++) {
            const float beyond = 0.6f + 0.1f * float(k);
            const V at{s.foot.x - s.out.x * beyond, s.top, s.foot.z - s.out.z * beyond};
            float low = 1e9f, high = -1e9f, roof = 1e9f;
            for (const V& off : {V{}, s.out * 0.2f, s.out * -0.2f, s.side * 0.2f, s.side * -0.2f}) {
                float floor = -1e9f, over = 1e9f;
                for (const Triangle& t : solid) if (float y; meets(t, at.x + off.x, at.z + off.z, y)) {
                    if (y < s.top + 0.3f) floor = std::max(floor, y);
                    else over = std::min(over, y);
                }
                low = std::min(low, floor), high = std::max(high, floor), roof = std::min(roof, over);
            }
            if (high - low > 0.15f || low < s.top - 0.3f) continue; // (no floor, or its edge)
            float room = 1e9f;
            for (const Triangle& t : solid) for (const float y : {0.4f, 0.65f, 0.9f}) room = std::min(room, length(nearest(t, {at.x, high + y, at.z}) - V{at.x, high + y, at.z}));
            roof = std::min(roof, high + 3.0f);
            if (roof - high < 1.0f || room < 0.24f) continue;
            const float good = std::min(room, 0.4f) + (roof - high > 1.75f ? 1 : 0) - std::abs(beyond - 0.85f) * 0.2f;
            if (good > best) best = good, s.lands = {at.x, high, at.z}, s.low = roof - high < 1.75f, s.roof = roof;
        }
        return best > 0;
    }

    // Where a line straight up and down meets a triangle, and what of one is nearest to a point.
    static bool meets(const Triangle& t, float x, float z, float& y) { // a line straight up and down
        const float ax = t[1].x - t[0].x, az = t[1].z - t[0].z, bx = t[2].x - t[0].x, bz = t[2].z - t[0].z, d = ax * bz - az * bx;
        if (std::abs(d) < 1e-8f) return false;
        const float px = x - t[0].x, pz = z - t[0].z, u = (px * bz - pz * bx) / d, v = (ax * pz - az * px) / d;
        if (u < 0 || v < 0 || u + v > 1) return false;
        y = t[0].y + (t[1].y - t[0].y) * u + (t[2].y - t[0].y) * v;
        return true;
    }
    static V nearest(const Triangle& t, const V& p) {
        using namespace gt3r::render;
        const V ab = t[1] - t[0], ac = t[2] - t[0], n = cross(ab, ac);
        const float nn = dot(n, n);
        if (nn > 1e-14f) {
            const V q = p - n * (dot(p - t[0], n) / nn);
            if (dot(cross(ab, q - t[0]), n) >= 0 && dot(cross(t[2] - t[1], q - t[1]), n) >= 0 && dot(cross(t[0] - t[2], q - t[2]), n) >= 0) return q;
        }
        V best = t[0];
        for (int k = 0; k < 3; k++) {
            const V a = t[size_t(k)], d = t[size_t((k + 1) % 3)] - a;
            const float l = dot(d, d);
            const V q = a + d * (l > 0 ? std::clamp(dot(p - a, d) / l, 0.0f, 1.0f) : 0.0f);
            if (length(q - p) < length(best - p)) best = q;
        }
        return best;
    }

private:
    enum State { None, Hangs, Mounts, Leaves };
    float gone() const { return std::clamp(at_ / takes_time_, 0.0f, 1.0f); }
    V rung_at(int i, float along) const {
        if (shape_.rungs.empty()) return shape_.foot;
        const V p = shape_.foot + shape_.side * along;
        return {p.x, shape_.rungs[size_t(std::clamp(i, 0, int(shape_.rungs.size()) - 1))], p.z};
    }
    int at_rung(const V& hand) const {
        using namespace gt3r::render;
        const V d = hand - shape_.foot;
        if (!shape_.is() || std::abs(dot(d, shape_.out)) > kNear || std::abs(dot(d, shape_.side)) > kHalf + kPast) return -1;
        int best = -1;
        for (int i = 0; i < int(shape_.rungs.size()); i++) if (const float off = std::abs(shape_.rungs[size_t(i)] - hand.y); off < kStep / 2 + 0.03f && (best < 0 || off < std::abs(shape_.rungs[size_t(best)] - hand.y))) best = i;
        return best;
    }
    // From the upper floor its top is out of an arm's reach: a hand need only point at it.
    int points_at_top(const Hand& hand) const {
        using namespace gt3r::render;
        const int one = int(shape_.rungs.size()) - 1;
        if (!shape_.is()) return -1;
        V to = rung_at(one, 0) - hand.from;
        to.y = shape_.top + 0.1f - hand.from.y; // (where its rails come up through the floor)
        const float ahead = dot(to, hand.along);
        if (length(to) < 0.4f) return one; // (or is at them)
        return ahead > 0 && ahead < kFromTop && length(to - hand.along * ahead) < 0.35f ? one : -1;
    }
    void lets_go(int h, const Hand (&hands)[2]) {
        rung_[h] = -1;
        if (has_ != h) return;
        has_ = rung_[1 - h] >= 0 ? 1 - h : -1;
        if (has_ >= 0) anchor_[has_] = hands[has_].at; // (from where it is now: nothing jumps)
    }
    // How far the eyes are to be moved to be before the ladder and not in a wall: before its rungs up to where they are over the upper floor; never under the floor below.
    V kept_in(const V& eye) const {
        using namespace gt3r::render;
        const V d = eye - shape_.foot;
        const float out = dot(d, shape_.out), side = dot(d, shape_.side), least = eye.y > shape_.top + 0.3f ? -0.5f : 0.14f;
        V by = shape_.out * (std::clamp(out, least, 1.1f) - out) + shape_.side * (std::clamp(side, -0.6f, 0.6f) - side);
        if (to_.y < shape_.foot.y + crouched) by.y = shape_.foot.y + crouched - to_.y;
        if (shape_.roof > 0 && eye.y + by.y > std::max(shape_.roof, shape_.top + 1.0f) - 0.12f) by.y = std::max(shape_.roof, shape_.top + 1.0f) - 0.12f - eye.y;
        return by;
    }
    V body(const V& eye) const { // under the eyes, but not in the wall
        using namespace gt3r::render;
        const V d = eye - shape_.foot;
        const V p = shape_.foot + shape_.out * std::clamp(dot(d, shape_.out), 0.42f, 0.7f) + shape_.side * std::clamp(dot(d, shape_.side), -0.15f, 0.15f);
        return {p.x, std::max(eye.y - upright, shape_.foot.y), p.z};
    }

    Shape shape_;
    State state_ = None;
    V to_, anchor_[2], from_, feet_from_, goal_, aside_;
    bool shifts_ = false;
    float takes_time_ = 1;
    float at_ = 0, opens_ = 1, shown_ = 0, climbed_ = 0, strength_ = 0, slid_[2] = {};
    int rung_[2] = {-1, -1}, takes_[2] = {-1, -1}, has_ = -1, ticks_ = -1, gripped_ = -1, places_ = -1;
    bool closed_[2] = {true, true}, sees_ = false, dark_ = false, turns_ = false, falls_ = false, stepped_ = false;
};

} // namespace iso
