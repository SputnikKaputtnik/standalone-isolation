// What a hand's lever and door sound like (src/viewer/creak.h): silent when still, louder, denser and higher when faster.
#include "test_framework.h"

#include "viewer/creak.h"

#include <vector>

using iso::Creak;

namespace {
constexpr float kRate = 48000;
// Seconds of it at a steady speed, by frames of 1/72 s.
std::vector<float> at(const Creak::Kind& kind, float speed, float seconds, float from = 0) {
    Creak c(kind);
    std::vector<float> out;
    for (float t = 0, a = from; t < seconds; t += 1 / 72.0f, a += speed / 72) {
        c.moves(a, 1 / 72.0f, 0);
        std::vector<float> some(size_t(kRate / 72) * 2);
        c.add(some.data(), int(some.size() / 2), kRate);
        out.insert(out.end(), some.begin(), some.end());
    }
    return out;
}
float loud(const std::vector<float>& s) { double sum = 0; for (const float x : s) sum += double(x) * x; return float(std::sqrt(sum / double(s.size()))); }
// How often it goes through zero, a second: how high it is, about.
float high(const std::vector<float>& s) { int n = 0; for (size_t i = 2; i < s.size(); i += 2) n += (s[i] > 0) != (s[i - 2] > 0); return float(n) * kRate / float(s.size()); }
}

TEST(creak_is_silent_while_nothing_moves) {
    for (const auto& kind : {Creak::kLever, Creak::kDoor, Creak::kPump}) {
        CHECK(loud(at(kind, 0, 0.5f, 1.2f)) == 0);
        CHECK(loud(at(kind, Creak::kStill * 0.9f, 0.5f)) == 0); // (a hand is never quite still)
    }
}

TEST(creak_follows_the_hand) {
    for (const auto& kind : {Creak::kLever, Creak::kDoor, Creak::kPump}) {
        const auto slow = at(kind, 0.5f, 3), fast = at(kind, 3, 1);
        CHECK(loud(slow) > 0.001f);
        CHECK(loud(fast) > loud(slow) * 1.6f);
        for (const float x : fast) CHECK(std::isfinite(x) && std::abs(x) < 1);
    }
    CHECK(high(at(Creak::kDoor, 3, 0.27f, 0.1f)) > high(at(Creak::kDoor, 0.5f, 1.6f, 0.1f)) * 1.1f); // (the same way: where it is stiff counts, too)
}

TEST(creak_ends_as_the_hand_stops) {
    Creak c(Creak::kDoor);
    std::vector<float> some(4800 * 2);
    float a = 0;
    for (int f = 0; f < 72; f++) c.moves(a += 2 / 72.0f, 1 / 72.0f, 0), c.add(some.data(), 666, kRate);
    c.moves(a, 1 / 72.0f, 0);
    std::fill(some.begin(), some.end(), 0.0f), c.add(some.data(), 4800, kRate); // a tenth of a second for it to die away
    for (int k = 0; k < 4; k++) std::fill(some.begin(), some.end(), 0.0f), c.add(some.data(), 4800, kRate);
    CHECK(loud(some) < 1e-5f);
}

TEST(creak_strikes_once) {
    Creak c(Creak::kLever);
    std::vector<float> first(4800 * 2), later(4800 * 2);
    c.strikes(1), c.add(first.data(), 4800, kRate);
    for (int k = 0; k < 7; k++) std::fill(later.begin(), later.end(), 0.0f), c.add(later.data(), 4800, kRate);
    CHECK(loud(first) > 0.05f);
    CHECK(loud(later) == 0);
    Creak soft(Creak::kLever);
    std::vector<float> tap(4800 * 2);
    soft.strikes(1, true), soft.add(tap.data(), 4800, kRate);
    CHECK(loud(tap) > 0.002f && loud(tap) < loud(first) * 0.4f);
}
