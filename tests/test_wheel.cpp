// The wheel of what she carries at a hand (viewer/wheel.h).
#include "test_framework.h"

#include "viewer/wheel.h"
#include "../tools/recomp/runtime/wheel_alone.h"

using namespace iso;
using V = Wheel::V;

namespace {

constexpr uint32_t A = 1, B = Wheel::kButton[1], Y = Wheel::kButton[0];

struct Player {
    Wheel wheel;
    V head{0, 1.6f, 0};
    Wheel::Hand hands[2] = {{true, true, {-0.2f, 1.2f, -0.3f}, {0, 0, -1}, 0}, {true, true, {0.2f, 1.2f, -0.3f}, {0, 0, -1}, 0}};
    int16_t axes[6] = {};
    uint32_t told = 0;
    int chose = -1;
    bool may = true;
    void step(uint32_t buttons, float seconds) {
        for (float t = 0; t < seconds - 1e-4f; t += 1 / 36.0f) {
            wheel.frame(1 / 36.0f, buttons, hands, head, may);
            told = buttons, wheel.mask(told);
            for (int16_t& a : axes) a = 0;
            wheel.pad(axes, told);
            if (const int h = wheel.chosen(); h >= 0) chose = h;
        }
    }
    void point(int h, float x, float y) { // at a place of the wheel, in lengths of its ring
        const V to = wheel.middle() + wheel.right() * (x * Wheel::kRing) + wheel.top() * (y * Wheel::kRing);
        hands[h].along = gt3r::render::normalize(to - hands[h].from);
    }
};
bool near(float a, float b, float by) { return std::abs(a - b) < by; }

} // namespace

TEST(wheel_opens_before_the_hand_that_asks) {
    for (const int h : {0, 1}) {
        Player p;
        p.step(Wheel::kButton[h], 0.1f);
        CHECK(!p.wheel.shown() && p.told == 0); // (not known yet whether it is held)
        p.step(Wheel::kButton[h], 0.2f);
        CHECK(p.wheel.open() && p.wheel.hand() == h && p.told == B); // the game knows of one button only
        const V to = p.wheel.middle() - p.hands[h].from;
        CHECK(near(gt3r::render::length(to), Wheel::kAhead, 0.01f) && near(p.wheel.middle().x, p.hands[h].from.x, 0.01f));
        CHECK(gt3r::render::dot(p.hands[h].along, p.wheel.face()) < -0.999f && p.wheel.top().y > 0.7f && p.wheel.right().x > 0.7f); // facing it
        CHECK(p.wheel.nothing() && p.axes[2] == 0 && p.axes[3] == 0);
    }
}
TEST(wheel_faces_the_hand_however_that_points) {
    for (const V& along : {V{0.3f, 0.2f, -1}, V{-0.6f, -0.7f, -0.5f}, V{0, -1, -0.05f}, V{0.1f, 1, 0}, V{1, 0.1f, 0.1f}}) {
        Player p;
        p.hands[1].along = gt3r::render::normalize(along);
        p.step(B, 0.3f);
        CHECK(gt3r::render::dot(p.hands[1].along, p.wheel.face()) < -0.97f && p.wheel.top().y >= 0 && std::abs(p.wheel.right().y) < 1e-4f);
        CHECK(p.wheel.nothing()); // (it points at the middle)
        for (const V& at : {V{0, 1, 0}, V{1, 0, 0}, V{-0.7f, -0.7f, 0}}) {
            p.point(1, at.x, at.y), p.step(B, 0.1f);
            CHECK(p.wheel.points());
        }
    }
    Player eyes;
    eyes.wheel.to_hand = false, eyes.step(B, 0.3f);
    CHECK(gt3r::render::dot(gt3r::render::normalize(eyes.head - eyes.wheel.middle()), eyes.wheel.face()) > 0.999f);
}
TEST(wheel_ray_is_its_stick) {
    Player p;
    p.step(B, 0.3f);
    p.point(1, 0, 1), p.step(B, 0.1f);
    CHECK(p.wheel.points() && p.axes[3] < -32000 && std::abs(p.axes[2]) < 500); // up on a pad is less
    p.point(1, 0.7f, -0.7f), p.step(B, 0.1f);
    CHECK(near(p.axes[2], 23170, 300) && near(p.axes[3], 23170, 300));
    p.point(1, 0.4f, 0), p.step(B, 0.1f);
    CHECK(p.wheel.points()); // (it does not flicker at its edge)
    p.point(1, 0.2f, 0), p.step(B, 0.1f);
    CHECK(p.wheel.nothing() && p.axes[2] == 0);
    p.point(1, 0.4f, 0), p.step(B, 0.1f);
    CHECK(p.wheel.nothing());
    p.hands[1].along = {0, 0, 1}, p.step(B, 0.1f); // away from it
    CHECK(p.wheel.nothing());
}
TEST(wheel_letting_go_chooses) {
    Player p;
    p.step(B, 0.3f), p.point(1, 1, 0), p.step(B, 0.03f);
    p.step(0, 0.06f);
    CHECK(p.chose < 0 && p.told == B && p.axes[2] > 32000); // (the game is given time to see where it points)
    p.step(0, 0.1f);
    CHECK(p.chose == 1 && p.told == 0 && p.axes[2] > 32000 && !p.wheel.nothing());
    p.step(0, 0.5f);
    CHECK(!p.wheel.shown() && p.axes[2] == 0);
}
TEST(wheel_nothing_in_the_middle) {
    Player p;
    p.step(B, 0.3f), p.point(1, 1, 0), p.step(B, 0.1f), p.point(1, 0, 0), p.step(B, 0.1f), p.step(0, 0.2f);
    CHECK(p.wheel.nothing() && p.told == 0 && p.wheel.shown());
    p.step(0, 0.5f);
    CHECK(p.chose < 0 && p.wheel.nothing() && !p.wheel.shown());
}
TEST(wheel_the_grip_chooses_too) {
    Player p;
    p.step(B, 0.3f), p.hands[1].grip = 1, p.step(B, 0.1f);
    CHECK(p.wheel.open()); // in the middle it does nothing
    p.hands[1].grip = 0, p.point(1, 0, 1), p.step(B, 0.1f), p.hands[1].grip = 1, p.step(B, 0.2f);
    CHECK(p.chose == 1 && !p.wheel.open());
    p.chose = -1, p.step(B, 1);
    CHECK(!p.wheel.shown() && p.told == 0); // held on: it does not come again until the button was let go of
    p.step(0, 0.1f), p.step(B, 0.3f);
    CHECK(p.wheel.open());
    p.point(1, 0, 1), p.step(B, 0.2f);
    CHECK(p.wheel.open()); // (the grip is still closed from before)
}
TEST(wheel_a_tap_is_a_button) {
    Player p;
    p.step(Y, 0.08f), p.step(0, 0.05f);
    CHECK(p.told == Y && !p.wheel.shown()); // her torch
    p.step(0, 0.3f);
    CHECK(p.told == 0);
    p.step(B, 0.08f), p.step(0, 0.05f);
    CHECK(p.told == 0 && !p.wheel.shown());
    p.may = false, p.step(B | A, 0.5f); // at a screen, or in a menu: B is what it always was
    CHECK(p.told == (B | A) && !p.wheel.shown());
    p.may = true, p.step(B, 0.5f);
    CHECK(p.told == B && !p.wheel.shown());
}
TEST(wheel_closes_as_she_is_taken_away) {
    Player p;
    p.step(Y, 0.3f), p.point(0, 1, 0), p.step(Y, 0.1f), p.may = false, p.step(Y, 0.5f);
    CHECK(p.chose < 0 && p.wheel.nothing() && !p.wheel.shown());
    p.may = true, p.hands[0].free = false, p.step(0, 0.1f), p.step(Y, 0.5f);
    CHECK(!p.wheel.shown()); // that hand has something else
}
TEST(wheel_comes_along) {
    Player p;
    p.step(B, 0.3f);
    const V was = p.wheel.middle();
    p.head = p.head + V{0.1f, -0.1f, 0}, p.step(B, 0.1f);
    CHECK(gt3r::render::length(p.wheel.middle() - was) < 1e-4f); // looked round
    p.head = p.head + V{0.5f, 0, 0}, p.step(B, 0.1f);
    CHECK(near(p.wheel.middle().x - was.x, 0.4f, 1e-3f) && p.wheel.middle().y == was.y); // walked
}

// What the headset gets of the game's wheel (runtime/wheel_alone.h).
TEST(wheel_is_shown_only_without_what_lies_round_it) {
    // A frame of the game's: what lies round the wheel, itself, more round it; and whether any of that but the wheel went through.
    const auto frame = [](WheelAlone& w, bool wheel, int64_t now) {
        bool other = wheel_lets(&w, 0, now);
        if (wheel) CHECK(wheel_lets(&w, 1, now));
        other |= wheel_lets(&w, 0, now) != 0;
        wheel_frame_done(&w);
        return other;
    };
    WheelAlone w{};
    int64_t now = 1000;
    CHECK(frame(w, false, now) && !wheel_seen(&w)); // as ever
    for (int opening = 0; opening < 2; opening++) { // (and again: nothing is left of the last time)
        wheel_up(&w, 1, now);
        CHECK(!wheel_seen(&w));
        for (int i = 0; i < 40; i++) CHECK(!frame(w, false, now += 28) && !wheel_seen(&w)); // it is long in coming: nothing in its place
        CHECK(!frame(w, true, now += 28) && !wheel_seen(&w)); // (the headset may still have the one before)
        CHECK(!frame(w, true, now += 28) && wheel_seen(&w));
        CHECK(!frame(w, false, now += 28) && wheel_seen(&w)); // left out once: it does not blink
        wheel_up(&w, 1, now), wheel_up(&w, 0, now);
        CHECK(!wheel_seen(&w));
        CHECK(!frame(w, true, now + 100) && !frame(w, true, now + 340) && !wheel_seen(&w)); // it fades: still alone, and no longer shown
        CHECK(frame(w, false, now += 360));
    }
    // It comes on in the middle of a frame that has the dark already: that one does not count.
    WheelAlone late{};
    CHECK(wheel_lets(&late, 0, now));
    wheel_up(&late, 1, now);
    CHECK(wheel_lets(&late, 1, now) && !wheel_lets(&late, 0, now));
    wheel_frame_done(&late);
    CHECK(!wheel_seen(&late));
}
