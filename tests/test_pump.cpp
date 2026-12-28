#include "test_framework.h"

#include "viewer/pump.h"

using namespace iso;
using V = Pump::V;
namespace {
// A bar to the left of its hinge, that goes down; who pulls it stands at -z. The hand goes round the hinge as it is told to, or is let go.
struct Rig {
    Pump pump;
    Pump::Shape shape{{0, 1.5f, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, -1}, 0.96f};
    int strokes = 0, ticks = 0;
    bool there = true, charged = false;
    V ahead{0, 0, 1}, palm{0, -0.7f, 0.7f};
    void to(float angle, float grip, float seconds, float from = -1) {
        const float dt = 1 / 72.f;
        for (float t = 0; t < seconds; t += dt) {
            const float a = from < 0 ? angle : from + (angle - from) * std::min(t / seconds * 1.02f, 1.0f);
            Pump::Hand hands[2];
            hands[1] = {true, true, V{-std::cos(a), 0, 0} * 0.085f + V{0, 1.5f - std::sin(a) * 0.085f, 0}, {0, 1.5f, -0.4f}, ahead, palm, grip};
            strokes += pump.frame(dt, there, charged, shape, hands), ticks += pump.ticks() == 1 && pump.strength() > 0.5f;
        }
    }
};
} // namespace

TEST(pump_is_heavy_and_counts_whole_strokes) {
    Rig r;
    r.to(0, 0, 0.1f), r.to(0, 1, 0.1f);
    CHECK(r.pump.holder() == 1);
    // Torn down at once, it is a long way behind; about a second does it.
    r.to(1.4f, 1, 0.3f);
    CHECK(r.pump.angle() > 0.1f && r.pump.angle() < 0.4f && r.pump.load() > 0.9f && !r.strokes);
    r.to(1.4f, 1, 0.8f);
    CHECK(r.strokes == 1 && r.ticks > 5);
    // Down there nothing more comes of it; it has to go up first.
    r.to(1.4f, 1, 1), r.to(0.6f, 1, 0.4f), r.to(1.4f, 1, 1.2f);
    CHECK(r.strokes == 1);
    r.to(0, 1, 0.5f), r.to(1.4f, 1, 1.2f), r.to(0, 1, 0.5f), r.to(1.4f, 1, 1.2f);
    CHECK(r.strokes == 3);
}

TEST(pump_creeps_back_when_it_is_let_go) {
    Rig r;
    r.to(0, 0, 0.1f), r.to(0, 1, 0.1f), r.to(0.6f, 1, 1.5f);
    const float was = r.pump.angle();
    CHECK(was > 0.4f && was < 0.6f && !r.strokes); // (it does not come all the way to a hand that rests)
    r.to(0.6f, 0, 0.2f);
    CHECK(r.pump.holder() < 0 && r.pump.angle() < was && r.pump.angle() > was - 0.25f);
    r.to(0.6f, 0, 1);
    CHECK(!r.pump.moved());
}

TEST(pump_taken_again_on_its_way_up_pulls_at_once) {
    Rig r;
    r.to(0, 0, 0.1f), r.to(0, 1, 0.1f), r.to(1.4f, 1, 1.2f), r.to(0.2f, 0, 0.65f);
    CHECK(r.strokes == 1 && r.pump.angle() > 0.2f);
    r.to(0.3f, 1, 0.1f), r.to(1.6f, 1, 1.2f);
    CHECK(r.strokes == 2);
}

TEST(pump_hangs_loose_once_it_is_done_with) {
    Rig r;
    r.to(0, 0, 0.1f), r.to(0, 1, 0.1f), r.to(1.4f, 1, 1.2f);
    r.charged = true, r.to(0, 1, 0.3f), r.to(1.4f, 1, 0.3f);
    CHECK(r.pump.holder() == 1 && r.pump.angle() > 0.9f && r.strokes == 1);
    r.to(0, 0, 0.5f), r.to(0, 1, 0.2f); // and is not taken again
    CHECK(r.pump.holder() < 0);
    r.charged = r.there = false, r.to(0, 0, 0.2f), r.to(0, 1, 0.2f);
    CHECK(r.pump.holder() < 0);
}

TEST(pump_is_taken_from_the_front_alone) {
    Rig r;
    r.palm = {0, 0, -1}, r.to(0, 0, 0.1f), r.to(0, 1, 0.1f); // the palm to the eyes
    CHECK(r.pump.holder() < 0);
    r.palm = {0, 0, 1}, r.ahead = {0, 0.1f, -1}, r.to(0, 0, 0.1f), r.to(0, 1, 0.1f); // out of the wall
    CHECK(r.pump.holder() < 0);
    r.ahead = {0, 0, 1}, r.to(0, 0, 0.1f), r.to(0, 1, 0.1f);
    CHECK(r.pump.holder() == 1);
}

TEST(pump_is_held_as_a_hand_can) {
    using namespace gt3r::render;
    Rig r;
    r.to(0, 0, 0.1f), r.to(0, 1, 0.1f);
    for (const float to : {0.0f, 0.5f, 1.5f}) {
        r.to(to, 1, 1.5f);
        for (int h = 0; h < 2; h++) {
            const HandPose is = r.pump.pose(h, 1.2f);
            const V out = r.shape.out, bar = r.pump.along(), over = r.shape.along * std::sin(r.pump.angle()) - r.shape.down * std::cos(r.pump.angle()), palm = cross(is.ahead, is.thumb) * (h ? 1.0f : -1.0f);
            CHECK(std::abs(length(is.ahead) - 1) < 1e-3f && std::abs(length(is.thumb) - 1) < 1e-3f && std::abs(dot(is.ahead, is.thumb)) < 1e-3f);
            CHECK(dot(is.at - is.ahead * 0.1f - r.pump.grip(), out) > 0.07f);                     // its wrist is out from the bar, so no arm is in the wall;
            CHECK(dot(palm, out) < -0.5f && dot(palm, over) < -0.5f && dot(is.ahead, out) < -0.5f && dot(is.ahead, over) > 0.4f); // its back to the eyes, the knuckles up over the bar
            CHECK(dot(is.thumb, bar) * dot(r.pump.pose(1 - h, 1.2f).thumb, bar) < 0);          // and the two hands mirror each other
        }
    }
}
