// Ladders climbed hand over hand (viewer/ladder.h).
#include "test_framework.h"

#include "viewer/ladder.h"

using namespace iso;
using V = Ladder::V;
using namespace gt3r::render;

namespace {

bool near(float a, float b, float by) { return std::abs(a - b) < by; }

// A ladder 3.2 m high at the world's middle, climbed towards -z.
Ladder::Shape shape() {
    Ladder::Shape s;
    s.foot = {0, 0, 0}, s.out = {0, 0, 1}, s.side = {1, 0, 0}, s.top = 3.2f, s.lands = {0, 3.2f, -0.85f}, s.roof = 5.6f;
    for (int i = 0; i < 8; i++) s.rungs.push_back(0.35f + 0.4f * float(i));
    return s;
}
// Who climbs: hands and head in the room, the room somewhere in the world, as the viewer has it.
struct Player {
    Ladder ladder;
    Ladder::Shape is = shape();
    V head{0, 1.49f, 0.5f}, first{}, room{}, feet{0, 0, 0.5f}, hand[2] = {{-0.15f, 1.2f, 0.3f}, {0.15f, 1.2f, 0.3f}}, along{0, 0, -1};
    V last{};
    float grip[2] = {}, least = 1, turned = 0, quickest = 0;
    bool free[2] = {true, true}, may = true;
    int fell = 0, feet_heard = 0;
    V at(int h) const { return room + hand[h]; }
    V eyes() const { return room + head; }
    void step(float seconds) {
        for (float t = 0; t < seconds - 1e-4f; t += 1 / 72.0f) {
            Ladder::Hand by[2];
            for (int h = 0; h < 2; h++) by[h] = {true, free[h], at(h), at(h), along, grip[h]};
            const bool was = ladder.on();
            const V off = was ? V{head.x - first.x, 0, head.z - first.z} : V{}, middle = eyes() - off - V{0, head.y - 1.49f, 0};
            ladder.frame(1 / 72.0f, &is, may, by, eyes(), middle, feet);
            if (ladder.turns()) turned = ladder.way();
            if (!was || ladder.turns()) first = {head.x, 1.49f, head.z};
            if (ladder.on()) quickest = std::max(quickest, was && !ladder.turns() ? length(ladder.eyes() - last) * 72 : 0.0f), last = ladder.eyes(), room = last - first, feet = feet + (ladder.feet() - feet) * 0.5f;
            fell += ladder.falls(), feet_heard += ladder.stepped(), least = std::min(least, ladder.light());
        }
    }
    void reach(int h, float up, float aside) { hand[h] = V{aside, up, 0.02f} - room; }     // to a place in the world
    void move(int h, V by, float seconds) { for (int k = 0; k < 20; k++) hand[h] = hand[h] + by * 0.05f, step(seconds / 20); }
    // One pull after the other, until the eyes are so high.
    void climb(float to) {
        for (int k = 0, h = 1; eyes().y < to && k < 40; k++, h = 1 - h) {
            float up = 0;
            for (const float r : is.rungs) if (r < eyes().y + 0.15f) up = r;
            reach(h, up, h ? 0.15f : -0.15f), step(0.05f), grip[h] = 1, step(0.05f), grip[1 - h] = 0, step(0.05f), move(h, {0, -0.4f, 0}, 0.4f);
        }
    }
};

} // namespace

TEST(ladder_the_hand_stays_and_the_player_moves) {
    Player p;
    p.reach(1, 1.55f, 0.15f), p.step(0.05f);
    CHECK(p.ladder.takes(1) && !p.ladder.on());
    p.grip[1] = 1, p.step(0.05f);
    CHECK(p.ladder.on() && p.ladder.holds(1));
    const V was = p.at(1), eyes = p.eyes(), seen = p.ladder.held_at(1);
    p.move(1, {0.05f, -0.4f, 0.1f}, 0.5f);
    CHECK(length(p.at(1) - was) < 0.001f && length(p.ladder.held_at(1) - seen) < 0.001f);
    CHECK(near(p.eyes().y - eyes.y, 0.4f, 0.001f) && near(p.eyes().x - eyes.x, -0.05f, 0.001f) && near(p.eyes().z - eyes.z, -0.1f, 0.001f));
    CHECK(near(p.feet.y, 0.4f, 0.01f) && near(p.feet.z, 0.42f, 0.01f)); // (her body stays out of the wall)
    p.head.y -= 0.2f, p.step(0.05f); // the head is one's own
    CHECK(near(p.eyes().y - eyes.y, 0.2f, 0.001f) && p.feet_heard == 0);
}
TEST(ladder_the_last_to_grip_has_the_player) {
    Player p;
    p.reach(1, 1.55f, 0.15f), p.step(0.05f), p.grip[1] = 1, p.step(0.05f), p.move(1, {0, -0.3f, 0}, 0.3f);
    p.reach(0, 1.95f, -0.15f), p.step(0.05f), p.grip[0] = 1, p.step(0.05f);
    CHECK(p.ladder.holds(0) && p.ladder.holds(1));
    float up = p.eyes().y;
    p.move(1, {0, -0.2f, 0}, 0.2f); // the one that only holds on
    CHECK(near(p.eyes().y, up, 0.001f));
    p.move(0, {0, -0.2f, 0}, 0.2f);
    CHECK(near(p.eyes().y, up + 0.2f, 0.001f));
    up = p.eyes().y, p.grip[0] = 0, p.step(0.1f);
    CHECK(p.ladder.on() && near(p.eyes().y, up, 0.001f)); // the other takes over: nothing jumps
    p.move(1, {0, -0.1f, 0}, 0.2f);
    CHECK(near(p.eyes().y, up + 0.1f, 0.001f));
    p.hand[1] = p.hand[1] + V{0, 0, 2}, p.reach(0, 1.95f, -0.15f);
}
TEST(ladder_one_hand_too_far_has_let_go) {
    Player p;
    p.reach(1, 1.55f, 0.15f), p.step(0.05f), p.grip[1] = 1, p.step(0.05f);
    p.reach(0, 1.55f, -0.15f), p.step(0.05f), p.grip[0] = 1, p.step(0.05f);
    p.move(1, {0.3f, 0, 0.9f}, 0.3f);
    CHECK(p.ladder.on() && p.ladder.holds(0) && !p.ladder.holds(1));
}
TEST(ladder_let_go_of_is_a_fall) {
    Player p;
    p.climb(2.8f);
    CHECK(p.ladder.on() && p.ladder.spot() == 0 && p.feet_heard >= 2);
    p.grip[0] = p.grip[1] = 0, p.step(0.1f);
    CHECK(!p.ladder.on() && p.fell == 1 && p.least > 0.99f);
    // And caught again on the way down.
    p.room.y -= 0.5f, p.reach(1, p.is.rungs[4], 0.1f), p.step(0.02f), p.grip[1] = 1, p.step(0.05f);
    CHECK(p.ladder.on() && p.ladder.holds(1));
}
TEST(ladder_at_its_top_is_a_step_up) {
    Player p;
    p.climb(3.7f);
    p.step(0.4f);
    CHECK(p.ladder.on() && p.ladder.spot() > 0.99f);
    p.grip[0] = p.grip[1] = 0, p.step(0.05f);
    CHECK(p.ladder.on() && p.fell == 0 && p.ladder.light() < 1 && length(p.ladder.feet() - p.is.lands) > 0.3f); // (the eyes are not shut yet)
    p.step(0.6f);
    CHECK(p.least == 0 && !p.ladder.on() && p.fell == 0 && length(p.feet - p.is.lands) < 0.15f && near(p.eyes().y, p.is.top + p.ladder.upright, 0.01f) && near(p.eyes().z, p.is.lands.z, 0.01f));
    CHECK(p.ladder.light() > 0.99f && p.ladder.spot() == 0);
}
TEST(ladder_a_step_up_by_a_shift) {
    for (const bool low : {false, true}) {
        Player p;
        p.is.low = low;
        p.climb(3.7f), p.step(0.4f), p.ladder.shift = true, p.quickest = 0;
        const V from = p.eyes();
        p.grip[0] = p.grip[1] = 0, p.step(0.1f);
        CHECK(p.ladder.on() && p.ladder.light() == 1 && p.ladder.low() == low);
        const V to{p.is.lands.x, p.is.top + (low ? p.ladder.crouched : p.ladder.upright), p.is.lands.z}, gone = p.eyes() - from;
        CHECK(length(cross(normalize(gone), normalize(to - from))) < 0.01f); // straight there
        p.step(0.5f);
        CHECK(!p.ladder.on() && p.least == 1 && p.fell == 0 && length(p.eyes() - to) < 0.01f && near(p.quickest, Ladder::kShift, 0.1f));
    }
}
TEST(ladder_a_head_that_leans_lands_on_the_mark) {
    for (const bool shift : {false, true}) {
        Player p;
        p.climb(3.7f);
        for (int i = 0; i < 20; i++) p.head = p.head + V{0.015f, 0, 0.01f}, p.step(0.02f); // 0.3 m aside, 0.2 back
        p.ladder.shift = shift;
        CHECK(p.ladder.spot() > 0.9f && p.feet.x > 0.1f && p.feet.x < 0.16f); // (her body comes along, as far as the ladder is wide)
        p.grip[0] = p.grip[1] = 0, p.step(0.8f);
        CHECK(!p.ladder.on() && near(p.eyes().x, p.is.lands.x, 0.01f) && near(p.eyes().z, p.is.lands.z, 0.01f));
    }
}
TEST(ladder_from_its_top_down) {
    Player p;
    p.feet = p.is.lands, p.room = V{0, 3.2f, -0.85f} - V{0, 0, 0.5f}, p.along = normalize(V{-0.15f, -1.1f, 1.05f});
    p.step(0.1f);
    CHECK(p.ladder.takes(1) && !p.ladder.on());
    p.grip[1] = 1, p.step(0.5f);
    CHECK(p.least == 0 && p.ladder.on() && p.ladder.holds(1) && p.ladder.light() > 0.5f && std::abs(std::abs(p.turned) - 3.14159f) < 0.01f); // it is turned to face it
    CHECK(p.eyes().z > 0.1f && p.feet.z > 0.4f && p.feet.y < p.is.top && p.ladder.spot() > 0);
    const float up = p.eyes().y;
    p.move(1, {0, 0.4f, 0}, 0.5f);
    CHECK(near(p.eyes().y, up - 0.4f, 0.01f));
}
TEST(ladder_not_through_the_wall_nor_the_floor) {
    Player p;
    p.reach(1, 1.15f, 0.15f), p.step(0.05f), p.grip[1] = 1, p.step(0.05f);
    p.move(1, {0, 0, 1}, 0.5f);
    CHECK(p.eyes().z > 0.13f);
    p.move(1, {0, 1.5f, -1}, 0.5f);
    CHECK(p.eyes().y > p.ladder.crouched - 0.05f && p.feet.y > -0.01f);
}
TEST(ladder_only_a_free_hand_that_closes_there) {
    Player p;
    p.grip[1] = 1, p.step(0.1f), p.reach(1, 1.55f, 0.15f), p.step(0.1f);
    CHECK(!p.ladder.on()); // closed before it came there
    p.grip[1] = 0, p.free[1] = false, p.step(0.1f), p.grip[1] = 1, p.step(0.1f);
    CHECK(!p.ladder.on() && !p.ladder.takes(1)); // it has something else
    p.grip[1] = 0, p.free[1] = true, p.step(0.1f), p.grip[1] = 1, p.step(0.1f), p.may = false, p.step(0.1f);
    CHECK(!p.ladder.on() && p.fell == 0); // she is taken away
}
TEST(ladder_not_from_behind) {
    Player p;
    p.room = V{0, 0, -0.9f}, p.reach(1, 1.55f, 0.15f), p.step(0.1f), p.grip[1] = 1, p.step(0.1f);
    CHECK(!p.ladder.takes(1) && !p.ladder.on());
}
TEST(ladder_finds_where_it_leads) {
    const auto quad = [](std::vector<Ladder::Triangle>& to, V a, V b, V c, V d) { to.push_back({a, b, c}), to.push_back({a, c, d}); };
    Ladder::Shape s = shape();
    std::vector<Ladder::Triangle> solid;
    quad(solid, {-2, 3.22f, -0.3f}, {2, 3.22f, -0.3f}, {2, 3.22f, -4}, {-2, 3.22f, -4});
    Ladder::find_top(s, solid);
    CHECK(!s.low && near(s.lands.y, 3.22f, 0.001f) && s.lands.z < -0.6f && s.lands.z > -1.2f);
    quad(solid, {-2, 4.4f, 1}, {2, 4.4f, 1}, {2, 4.4f, -4}, {-2, 4.4f, -4}); // a shaft's
    Ladder::find_top(s, solid);
    CHECK(s.low && near(s.roof, 4.4f, 0.001f));
    quad(solid, {-2, 3, -1.1f}, {2, 3, -1.1f}, {2, 5, -1.1f}, {-2, 5, -1.1f}); // a wall soon behind it
    Ladder::find_top(s, solid);
    CHECK(s.lands.z > -0.87f);
}

// A hand on a thick rung, and one that is open by it (viewer/rung_grip.h).
#include "viewer/rung_grip.h"
TEST(rung_is_held_by_the_way_nearest_to_the_hand) {
    const Ladder::Shape s = shape();
    for (int h = 0; h < 2; h++) {
        const V inwards = cross(s.out * -1.0f, V{0, 1, 0}) * (h ? 1.0f : -1.0f);
        const struct { V ahead; int way; } all[] = {{{0, 1, 0}, 0}, {normalize(V{0, 1, -1}), 1}, {{0, 0, -1}, 2}, {normalize(V{0, -0.4f, -1}), 2}, {normalize(V{0, 1, 0.5f}), 0}};
        for (const auto& a : all) for (const bool under : {false, true}) {
            const V ahead{a.ahead.x, a.ahead.y * (under ? -1.0f : 1.0f), a.ahead.z};
            const RungGrip::Hold is = RungGrip::choose(s, h, ahead, inwards * (under ? -1.0f : 1.0f));
            CHECK(is.way == a.way && is.under == under);
            const V rung{0.1f, s.rungs[3], 0};
            const HandPose to = RungGrip::pose(s, rung, h, is, 1.2f);
            const V fore = normalize(to.ahead), thumb = normalize(to.thumb), palm = cross(fore, thumb) * (h ? 1.0f : -1.0f), off = rung - to.at;
            CHECK(near(dot(fore, thumb), 0, 1e-4f) && near(off.x, 0, 0.02f));
            CHECK(dot(palm, off) > 0.03f && dot(palm, off) < 0.037f); // its palm to the rung,
            CHECK(dot(thumb, inwards) * (under ? -1.0f : 1.0f) > 0.98f); // the thumb where the hand had it,
            CHECK(dot(palm, s.out) < 0.1f && to.at.z > -0.02f); // and never from behind
        }
        // Not to and fro where two are as near.
        const float edge = 0.7853982f / 2;
        const RungGrip::Hold was = RungGrip::choose(s, h, {0, std::cos(edge - 0.05f), -std::sin(edge - 0.05f)}, inwards);
        CHECK(was.way == 0 && RungGrip::choose(s, h, {0, std::cos(edge + 0.1f), -std::sin(edge + 0.1f)}, inwards, was).way == 0);
        CHECK(RungGrip::choose(s, h, {0, 0.2f, -1}, inwards, was).way != 0);
    }
}
TEST(open_hand_stops_at_the_bars) {
    const Ladder::Shape s = shape();
    const float up = s.rungs[3];
    const auto hand = [](const V& at) { std::vector<RungGrip::Ball> b; for (int k = -3; k < 4; k++) b.push_back({at + V{0, 0.02f * float(k), 0}, 0.01f}); return b; };
    CHECK(length(RungGrip::kept_out(s, hand({0, up, 0.1f}))) == 0);             // before it
    CHECK(length(RungGrip::kept_out(s, hand({0, up + 0.2f, 0}))) == 0);         // through between two
    CHECK(length(RungGrip::kept_out(s, hand({0.6f, up, 0}))) == 0);             // past its side
    CHECK(length(RungGrip::kept_out(s, hand({0, up, -0.1f}))) == 0);            // behind it
    const V out = RungGrip::kept_out(s, hand({0, up, 0.01f}));
    CHECK(near(out.z, 0.03f, 0.001f) && out.y == 0);                            // in a rung: before it,
    const V over = RungGrip::kept_out(s, hand({0, up + 0.09f, -0.02f}));
    CHECK(over.z == 0 && over.y > 0 && over.y < 0.02f);                         // hardly in it, from over it: up again
    CHECK(near(RungGrip::kept_out(s, hand({0.25f, up + 0.2f, 0})).z, 0.04f, 0.001f)); // in a rail
    for (float y = 0; y < 0.4f; y += 0.01f) for (float z = -0.03f; z < 0.05f; z += 0.01f) { // wherever: it ends in none
        const V at{0.05f, up + y, z}, by = RungGrip::kept_out(s, hand(at));
        CHECK(length(RungGrip::kept_out(s, hand(at + by * 1.02f))) < 0.002f);
    }
}
