#pragma once

// Vents gone into and through by hand: docs/VR_MOMENTS.md, "Vents". As on a ladder (ladder.h): a hand that has gripped stays where it is in the world, and what it does in the
// room moves the player instead; of two the one that gripped last has them. Unlike there her body stays the game's: a pull is a step of her own walk, so that its walls and
// floors hold her as ever. The head is kept in by what is solid here, and pressing down on the floor raises it by a hand's breadth, no more.

#include "viewer/ladder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace iso {

// What is solid about a place, sorted by where it is over the floor: of the 18000 triangles about her in a vent a hand has to do with some dozens.
class SolidAbout {
public:
    using V = gt3r::render::Vec3;
    using Triangle = Ladder::Triangle;
    static constexpr float kCell = 0.15f;
    // Only what is over the square `half` metres about `at` is ever asked for.
    void set(std::vector<Triangle>&& all, const V& at, float half) {
        all_ = std::move(all), from_[0] = at.x - half, from_[1] = at.z - half, side_ = int(std::ceil(2 * half / kCell));
        cells_.assign(size_t(side_ * side_) + 1, 0), seen_.assign(all_.size(), 0), now_ = 0;
        for (int fill = 0; fill < 2; fill++) { // (how many are in each; then which)
            for (size_t i = 0; i < all_.size(); i++) {
                const Triangle& t = all_[i];
                int c[4];
                if (!range(std::min({t[0].x, t[1].x, t[2].x}), std::min({t[0].z, t[1].z, t[2].z}), std::max({t[0].x, t[1].x, t[2].x}), std::max({t[0].z, t[1].z, t[2].z}), c)) continue;
                for (int z = c[1]; z <= c[3]; z++) for (int x = c[0]; x <= c[2]; x++) {
                    uint32_t& n = cells_[size_t(z * side_ + x)];
                    if (fill) of_[--n] = uint32_t(i);
                    else n++;
                }
            }
            if (fill) break;
            uint32_t sum = 0;
            for (uint32_t& n : cells_) sum += n, n = sum;
            of_.resize(sum);
        }
    }
    void clear() { all_.clear(), cells_.clear(), of_.clear(), side_ = 0; }
    bool empty() const { return all_.empty(); }
    size_t size() const { return all_.size(); }
    // Each that may be in a box, once; until one says true.
    template <typename Each> bool any(const V& low, const V& high, Each each) const {
        int c[4];
        if (!range(low.x, low.z, high.x, high.z, c)) return false;
        const uint32_t now = ++now_;
        for (int z = c[1]; z <= c[3]; z++) for (int x = c[0]; x <= c[2]; x++)
            for (uint32_t k = cells_[size_t(z * side_ + x)]; k < cells_[size_t(z * side_ + x) + 1]; k++) {
                const uint32_t i = of_[k];
                if (std::exchange(seen_[i], now) == now) continue;
                const Triangle& t = all_[i];
                if (std::max({t[0].y, t[1].y, t[2].y}) < low.y || std::min({t[0].y, t[1].y, t[2].y}) > high.y) continue;
                if (each(t)) return true;
            }
        return false;
    }

private:
    bool range(float x0, float z0, float x1, float z1, int (&c)[4]) const {
        const auto cell = [&](float v, int k) { return int(std::floor((v - from_[k]) / kCell)); };
        c[0] = std::max(cell(x0, 0), 0), c[1] = std::max(cell(z0, 1), 0), c[2] = std::min(cell(x1, 0), side_ - 1), c[3] = std::min(cell(z1, 1), side_ - 1);
        return c[0] <= c[2] && c[1] <= c[3];
    }
    std::vector<Triangle> all_;
    std::vector<uint32_t> cells_, of_; // where each cell's begin in the second: numbers of triangles
    mutable std::vector<uint32_t> seen_;
    mutable uint32_t now_ = 0;
    float from_[2] = {};
    int side_ = 0;
};

class Crawl {
public:
    using V = gt3r::render::Vec3;
    using Triangle = Ladder::Triangle;
    static constexpr float kGrip = 0.55f, kLoose = 0.35f;  // a grip closes, and opens
    static constexpr float kOver = 0.14f, kSunk = 0.4f;    // metres: the middle of a hand that takes the floor is no higher over it, and no deeper in it (the real one meets no floor there)
    static constexpr float kFast = 3.0f;                   // m/s: no pull is quicker
    static constexpr float kPush = 0.1f;                   // metres: how far up from the floor one can press oneself
    static constexpr float kHead = 0.14f;                  // metres about the middle between the eyes that nothing comes into
    static constexpr float kLost = 0.65f;                  // a hand so far from where it only holds on has let go
    static constexpr float kWide = 0.42f;                  // half of the front's edge that can be gripped
    static constexpr float kStands = 1.06f;                // metres from an opening's middle: as near as she comes without a hand,
    static constexpr float kWithin = 0.9f;                 // and from here on she is in it
    static constexpr float kAsk = 2.4f;                    // from here on its front shows where the hands go

    // An opening in a wall. Its front's edge is `front` metres out of its middle, along `out`, and `sill` high in the world; side: to the right of who stands before it.
    struct Opening {
        V middle, out, side;
        float front = 0.69f, sill = 0;
        // Of a point: how far out, how far aside, how far up from its middle.
        V local(const V& p) const { using namespace gt3r::render; const V d = p - middle; return {dot(d, out), dot(d, side), d.y}; }
        V at(float a, float b, float y) const { const V p = middle + out * a + side * b; return {p.x, y, p.z}; }
    };
    // held: in the world, as it is seen; bare: without what keeps the head in (kept()); room: its height in the player's room.
    struct Hand { bool is = false, free = true; V at, bare; float room = 0, grip = 0; };
    struct Place { bool is = false, edge = false; V at; };           // of the floor, or of the front's edge
    struct Shown { Place place; float much = 0; };                   // a hand's silhouette: where one is to take hold

    // Once a frame. near: the nearest opening, if one is; open: it can be gone into; in: the game has her in a vent; eyes: as they are, bare: without kept(); body: where her
    // feet are; way: into the vent, or where the head looks, level; turned: the room was, since the last time; teaches: the floor's silhouettes are still wanted.
    void frame(float dt, const Opening* near, bool open, bool in, bool may, const Hand (&hands)[2], const V& eyes, const V& bare, const V& body, const V& way, bool turned, bool teaches, const SolidAbout& solid) {
        using namespace gt3r::render;
        ticks_ = gripped_ = -1, step_ = {}, taught_ = false;
        const V of_eyes = near ? near->local(eyes) : V{9, 9, 9}, of_body = near ? near->local(body) : V{9, 9, 9};
        const bool goes = near && open && std::abs(of_body.y) < 0.6f; // (before it or in it, not beside it)
        in_ = may && (in || (goes && of_body.x < kWithin && of_body.x > -1.2f));
        const bool here = may && (in_ || goes);
        for (int h = 0; h < 2; h++) {
            const Hand& hand = hands[h];
            const bool was = closed_[h];
            closed_[h] = hand.is && hand.grip > (was ? kLoose : kGrip);
            if (holds_[h].is && (!closed_[h] || !hand.free || !here)) lets_go(h, hands);
            Place at;
            if (here && hand.is && hand.free && !holds_[h].is) at = takes_at(near, goes, in_, hand.at, of_eyes, eyes, solid);
            if (at.is && !takes_[h].is && !closed_[h]) ticks_ = h, strength_ = 0.2f;
            takes_[h] = at;
            if (!at.is || was || !closed_[h]) continue; // (a hand closed elsewhere takes nothing as it passes)
            holds_[h] = at, anchor_[h] = hand.bare, room_[h] = hand.room, takes_[h] = {}, has_ = h;
            gripped_ = ticks_ = h, strength_ = 0.6f;
            if (!at.edge && teaches && in) learns(h);
        }
        float up = 0;
        if (has_ >= 0) {
            if (turned) for (int h = 0; h < 2; h++) anchor_[h] = hands[h].bare; // (turned about the head, the hand is elsewhere: it has the same place from there)
            V d = anchor_[has_] - hands[has_].bare;
            d.y = 0;
            const float far = length(d), most = kFast * dt;
            step_ = far > most ? d * (most / far) : d;
            up = std::clamp(room_[has_] - hands[has_].room, 0.0f, kPush);
            for (int h = 0; h < 2; h++) if (h != has_ && holds_[h].is) if (const V off = hands[h].at - holds_[h].at; std::hypot(off.x, off.z) > kLost) lets_go(h, hands), ticks_ = h, strength_ = 0.3f;
        }
        push_ += (up - push_) * (1 - std::exp(-dt / (has_ >= 0 ? 0.03f : 0.12f)));
        // What keeps the head in: only here, as elsewhere the player's own wall is the game's business.
        V kept{0, push_, 0};
        if (may && (in || (goes && of_eyes.x < near->front + 0.25f && of_body.x > -1.2f))) {
            const V from{body.x, near && std::abs(of_body.x) < kStands ? std::max(body.y + 0.55f, near->middle.y) : body.y + 0.55f, body.z};
            kept = kept + kept_in(from, bare + kept, solid);
        }
        const V to = kept - kept_;
        const float far = length(to), most = 5 * dt;
        kept_ = far > most ? kept_ + to * (most / far) : kept;
        shows(dt, goes ? near : nullptr, in, teaches, of_eyes, of_body, bare, way, solid);
    }
    void clear() { const auto was = kept_; *this = {}; kept_ = was; }
    // Nothing of a vent is near: what the head was kept by is given back.
    void leaves(float dt) { const auto was = kept_; *this = {}; kept_ = was * std::exp(-dt / 0.05f); if (gt3r::render::length(kept_) < 0.001f) kept_ = {}; }

    bool in() const { return in_; }                           // she is in one, or in its opening: low, and the stick does not walk her
    bool on() const { return has_ >= 0; }                     // a hand has her
    const V& step() const { return step_; }                   // metres that the eyes, and she, are to go in this frame
    const V& kept() const { return kept_; }                   // what the eyes are moved by over that
    bool holds(int hand) const { return holds_[hand].is; }
    bool takes(int hand) const { return takes_[hand].is || holds_[hand].is; }
    const Place& held(int hand) const { return holds_[hand]; }
    const Shown& shown(int hand) const { return shown_[hand]; }
    int ticks() const { return ticks_; }
    float strength() const { return strength_; }
    int gripped() const { return gripped_; }                  // the hand that just took hold; -1: none
    bool taught() const { return taught_; }                   // once: both grabs of the floor were done
    // How she may walk by the stick: not into an opening, nor in a vent; out of its front as she comes out. `wish`: over the world's x and z.
    static bool stops(const Opening* near, bool open, bool in, const V& body, float (&wish)[2]) {
        if (!near) { if (in) wish[0] = wish[1] = 0; return in; }
        const V l = near->local(body);
        const float outward = wish[0] * near->out.x + wish[1] * near->out.z;
        if (in || (open && l.x > -1.2f && l.x < kWithin && std::abs(l.y) < 0.6f)) {
            if (l.x > 0.6f && outward > 0) return false;
            wish[0] = wish[1] = 0;
            return true;
        }
        if (!open || l.x > kStands + 0.03f || l.x < 0 || std::abs(l.y) > 0.6f || outward >= 0) return false;
        wish[0] -= near->out.x * outward, wish[1] -= near->out.z * outward;
        return true;
    }

    // The highest floor under a point, from `above` over it down to `below` under it; and none too steep (the sides of an opening's ring, low down, are not). False: there is none.
    static bool ground(const V& p, float above, float below, const SolidAbout& solid, float& y) {
        using namespace gt3r::render;
        bool is = false;
        solid.any({p.x, p.y - below, p.z}, {p.x, p.y + above, p.z}, [&](const Triangle& t) {
            if (float at; Ladder::meets(t, p.x, p.z, at) && at < p.y + above && at > p.y - below && (!is || at > y)) {
                const V n = cross(t[1] - t[0], t[2] - t[0]);
                if (std::abs(n.y) > 0.5f * length(n)) is = true, y = at;
            }
            return false;
        });
        return is;
    }
    // Where the edge of an opening's front is, from what is solid there: the first place, coming from outside, under which something is about half a metre high.
    static bool find_front(Opening& o, const SolidAbout& solid) {
        for (float a = 1.0f; a > 0.1f; a -= 0.02f) if (float y; ground(o.at(a, 0, o.middle.y), 0, 0.62f, solid, y)) { o.front = a, o.sill = y; return true; }
        return false;
    }
    // How far a head is to be moved to be in nothing solid: it goes from `from`, where there is room, to `to`, and slides along what it meets.
    static V kept_in(const V& from, const V& to, const SolidAbout& solid) {
        using namespace gt3r::render;
        const V way = to - from;
        const int steps = std::max(int(std::ceil(length(way) / 0.07f)), 1);
        V p = from;
        for (int i = 0; i < steps; i++) {
            p = p + way * (1.0f / float(steps));
            for (int k = 0; k < 4; k++) { // out of the nearest, some times over: in a corner there are two
                float least = kHead;
                V off{};
                solid.any(p - V{kHead, kHead, kHead}, p + V{kHead, kHead, kHead}, [&](const Triangle& t) {
                    if (const V d = p - Ladder::nearest(t, p); dot(d, d) < least * least) least = length(d), off = d;
                    return false;
                });
                if (least >= kHead - 1e-4f || least < 1e-5f) break;
                p = p + off * ((kHead - least) / least);
            }
        }
        return p - to;
    }

private:
    static bool sees(const V& from, const V& to, const SolidAbout& solid) { // nothing between them
        using namespace gt3r::render;
        const V d = to - from;
        return !solid.any({std::min(from.x, to.x), std::min(from.y, to.y), std::min(from.z, to.z)}, {std::max(from.x, to.x), std::max(from.y, to.y), std::max(from.z, to.z)}, [&](const Triangle& t) {
            const V e = t[1] - t[0], f = t[2] - t[0], p = cross(d, f);
            const float by = dot(e, p);
            if (std::abs(by) < 1e-9f) return false;
            const V s = from - t[0], q = cross(s, e);
            const float u = dot(s, p) / by, v = dot(d, q) / by, at = dot(f, q) / by;
            return u >= 0 && v >= 0 && u + v <= 1 && at > 0.001f && at < 0.999f;
        });
    }
    static Place takes_at(const Opening* near, bool goes, bool in, const V& hand, const V& of_eyes, const V& eyes, const SolidAbout& solid) {
        if (goes) if (const V l = near->local(hand); of_eyes.x > near->front - 0.12f && std::abs(l.x - near->front) < 0.15f && std::abs(l.y) < kWide + 0.05f && hand.y - near->sill < kOver && hand.y - near->sill > -0.22f)
            return {true, true, near->at(near->front, std::clamp(l.y, -kWide + 0.06f, kWide - 0.06f), near->sill)};
        const bool passage = goes && std::abs(near->local(hand).y) < 0.5f && near->local(hand).x < near->front && near->local(hand).x > -1;
        if (!in && !passage) return {};
        // (There, or a little aside of it: at a step in the floor it slips to one side.)
        for (const V& off : {V{}, V{0.05f, 0, 0}, V{-0.05f, 0, 0}, V{0, 0, 0.05f}, V{0, 0, -0.05f}}) {
            float y = 0;
            const V p = hand + off;
            if (ground(p, kSunk, kOver, solid, y) && y < eyes.y - 0.15f && sees(eyes, {p.x, y + 0.06f, p.z}, solid)) return {true, false, {p.x, y, p.z}};
        }
        return {};
    }
    void lets_go(int h, const Hand (&hands)[2]) {
        holds_[h] = {};
        if (has_ != h) return;
        has_ = holds_[1 - h].is ? 1 - h : -1;
        if (has_ >= 0) anchor_[has_] = hands[has_].bare, room_[has_] = hands[has_].room; // (from where it is now: nothing jumps)
    }
    // The floor taken, the first time in a vent: by one hand, then by the other.
    void learns(int h) {
        if (learnt_ < 0) learnt_ = h, second_ = {};
        else if (h != learnt_) learnt_ = -1, taught_ = true;
    }
    // Where the hands go is shown: at the front's edge for both as one comes to it; then, the first time, on the floor for one hand and after it for the other.
    void shows(float dt, const Opening* near, bool in, bool teaches, const V& of_eyes, const V& of_body, const V& eyes, const V& way, const SolidAbout& solid) {
        using namespace gt3r::render;
        const bool front = near && !in && of_eyes.x > near->front - 0.12f && std::hypot(of_eyes.x, of_eyes.y) < kAsk && of_body.x > 0.3f;
        for (int h = 0; h < 2; h++) {
            Place want;
            if (front) { if (!holds_[h].is) want = {true, true, near->at(near->front, h ? 0.19f : -0.19f, near->sill)}; }
            else if (teaches && in_ && !taught_) {
                const int next = learnt_ < 0 ? 1 : 1 - learnt_;
                if (h == next && !holds_[h].is) want = on_floor(h, eyes, way, solid);
            }
            Shown& s = shown_[h];
            if (s.much <= 0) s.place = want;
            const bool there = want.is && s.place.is && want.edge == s.place.edge && length(want.at - s.place.at) < 0.02f; // (else it goes, and comes again elsewhere)
            s.much = std::clamp(s.much + (there ? dt / 0.3f : -dt / 0.15f), 0.0f, 1.0f);
        }
    }
    // Before the eyes, that hand's side; it stays there until one is past it.
    Place on_floor(int h, const V& eyes, const V& way, const SolidAbout& solid) {
        using namespace gt3r::render;
        if (second_.is && second_for_ == h) if (const V d = second_.at - eyes; std::hypot(d.x, d.z) < 0.9f && dot(d, way) > 0.05f) return second_;
        second_ = {};
        const V right = cross(V{0, 1, 0}, way); // (the game's world is left-handed: up by ahead is to the right)
        for (const float ahead : {0.42f, 0.5f, 0.34f, 0.26f, 0.18f}) {
            V p = eyes + way * ahead + right * (h ? 0.17f : -0.17f);
            float y = 0;
            if (!ground(p, 0, 1.0f, solid, y) || !sees(eyes, {p.x, y + 0.06f, p.z}, solid)) continue;
            bool even = true; // (under all of the hand)
            for (const V& off : {way * 0.11f, way * -0.08f, right * 0.06f, right * -0.06f}) if (float at; !ground(p + off, 0, 1.0f, solid, at) || std::abs(at - y) > 0.012f) even = false;
            if (!even || !sees(eyes, V{p.x, y + 0.03f, p.z} - way * 0.08f, solid)) continue; // (and all of it is seen)
            second_ = {true, false, {p.x, y, p.z}}, second_for_ = h;
            break;
        }
        return second_;
    }

    Place holds_[2], takes_[2], second_;
    Shown shown_[2];
    V anchor_[2], step_, kept_;
    float room_[2] = {}, push_ = 0, strength_ = 0;
    int has_ = -1, ticks_ = -1, gripped_ = -1, learnt_ = -1, second_for_ = -1;
    bool closed_[2] = {true, true}, in_ = false, taught_ = false;
};

} // namespace iso
