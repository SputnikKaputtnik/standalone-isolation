// Vents gone through by hand (viewer/crawl.h).
#include "test_framework.h"

#include "viewer/crawl.h"
#include "viewer/first_person.h"

using namespace iso;
using V = Crawl::V;
using namespace gt3r::render;

namespace {

bool near(float a, float b, float by) { return std::abs(a - b) < by; }
void box(std::vector<Crawl::Triangle>& to, const V& low, const V& high) { // its six sides
    const auto side = [&](const V& a, const V& b, const V& c, const V& d) { to.push_back({a, b, c}), to.push_back({a, c, d}); };
    const V &l = low, &h = high;
    side({l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z}), side({l.x, h.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z});
    side({l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, h.y, l.z}, {l.x, h.y, l.z}), side({l.x, l.y, h.z}, {h.x, l.y, h.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z});
    side({l.x, l.y, l.z}, {l.x, h.y, l.z}, {l.x, h.y, h.z}, {l.x, l.y, h.z}), side({h.x, l.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z}, {h.x, l.y, h.z});
}
// A room's floor at 0 for z < 0, and a duct 1.2 m wide and high that begins at z = 0, its floor at 0.4, its front's edge at z = 0 and 0.49 high; the opening's middle at 0.7 in it.
struct Vent {
    SolidAbout solid;
    Crawl::Opening is{{0, 0.95f, 0.69f}, {0, 0, -1}, {1, 0, 0}, 0.69f, 0.49f};
    Vent() {
        std::vector<Crawl::Triangle> all;
        box(all, {-3, -0.1f, -3}, {3, 0, 0}), box(all, {-3, 0, 0}, {3, 0.4f, 8}), box(all, {-3, 0.4f, 0}, {3, 0.49f, 1.1f}), box(all, {-3, 1.6f, 0}, {3, 3, 8});
        box(all, {-3, 0.4f, 0}, {-0.6f, 1.6f, 8}), box(all, {0.6f, 0.4f, 0}, {3, 1.6f, 8});
        solid.set(std::move(all), {0, 0, 2}, 6);
    }
};
// Who crawls: hands and head in the room, the eyes led as the viewer leads them, the body where the game's own walls (0.35 m about it) let it.
struct Player {
    Vent vent;
    Crawl crawl;
    V feet{0, 0, -1.1f}, head{}, hand[2] = {{-0.2f, 0, 0}, {0.2f, 0, 0}}; // of head and hands: from where the eyes are with the head at rest
    float grip[2] = {}, tall = 0.87f;
    bool in = false, teaches = false, turned = false, taught = false;
    int gripped = 0;
    V rest() const { return feet + V{0, tall, 0}; }
    V bare() const { return rest() + head; }
    V eyes() const { return bare() + crawl.kept(); }
    V at(int h) const { return rest() + hand[h] + crawl.kept(); }
    void step(float seconds) {
        for (float t = 0; t < seconds - 1e-4f; t += 1 / 72.0f) {
            Crawl::Hand by[2];
            for (int h = 0; h < 2; h++) by[h] = {true, true, at(h), rest() + hand[h], hand[h].y, grip[h]};
            crawl.frame(1 / 72.0f, &vent.is, true, in, true, by, eyes(), bare(), feet, {0, 0, 1}, turned, teaches, vent.solid);
            turned = false, gripped += crawl.gripped() >= 0, taught = taught || crawl.taught();
            feet = feet + crawl.step();
            if (feet.z > -0.3f) feet.x = std::clamp(feet.x, -0.25f, 0.25f), feet.y = 0.4f, tall = 0.62f;
            in = feet.z > 1.2f;
        }
    }
    void reach(int h, const V& to) { hand[h] = to - rest() - crawl.kept(); }
    void move(int h, const V& by, float seconds) { for (int k = 0; k < 20; k++) hand[h] = hand[h] + by * 0.05f, step(seconds / 20); }
    void grab(int h, const V& to) { grip[h] = 0, reach(h, to), step(0.05f), reach(h, to), step(0.02f), grip[h] = 1, step(0.03f); }
    void enters() { // over the edge, and on
        grab(1, {0.19f, 0.5f, -0.02f}), move(1, {0, 0, -0.6f}, 0.5f);
        for (int k = 0, h = 0; !in && k < 12; k++, h = 1 - h) grab(h, {h ? 0.17f : -0.17f, feet.z < 0.5f ? 0.52f : 0.43f, eyes().z + 0.4f}), grip[1 - h] = 0, move(h, {0, 0, -0.5f}, 0.4f);
        grip[0] = grip[1] = 0, step(0.1f);
    }
};

} // namespace

TEST(crawl_finds_an_openings_front) {
    Vent v;
    Crawl::Opening o = v.is;
    o.front = o.sill = 0;
    CHECK(Crawl::find_front(o, v.solid) && near(o.front, 0.69f, 0.03f) && near(o.sill, 0.49f, 0.001f));
}
TEST(crawl_the_front_is_gripped_and_the_player_pulled) {
    Player p;
    p.step(0.5f);
    CHECK(p.crawl.shown(0).much > 0.99f && p.crawl.shown(1).much > 0.99f && p.crawl.shown(1).place.edge && near(p.crawl.shown(1).place.at.x, 0.19f, 0.001f) && near(p.crawl.shown(0).place.at.x, -0.19f, 0.001f) && !p.crawl.on());
    p.grab(1, {0.15f, 0.52f, -0.05f});
    CHECK(p.crawl.on() && p.crawl.holds(1) && p.crawl.held(1).edge && p.gripped == 1);
    const float was = p.feet.z;
    const V seen = p.crawl.held(1).at;
    p.move(1, {0, 0, -0.5f}, 0.5f), p.step(0.1f);
    CHECK(near(p.feet.z - was, 0.5f, 0.005f) && length(p.crawl.held(1).at - seen) < 1e-5f); // the hand stays, she comes
    CHECK(p.crawl.shown(1).much == 0);
}
TEST(crawl_a_hand_that_is_closed_takes_nothing_and_none_reaches_through_the_wall) {
    Player p;
    p.grip[1] = 1, p.step(0.1f), p.reach(1, {0.15f, 0.52f, -0.03f}), p.step(0.1f);
    CHECK(!p.crawl.on());
    p.enters();
    CHECK(p.in && !p.crawl.on());
    p.grab(1, {0.9f, 0.45f, p.eyes().z + 0.2f}); // (in the wall there is no floor for it)
    CHECK(!p.crawl.on());
    p.grab(1, {0.1f, 0.8f, p.eyes().z + 0.2f}); // nor so high over it
    CHECK(!p.crawl.on());
    p.grab(1, {0.1f, 0.25f, p.eyes().z + 0.2f}); // but under it there is: the real hand meets none
    CHECK(p.crawl.on() && near(p.crawl.held(1).at.y, 0.4f, 0.001f));
}
TEST(crawl_hand_after_hand) {
    Player p;
    p.enters();
    const float from = p.feet.z;
    for (int k = 0, h = 1; k < 4; k++, h = 1 - h) p.grab(h, {h ? 0.17f : -0.17f, 0.42f, p.eyes().z + 0.4f}), p.grip[1 - h] = 0, p.move(h, {0, 0, -0.5f}, 0.4f);
    CHECK(near(p.feet.z - from, 2, 0.05f) && p.crawl.in());
    // The other hand takes over where it is: nothing jumps.
    p.grab(0, {-0.17f, 0.42f, p.eyes().z + 0.3f}), p.grab(1, {0.17f, 0.42f, p.eyes().z + 0.3f});
    const float was = p.feet.z;
    p.hand[0] = p.hand[0] + V{0, 0, 0.1f}, p.step(0.05f), p.grip[1] = 0, p.step(0.1f);
    CHECK(p.crawl.on() && near(p.feet.z, was, 0.002f));
    // Turned with the stick while a hand holds: she stays.
    p.hand[0] = p.hand[0] + V{0.2f, 0, -0.2f}, p.turned = true, p.step(0.1f);
    CHECK(near(p.feet.z, was, 0.002f));
}
TEST(crawl_the_head_stays_in) {
    Player p;
    p.enters();
    for (const V& off : {V{1.2f, 0, 0}, V{-1.2f, 0, 0}, V{0, 1.5f, 0}, V{0, -1.2f, 0}, V{0.9f, 1, 0.2f}, V{-0.8f, -0.9f, 0}}) {
        for (int k = 0; k < 40; k++) {
            p.head = off * (float(k + 1) / 40), p.step(0.014f);
            const V e = p.eyes();
            CHECK(std::abs(e.x) < 0.6f - 0.10f && e.y < 1.6f - 0.10f && e.y > 0.4f + 0.10f);
        }
        const float still = p.eyes().z;
        p.step(0.5f);
        CHECK(near(p.eyes().z, still, 0.01f)); // (and does not creep)
        p.head = {}, p.step(0.6f);
        CHECK(length(p.eyes() - p.rest()) < 0.002f);
    }
}
TEST(crawl_a_press_up_from_the_floor_is_a_small_one) {
    Player p;
    p.enters(), p.grab(1, {0.17f, 0.42f, p.eyes().z + 0.3f});
    const float was = p.eyes().y;
    p.move(1, {0, -0.05f, 0}, 0.2f), p.step(0.2f);
    CHECK(near(p.eyes().y - was, 0.05f, 0.005f));
    p.move(1, {0, -0.4f, 0}, 0.2f), p.step(0.2f);
    CHECK(near(p.eyes().y - was, Crawl::kPush, 0.002f) && p.crawl.on());
    p.grip[1] = 0, p.step(1);
    CHECK(near(p.eyes().y, was, 0.002f));
}
TEST(crawl_shows_the_floor_once) {
    Player p;
    p.teaches = true;
    p.enters();
    p.taught = false, p.crawl.clear(), p.step(0.6f);
    CHECK(p.crawl.shown(1).much > 0.99f && !p.crawl.shown(1).place.edge && p.crawl.shown(0).much == 0);
    const V first = p.crawl.shown(1).place.at;
    CHECK(near(first.y, 0.4f, 0.001f) && first.x > 0.1f && first.z > p.eyes().z + 0.2f);
    p.grab(1, first), p.step(0.6f);
    CHECK(p.crawl.holds(1) && p.crawl.shown(1).much == 0 && p.crawl.shown(0).much > 0.99f && !p.taught);
    const V second = p.crawl.shown(0).place.at;
    p.move(1, {0, 0, -0.2f}, 0.3f);
    CHECK(length(p.crawl.shown(0).place.at - second) < 1e-4f); // it stays there while she comes nearer
    p.grab(0, second);
    CHECK(p.crawl.holds(0) && p.taught);
}
TEST(crawl_the_stick_does_not_go_in) {
    const Vent v;
    float wish[2] = {1, 2};
    CHECK(!Crawl::stops(&v.is, true, false, {0, 0, -1.5f}, wish) && wish[1] == 2);
    CHECK(Crawl::stops(&v.is, true, false, {0, 0, -0.3f}, wish) && wish[1] == 0 && wish[0] == 1); // along the wall she may go on
    wish[1] = -2;
    CHECK(!Crawl::stops(&v.is, true, false, {0, 0, -0.3f}, wish) && wish[1] == -2);
    wish[1] = 2;
    CHECK(!Crawl::stops(&v.is, true, false, {1.5f, 0, -0.33f}, wish) && wish[1] == 2);            // beside it
    CHECK(Crawl::stops(&v.is, true, true, {0, 0.4f, 3}, wish) && wish[1] == 0);                    // in it
    wish[1] = -2;
    CHECK(!Crawl::stops(&v.is, true, false, {0, 0.3f, 0}, wish) && wish[1] == -2);                 // out of its front
}
TEST(first_person_what_keeps_the_head_moves_the_eyes_and_not_her) {
    FirstPerson p;
    const FirstPerson::Head head{0, 1.6f, 0, 0};
    p.begin(0, head);
    const float body[3] = {5, 0, 5};
    const double none[2] = {};
    p.scene(body, 1.57f, none);
    float was[3], is[3];
    p.frame(0, {}, head, 0.014f), p.eyes(head, was);
    const float by[3] = {0.1f, -0.2f, 0.3f};
    p.keeps(by);
    for (int k = 0; k < 60; k++) p.scene(body, 1.57f, p.went()), p.frame(0, {}, head, 0.014f);
    p.eyes(head, is);
    for (int k = 0; k < 3; k += 2) CHECK(std::abs(is[k] - was[k] - by[k]) < 0.01f);
    CHECK(std::hypot(p.went()[0], p.went()[1]) < 0.001);
}
