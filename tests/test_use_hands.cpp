// The two hands' buttons for what is pointed at (viewer/use_hands.h).
#include "test_framework.h"

#include "viewer/use_hands.h"

using namespace iso;

namespace {
constexpr float kFrame = 1.0f / 36;
struct Try {
    UseHands u;
    bool on[2] = {}, met = false;
    int by = 1;
    UseHands::Buttons go(bool x, bool a, int frames = 1) { UseHands::Buttons b; for (int i = 0; i < frames; i++) b = u.frame(kFrame, {x, a}, on, by, met); return b; }
};
}

TEST(each_hand_uses_what_it_is_at_by_its_own_button) {
    for (const int h : {0, 1}) {
        Try t;
        t.on[h] = true, t.by = h, t.met = true;
        UseHands::Buttons b = t.go(h == 0, h == 1);
        CHECK(b.a && !b.x);
        b = t.go(h == 0, h == 1, 30);
        CHECK(b.a && !b.x); // (held as long as it is held)
        t.go(false, false, 5), b = t.go(false, false);
        CHECK(!b.a && !b.x);
    }
}

TEST(a_button_with_nothing_to_use_is_the_games_as_ever) {
    Try t;
    UseHands::Buttons b = t.go(true, false);
    CHECK(b.x && !b.a);
    t.go(false, false), b = t.go(false, true);
    CHECK(b.a && !b.x);
    b = t.go(false, false);
    CHECK(!b.a);
    // But A is not for what the left hand is at.
    t.on[0] = true, t.by = 0, t.met = true;
    b = t.go(false, true);
    CHECK(!b.a && !b.x);
}

TEST(the_other_hands_button_takes_the_pointer_over) {
    Try t;
    t.on[0] = t.on[1] = true, t.by = 1, t.met = true;
    UseHands::Buttons b = t.go(true, false);
    CHECK(!b.a && !b.x && t.u.wants() == 1); // (not yet: the game is still at the right one's)
    t.go(false, false); // (a short press is not lost)
    CHECK(t.u.wants() == 1);
    t.by = 0, t.met = false;
    CHECK(!t.go(false, false).a);
    t.met = true;
    int seen = 0;
    for (int i = 0; i < 20; i++) seen += t.go(false, false).a;
    CHECK(seen >= 4 && seen <= 6 && t.u.wants() == 0);
    // What cannot be come to is given up.
    t.by = 1, t.met = false;
    t.go(true, false, 40);
    CHECK(t.u.wants() == 0 && !t.go(true, false).a);
}
