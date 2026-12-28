#pragma once

// A hand on a ladder's rung, and one that is only near: docs/VR_MOMENTS.md, "Ladders". The rungs are thick (57 mm by 60, their corners cut), so a fist does not close round one:
// the palm lies on it, the fingers go over it and down its far side, the thumb along it. Three such ways, for a palm before it, over its edge and on top of it, were fitted to
// the skin of her hands at their size in play: nothing of it is more than 0.7 mm in the rung. An open hand stops at the rungs and the rails.

#include "render/hand_rig.h"
#include "viewer/ladder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace iso {

struct RungHold { int way = -1; bool under = false; };

class RungGrip {
public:
    using V = gt3r::render::Vec3;
    static constexpr float kHigh = 0.0285f, kDeep = 0.03f, kRail = 0.205f; // half a rung, up and out; from the middle to a rail's inner side
    static constexpr float kFitted = 1.2f;                                 // HandPose::size that the ways were fitted at
    static constexpr float kEases = 0.09f;                                 // seconds: onto the rung, off it, and from one way to the next

    // turn: from a palm before it, the fingers up (0), to one on top, the fingers away (a quarter turn). ahead, gap: the middle of the hand is so far below the rung's middle and before it.
    struct Way { float turn, ahead, gap, lean, bent[5][3], across; };
    static constexpr Way kWays[3] = {
        {0.0f, 0.0007f, 0.0351f, 0.039f, {{-0.30f, 0.11f, 0.61f}, {0.86f, 0.52f, 0.02f}, {0.87f, 0.47f, 0.16f}, {0.78f, 0.54f, 0.21f}, {1.08f, 0.04f, 0.42f}}, -0.50f},
        {0.7853982f, 0.0140f, 0.0341f, -0.099f, {{-0.26f, 0.00f, 0.46f}, {0.68f, 0.54f, 0.28f}, {0.57f, 0.63f, 0.40f}, {0.84f, 0.10f, 0.93f}, {0.51f, 0.48f, 0.50f}}, -0.50f},
        {1.5707963f, 0.0111f, 0.0319f, -0.091f, {{-0.30f, 0.00f, 0.37f}, {0.69f, 0.52f, 0.57f}, {0.54f, 0.68f, 0.59f}, {0.85f, 0.15f, 0.82f}, {0.39f, 0.73f, 0.32f}}, -0.50f},
    };

    // How a hand that points so holds it: which way, and from under it (the thumb then points outwards), the same turned over. `was`: the one it has (-1: none), kept until another is clearly nearer.
    using Hold = RungHold;
    static Hold choose(const Ladder::Shape& s, int hand, const V& ahead, const V& thumb, const Hold& was = {}) {
        using namespace gt3r::render;
        const V along = cross(s.out * -1.0f, V{0, 1, 0}) * (hand ? 1.0f : -1.0f); // the thumb's side of a palm before it, the fingers up
        Hold is;
        is.under = was.way >= 0 ? was.under : dot(thumb, along) < 0;
        const float turn = std::atan2(-dot(ahead, s.out), ahead.y * (is.under ? -1.0f : 1.0f));
        const auto off = [&](int w) { return std::abs(std::remainder(turn - kWays[w].turn, 6.2831853f)); };
        for (int w = 0; w < 3; w++) if (is.way < 0 || off(w) < off(is.way)) is.way = w;
        if (was.way >= 0 && off(was.way) < off(is.way) + 0.45f) is.way = was.way;
        return is;
    }
    // Where the hand is then, `at`: the rung's middle where it has it.
    static HandPose pose(const Ladder::Shape& s, const V& at, int hand, const Hold& hold, float size) {
        using namespace gt3r::render;
        const Way& w = kWays[size_t(std::max(hold.way, 0))];
        const float c = std::cos(w.turn), n = std::sin(w.turn), larger = size / kFitted;
        const V up{0, hold.under ? -1.0f : 1.0f, 0}, ahead = up * c - s.out * n, palm = up * -n - s.out * c, thumb = cross(palm, ahead) * (hand ? 1.0f : -1.0f);
        HandPose to;
        to.is = true, to.size = size;
        to.ahead = ahead * std::cos(w.lean) + thumb * std::sin(w.lean), to.thumb = thumb * std::cos(w.lean) - ahead * std::sin(w.lean);
        to.at = at - palm * (kDeep + (w.gap - kDeep) * larger) - ahead * ((w.ahead + kHigh) * larger - kHigh); // (a larger hand is as much more of it, the rung is as it was)
        for (int f = 0; f < 5; f++) std::copy_n(w.bent[f], 3, to.bent[f]);
        to.across = w.across;
        return to;
    }

    struct Ball { V at; float radius; };
    // What there is of a hand, as balls in the world: its fingers, its palm and the wrist.
    static void balls(const HandRig& rig, int hand, const HandPose& is, std::vector<Ball>& out) {
        using namespace gt3r::render;
        out.clear();
        const HandRig::Hand& r = rig.at_rest(hand);
        const V ahead = normalize(is.ahead), thumb = normalize(is.thumb - ahead * dot(is.thumb, ahead)), palm = cross(ahead, thumb) * (hand ? 1.0f : -1.0f); // (as HandRig::pose)
        const auto world = [&](const V& q) { const V d = q - r.middle; return is.at + (ahead * dot(r.ahead, d) + thumb * dot(r.thumb, d) + palm * dot(r.palm, d)) * is.size; };
        const HandRig::Fingers f = rig.fingers(hand, is.bent, is.across);
        for (int i = 0; i < 5; i++) for (int k = 0; k < 3; k++) for (const float u : {0.33f, 0.67f, 1.0f}) out.push_back({world(f.at[i][k] + (f.at[i][k + 1] - f.at[i][k]) * u), r.flesh[i][k] * is.size});
        for (const float a : {0.03f, 0.0f, -0.03f}) for (const float t : {0.025f, -0.025f}) out.push_back({world(r.middle + r.ahead * a + r.thumb * t + r.palm * (r.skin - 0.012f)), 0.012f * is.size});
        for (const float a : {-0.065f, -0.1f}) out.push_back({world(r.middle + r.ahead * a + r.palm * (r.skin - 0.02f)), 0.022f * is.size});
    }
    // How far an open hand is to be moved to be in none of its bars: out from it, or up or down past a rung, whichever is less; a hand that has come through between two is
    // let be behind them. `was`: what it was moved by last, so that it does not go to and fro between two ways.
    static V kept_out(const Ladder::Shape& s, const std::vector<Ball>& hand, const V& was = {}) {
        using namespace gt3r::render;
        const auto in = [&](const Ball& b, float up, bool rails, float* out_by) { // moved so far up; how far out it must go to be clear
            const V d = b.at - s.foot;
            const float side = std::abs(dot(d, s.side)), out = dot(d, s.out), y = b.at.y + up;
            bool there = rails && side > kRail - b.radius && side < Ladder::kHalf + b.radius && y > s.foot.y && y < s.top + 0.9f;
            if (side < Ladder::kHalf) for (const float r : s.rungs) there |= std::abs(y - r) < kHigh + b.radius * 0.8f;
            if (!there || std::abs(out) > kDeep + b.radius) return false;
            if (out_by) *out_by = std::max(*out_by, kDeep + b.radius - out);
            return true;
        };
        float out = 0;
        bool rail = false;
        for (const Ball& b : hand) if (in(b, 0, true, &out)) rail |= std::abs(dot(b.at - s.foot, s.side)) > kRail - b.radius;
        if (out <= 0) return {};
        const V by = s.out * out;
        float least = out * (dot(was, s.out) > 0.002f ? 0.5f : 1.0f);
        V best = by;
        if (!rail) for (const float way : {1.0f, -1.0f}) for (float up = 0.004f; up < 0.05f; up += 0.004f) {
            const float cost = up * 1.2f * (was.y * way > 0.002f ? 0.5f : 1.0f);
            if (cost >= least) break;
            if (std::none_of(hand.begin(), hand.end(), [&](const Ball& b) { return in(b, up * way, false, nullptr); })) { least = cost, best = {0, up * way, 0}; break; }
        }
        return best;
    }
};

} // namespace iso
