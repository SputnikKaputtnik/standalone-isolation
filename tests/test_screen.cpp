// A terminal's screen under the hands (viewer/screen.h).
#include "test_framework.h"

#include "viewer/screen.h"

using namespace iso;
using V = ScreenHands::V;

namespace {
// 0.24 by 0.18 m, seen from +z; its picture's left is at -x, its top up.
std::vector<ScreenHands::Triangle> glass() {
    const V a{-0.12f, 0.09f, 0}, b{0.12f, 0.09f, 0}, c{0.12f, -0.09f, 0}, d{-0.12f, -0.09f, 0};
    return {{{a, b, c}, {{{0, 0}, {1, 0}, {1, 1}}}}, {{a, c, d}, {{{0, 0}, {1, 1}, {0, 1}}}}};
}
constexpr float kFrame = 1.0f / 36;
ScreenHands::Hand at(float x, float y, float z) { return {true, true, {x, y, z}}; }
const V kEye{0, 0, 0.6f};
bool near(float a, float b, float by) { return std::abs(a - b) <= by; }
}

ScreenHands::Hand points(float x, float y, float z, bool press = false) { return {true, true, {x, y, z}, true, press, {x, y, z + 0.1f}, {0, 0, -1}}; }

TEST(screen_is_nothing_to_a_hand_without_a_ray) {
    ScreenHands s;
    const auto g = glass();
    ScreenHands::Hand none;
    for (const float off : {0.5f, 0.25f, 0.1f}) {
        for (int i = 0; i < 20; i++) s.frame(kFrame, g, kEye, {none, at(0.06f, 0.045f, off)});
        CHECK(s.hand() < 0 && s.state() == 0 && !s.tapped() && s.points(0) == 0);
        CHECK(s.points(1) == (off < ScreenHands::kReady ? 1 : 0)); // (the finger is stretched out before it gets there)
    }
}

TEST(screen_is_pointed_at_by_either_hand) {
    const auto g = glass();
    ScreenHands::Hand none;
    for (int h = 0; h < 2; h++) {
        ScreenHands s;
        const auto go = [&](const ScreenHands::Hand& is, int frames) { for (int i = 0; i < frames; i++) h ? s.frame(kFrame, g, kEye, {none, is}) : s.frame(kFrame, g, kEye, {is, none}); };
        go(points(0.06f, 0.045f, 0.5f), 20);
        CHECK(s.hand() == h && s.state() == 1 && near(s.x(), 720, 2) && near(s.y(), 180, 2)); // (at it, and no more than that)
        CHECK(s.ray(h) == 1 && s.ray(!h) == 0 && s.points(h) == 1 && near(s.ray_end(h).x, 0.06f, 0.001f) && near(s.ray_end(h).y, 0.045f, 0.001f) && near(s.ray_end(h).z, 0, 1e-4f));
        // Its button; and while that is held a small move is none, a large one drags.
        go(points(0.06f, 0.045f, 0.5f, true), 1);
        CHECK(s.state() == 2 && !s.tapped());
        go(points(0.064f, 0.045f, 0.5f, true), 20);
        CHECK(near(s.x(), 720, 2));
        go(points(0.06f, 0.0f, 0.5f, true), 40);
        CHECK(near(s.y(), 360, 3) && s.state() == 2);
        // Turned from it: nothing. And a button that was held as the hand came on to it presses nothing.
        auto off = points(0, 0, 0.5f, true);
        off.along = {1, 0, 0};
        go(off, 20);
        CHECK(s.hand() < 0 && s.state() == 0 && s.ray(h) == 0 && s.points(h) == 0);
        go(points(0, 0, 0.5f, true), 5);
        CHECK(s.state() == 1);
        // What is behind the screen does not point at it.
        auto behind = points(0, 0, -0.5f);
        behind.along = {0, 0, 1};
        s.clear(), go(behind, 5);
        CHECK(s.hand() < 0 && s.ray(h) == 0);
    }
}

TEST(screen_has_a_ray_of_each_hand) {
    ScreenHands s;
    const auto g = glass();
    for (int i = 0; i < 20; i++) s.frame(kFrame, g, kEye, {points(-0.06f, 0, 0.5f), points(0.06f, 0, 0.5f)});
    CHECK(s.ray(0) == 1 && s.ray(1) == 1);
    s.frame(kFrame, g, kEye, {points(-0.06f, 0, 0.5f, true), points(0.06f, 0, 0.5f)});
    CHECK(s.hand() == 0 && s.state() == 2 && near(s.x(), 240, 2)); // (whose button it is, there)
    s.frame(kFrame, g, kEye, {points(-0.06f, 0, 0.5f), points(0.06f, 0, 0.5f)});
    s.frame(kFrame, g, kEye, {points(-0.06f, 0, 0.5f), points(0.06f, 0, 0.5f, true)});
    CHECK(s.hand() == 1 && s.state() == 2 && near(s.x(), 720, 2));
}

// A finger that goes too far off the glass and back is at no moment a press: the ray comes, and does nothing.
TEST(screen_does_not_take_a_ray_for_a_finger) {
    ScreenHands s;
    const auto g = glass();
    ScreenHands::Hand none;
    int presses = 0, taps = 0;
    bool was = false;
    const auto go = [&](float from, float to, bool press = false) {
        for (int i = 1; i <= 24; i++) s.frame(kFrame, g, kEye, {none, points(0.03f, 0.02f, from + (to - from) * float(i) / 24, press)}), presses += s.state() == 2 && !was, taps += s.tapped(), was = s.state() == 2;
    };
    go(0.1f, 0.0f), go(0.0f, 0.4f);
    CHECK(presses == 1 && taps == 1 && s.ray(1) == 1);
    go(0.4f, 0.05f);
    CHECK(presses == 1 && s.ray(1) == 0);
    go(0.05f, 0.05f, true);
    CHECK(presses == 1); // (without a ray to be seen its button is none)
    go(0.05f, 0.0f);
    CHECK(presses == 2 && taps == 2);
}

TEST(screen_is_touched_with_a_finger) {
    ScreenHands s;
    const auto g = glass();
    ScreenHands::Hand none;
    int taps = 0, down = 0;
    const auto go = [&](float from, float to, float x = -0.06f, float y = 0) {
        for (int i = 1; i <= 12; i++) s.frame(kFrame, g, kEye, {at(x, y, from + (to - from) * float(i) / 12), none}), taps += s.tapped(), down += s.state() == 2;
    };
    go(0.5f, 0.05f);
    go(0.05f, 0.05f);
    CHECK(taps == 0 && s.hand() == 0 && s.state() == 1);
    go(0.05f, -0.01f);
    CHECK(taps == 1 && s.state() == 2 && s.tapper() == 0 && near(s.x(), 240, 3) && near(s.y(), 360, 3));
    CHECK(near(s.back(0).z, 0.01f, 0.0005f) && s.back(1).z == 0); // (it is kept on the glass)
    go(-0.01f, -0.01f, -0.06f, -0.06f);
    CHECK(taps == 1 && near(s.y(), 600, 6)); // (it is dragged)
    go(-0.01f, 0.01f, -0.06f, -0.06f);
    CHECK(s.state() == 2); // (a little off it is not off it)
    go(0.01f, 0.04f);
    CHECK(s.state() == 1 && s.back(0).z == 0);
    go(0.04f, 0.0f), go(0.0f, 0.04f);
    CHECK(taps == 2);
    // Gone too far off, it is at nothing any more; and pressed anew it is as ever.
    go(0.04f, 0.3f);
    CHECK(s.hand() < 0 && s.state() == 0);
    go(0.3f, 0.0f);
    CHECK(taps == 3);
    // From behind it is not touched.
    s.clear(), taps = 0;
    go(-0.2f, -0.05f), go(-0.05f, 0.001f);
    CHECK(taps == 0);
    // A hand that holds something touches nothing.
    s.clear(), taps = 0;
    for (int i = 0; i < 10; i++) { auto h = at(0, 0, 0.05f - 0.006f * float(i)); h.free = false; s.frame(kFrame, g, kEye, {h, none}), taps += s.tapped(); }
    CHECK(taps == 0 && s.hand() < 0);
}
