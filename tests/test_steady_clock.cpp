#include "render/steady_clock.h"

#include "test_framework.h"

using iso::SteadyClock;

// A game at the same rate whose frames now and then come one late, two in the next picture: each step is nearly the time between two pictures.
TEST(steady_clock_goes_evenly_by_late_frames) {
    SteadyClock c;
    const double each = 1 / 36.0;
    double clock = 100, last = 0, least = 1, most = 0;
    int owed = 0;
    for (int f = 0; f < 720; f++) {
        owed++;
        if (!(f % 7 == 3 || f % 11 == 5)) for (; owed; owed--) c.tell(clock += each * (f % 3 == 0 ? 1.1 : 0.95));
        const double now = c.frame(each);
        if (f > 36) least = std::min(least, now - last), most = std::max(most, now - last);
        last = now;
    }
    CHECK(least > each * 0.94);
    CHECK(most < each * 1.06);
    CHECK(std::abs(last - clock) < 0.05);
}

TEST(steady_clock_stands_as_the_game_does) {
    SteadyClock c;
    double clock = 5;
    for (int f = 0; f < 60; f++) c.tell(clock += 0.025), c.frame(0.025);
    for (int f = 0; f < 10; f++) c.tell(clock), c.frame(0.025);
    const double stood = c.now();
    for (int f = 0; f < 60; f++) c.tell(clock), c.frame(0.025);
    CHECK(c.now() == stood);
    CHECK(std::abs(stood - clock) < 0.03);
    for (int f = 0; f < 60; f++) { const double was = c.now(); c.frame(0.025); CHECK(c.now() >= was); } // (no word at all: it hangs)
    CHECK(c.now() <= clock + 0.1001);
}

TEST(steady_clock_follows_slow_time_and_a_new_level) {
    SteadyClock c;
    double clock = 50;
    for (int f = 0; f < 60; f++) c.tell(clock += 0.025), c.frame(0.025);
    for (int f = 0; f < 200; f++) c.tell(clock += 0.0075), c.frame(0.025);
    CHECK(std::abs(c.now() - clock) < 0.02);
    const double was = c.now();
    c.tell(clock += 0.0075), c.frame(0.025);
    CHECK(std::abs(c.now() - was - 0.0075) < 0.002);
    c.tell(1.0), c.frame(0.025);
    CHECK(std::abs(c.now() - 1.0) < 0.05);
    SteadyClock none;
    CHECK(none.frame(0.025) == 0);
}
