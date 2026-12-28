#pragma once

// A hand flat on a floor, and one over the edge of a vent's front: docs/VR_MOMENTS.md, "Vents". How far each finger is bent for that is found from the skin of her hands: joint
// after joint from the root, until what follows it lies on what is there.

#include "render/hand_rig.h"
#include "viewer/crawl.h"
#include "viewer/rung_grip.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace iso {

class CrawlGrip {
public:
    using V = gt3r::render::Vec3;
    static constexpr float kFitted = 1.2f;  // HandPose::size it is found for
    static constexpr float kTips = 0.75f;   // radians that a hand at an edge is tipped up over it: its palm before the edge, its fingers on what is behind that

    bool ready() const { return ready_; }
    // Once, with the hands known.
    void fit(const HandRig& rig) {
        for (int edge = 0; edge < 2; edge++) for (int h = 0; h < 2; h++) {
            HandPose& p = fitted_[edge][h];
            p = HandPose{};
            p.is = true, p.size = kFitted;
            turned(p, h, {0, 0, 1}, edge);
            for (int f = 0; f < 5; f++) p.bend(f, 0);
            p.across = edge ? 0.1f : 0;
            rests(rig, h, p, edge);
            for (int round = 0; round < 2; round++) { // (the palm first: it bears on it; then the fingers come down to it, and what is still in it lifts the hand)
                for (int f = 1; f < 5; f++) finger(rig, h, p, edge, f);
                HandPose best = p; // (the thumb can also be swung to the side)
                float least = 1e9f;
                for (float a = -0.7f; a <= 0.71f; a += 0.1f) {
                    HandPose is = p;
                    is.across = a;
                    if (const float bad = finger(rig, h, is, edge, 0) + 0.004f * std::abs(a); bad < least) least = bad, best = is;
                }
                p = best;
                if (!round) rests(rig, h, p, edge);
            }
        }
        ready_ = true;
    }
    // Of a hand there, the fingers pointing `ahead` (level).
    HandPose pose(int hand, const V& at, bool edge, const V& ahead, float size) const {
        HandPose p = fitted_[edge][hand];
        const V was = p.at;
        turned(p, hand, ahead, edge);
        const V right = gt3r::render::cross(V{0, 1, 0}, ahead);
        p.at = at + (right * was.x + V{0, was.y, 0} + ahead * was.z) * (size / kFitted), p.size = size;
        return p;
    }
    // How deep the deepest of a hand is in that, metres.
    static float deepest(const HandRig& rig, int hand, const HandPose& p, bool edge) {
        std::vector<RungGrip::Ball> all;
        RungGrip::balls(rig, hand, p, all);
        float least = 1e9f;
        for (const auto& b : all) least = std::min(least, over(b.at, edge) - b.radius);
        return -least;
    }

private:
    // How far a point is out of the floor (y < 0), or out of a front's edge: what is behind it (y < 0 and z > 0), and the bar along it, 10 cm high, round, and 3 cm before it.
    static float over(const V& p, bool edge) {
        if (!edge) return p.y;
        const float bar = std::hypot(p.y + 0.05f, p.z - 0.017f) - 0.05f;
        if (p.y <= 0 && p.z >= 0) return std::min(-std::min(-p.y, p.z), bar);
        return std::min(std::hypot(std::max(p.y, 0.0f), std::max(-p.z, 0.0f)), bar);
    }
    static void turned(HandPose& p, int h, const V& ahead, bool edge) {
        using namespace gt3r::render;
        const float a = edge ? kTips : 0.0f;
        p.ahead = ahead * std::cos(a) + V{0, std::sin(a), 0};
        const V palm = ahead * std::sin(a) - V{0, std::cos(a), 0};
        p.thumb = cross(palm, p.ahead) * (h ? 1.0f : -1.0f);
    }
    // One finger bent so that it lies on what is there; how badly it does.
    static float finger(const HandRig& rig, int h, HandPose& p, bool edge, int f) {
        float best = 1e9f;
        for (int k = 0; k < 3; k++) {
            float is = p.bent[f][k];
            best = 1e9f;
            for (float b = -0.3f; b <= (k ? 0.8f : 1.0f); b += 0.05f) {
                p.bent[f][k] = b;
                const float off = away(rig, h, p, edge, f, 0), on = away(rig, h, p, edge, f, k);
                const float bad = (off < 0 ? -off * 6 : 0) + std::abs(on) + 0.002f * std::abs(b);
                if (bad < best) best = bad, is = b;
            }
            p.bent[f][k] = is;
        }
        return best;
    }
    // A finger from its joint k on: how far the nearest of it is out of what is there, the farther parts counted too, so that it comes to lie on it.
    static float away(const HandRig& rig, int h, const HandPose& p, bool edge, int f, int k) {
        std::vector<RungGrip::Ball> all;
        RungGrip::balls(rig, h, p, all);
        float least = 1e9f;
        for (size_t i = size_t(f * 9 + k * 3); i < size_t(f * 9 + 9); i++) least = std::min(least, over(all[i].at, edge) - all[i].radius);
        return least;
    }
    // The palm put on it: moved along the way the palm looks (for a floor, down) until the nearest of it is there.
    static void rests(const HandRig& rig, int h, HandPose& p, bool edge) {
        using namespace gt3r::render;
        const V palm = cross(p.ahead, p.thumb) * (h ? 1.0f : -1.0f);
        std::vector<RungGrip::Ball> all;
        float low = -0.12f, high = 0.12f;
        for (int i = 0; i < 24; i++) {
            const float at = (low + high) / 2;
            p.at = palm * -at;
            RungGrip::balls(rig, h, p, all);
            float least = 1e9f;
            for (size_t b = 45; b < 51; b++) least = std::min(least, over(all[b].at, edge) - all[b].radius); // (its palm's)
            (least > 0 ? high : low) = at;
        }
        p.at = palm * -high;
    }
    HandPose fitted_[2][2];
    bool ready_ = false;
};

} // namespace iso
