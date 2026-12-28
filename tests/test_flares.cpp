// Flares as things of ours (viewer/flares.h): from the game's hand to the player's, struck, thrown, lying, taken again, put away, out.
#include "test_framework.h"

#include "viewer/flares.h"

#include <map>
#include <string>

using namespace iso;
using V = Things::V;

namespace {
constexpr float kFrame = 1 / 72.0f;
void room(const V&, float, std::vector<Things::Triangle>& out) { const V a{-20, 0, -20}, u{40, 0, 0}, v{0, 0, 40}; out.push_back({a, a + u, a + u + v}), out.push_back({a, a + u + v, a + v}); }

struct Play {
    Things things;
    Flares flares;
    LiveHeld game{};
    std::vector<std::pair<uint32_t, LiveAsk>> asked;
    std::vector<int> free, uncapped, gone;
    uint32_t number = 0;
    int lit = 0;
    Things::Hand hand[2];
    bool press[2] = {}, scene = false;
    Flares::World world{[&] { if (free.empty()) return -1; const int i = free.back(); free.pop_back(); auto& t = things.all[size_t(i)]; t = {}, t.rest.at = {0, -1000, 0}, t.half = {0.02f, 0.144f, 0.017f}, t.shown = false; return i; },
                        [&](int i) { things.forget(i), things.all[size_t(i)].shown = false, free.push_back(i), gone.push_back(i); }, [&](int i) { uncapped.push_back(i); },
                        [&](uint32_t what, const LiveAsk& with) { asked.push_back({what, with}); return ++number; }};
    explicit Play(uint32_t count) {
        things.all.resize(4), free = {3, 2, 1, 0}, game.count = count;
        for (int h = 0; h < 2; h++) hand[h].is = true, hand[h].at.at = hand[h].from = {h ? 0.3f : -0.3f, 1.2f, 0}, hand[h].along = {0, 0, 1};
    }
    void frames(int n, float dt = kFrame) {
        for (int k = 0; k < n; k++) {
            const bool may[2] = {true, true};
            flares.comes(things, hand, may, game, wants, kFrame, world);
            things.frame(kFrame, hand, {0, 1.6f, -0.3f}, room);
            const bool gripped[2] = {hand[0].grip > Things::kGrip, hand[1].grip > Things::kGrip};
            lit |= flares.frame(things, press, gripped, scene, game.count, dt, world);
            press[0] = press[1] = false;
        }
    }
    int wants = -1;
    // The game puts one into her hand, and does what it is asked.
    void draw() { game.is = 1; for (int k = 0; k < 90; k++) { frames(1); if (did(ASK_AWAY)) game.is = 0; } }
    bool did(uint32_t what) { const auto it = std::find_if(asked.begin(), asked.end(), [&](const auto& a) { return a.first == what; }); if (it == asked.end()) return false; last = it->second, asked.erase(it); return true; }
    LiveAsk last{};
    void hold(int h) { hand[h].grip = 1, frames(2); }
    void light(int h) { press[h] = true, frames(1); }
    void wait(float seconds) { frames(int(seconds / kFrame)); }
};
} // namespace

TEST(a_flare_comes_from_her_pockets_and_is_counted_until_it_is_lit) {
    Play p(2);
    p.draw();
    CHECK(p.things.held(1) >= 0 && p.flares.all().size() == 1 && p.flares.all()[0].hers && p.flares.keeps(p.things.held(1)) && p.flares.unlit(p.things) == 1);
    CHECK(!p.did(ASK_SPEND));
    p.wait(1); CHECK(p.things.held(1) >= 0); // (it stays without a grip)
    p.hold(1), p.light(1);
    CHECK(p.lit == 2 && p.uncapped.size() == 1 && p.did(ASK_SPEND) && !p.did(ASK_SPEND));
    CHECK(!p.flares.keeps(p.things.held(1)) && !p.flares.seen(p.things));
    p.wait(3.1f); CHECK(p.flares.seen(p.things) && p.flares.unlit(p.things) < 0);
    p.light(1); CHECK(p.uncapped.size() == 1); // (once is enough)
}

TEST(a_flare_in_each_hand) {
    Play p(2);
    p.draw(), p.hold(1), p.light(1), p.game.count = 1;
    p.wants = 0, p.draw(), p.hold(0), p.light(0), p.game.count = 0;
    CHECK(p.things.held(0) >= 0 && p.things.held(1) >= 0 && p.things.held(0) != p.things.held(1) && p.lit == 3);
    p.wait(3.2f);
    CHECK(p.flares.all()[0].burns() && p.flares.all()[1].burns() && p.flares.all()[0].number != p.flares.all()[1].number);
    p.hand[1].grip = 0, p.frames(1); // (one is let go of: the other hand's is still seen)
    CHECK(p.things.held(1) < 0 && p.things.held(0) >= 0 && p.flares.seen(p.things));
}

TEST(no_more_flares_than_she_has) {
    Play p(1);
    p.draw(), p.hold(1);
    p.wants = 0, p.draw(); // (the game gives the one that is in the other hand already)
    CHECK(p.things.held(0) < 0 && p.flares.all().size() == 1 && p.flares.comes() < 0);
    Play busy(3); // (and with no hand free it stays in her pockets)
    busy.draw(), busy.hold(1), busy.draw(), busy.hold(0);
    CHECK(busy.flares.all().size() == 2);
    busy.draw(), busy.wait(3);
    CHECK(busy.flares.all().size() == 2 && busy.flares.comes() < 0 && busy.gone.size() == 1);
}

TEST(a_thrown_flare_lies_where_the_games_does) {
    Play p(1);
    p.draw(), p.hold(1), p.light(1), p.wait(4);
    for (int k = 0; k < 8; k++) p.hand[1].at.at.z += 0.03f, p.frames(1);
    p.hand[1].grip = 0, p.frames(3);
    CHECK(p.things.held(1) < 0 && !p.did(ASK_LAY)); // (not while it flies)
    p.wait(5);
    CHECK(p.did(ASK_LAY));
    const LiveAsk at = p.last;
    CHECK(at.left > 105 && at.left < 116 && at.goes[0] == 0 && at.goes[1] == 0 && at.goes[2] == 0);
    const Stand is = p.things.all[size_t(p.flares.all()[0].thing)].now;
    CHECK(is.at.y < 0.1f && std::abs(at.rows[7] - is.at.y) < 0.13f && gt3r::render::length(V{at.rows[3], at.rows[7], at.rows[11]} - is.at) < 0.12f);
    CHECK(gt3r::render::length(V{at.rows[2], at.rows[6], at.rows[10]} - is.y) < 0.01f); // (it lies along its z)
    p.wait(1); CHECK(!p.did(ASK_LAY));
    // Taken again: the game's own is gone, and this one burns on.
    const uint32_t laid = p.flares.all()[0].laid;
    const float age = p.flares.all()[0].age;
    p.hand[1].at.at = p.hand[1].from = is.at + V{0, 0.03f, 0}, p.frames(2), p.hold(1);
    CHECK(p.things.held(1) == p.flares.all()[0].thing && p.did(ASK_END) && p.last.of == laid && p.flares.all()[0].laid == 0);
    CHECK(p.flares.all()[0].age > age && p.flares.all()[0].age < age + 0.2f && p.flares.seen(p.things));
}

TEST(a_flares_body_is_drawn_from_where_it_was_made) {
    Play p(1);
    p.draw(), p.hold(1), p.wait(0.5f);
    const Things::Thing& b = p.things.all[size_t(p.things.held(1))];
    CHECK(b.rest.at.y == -1000 && gt3r::render::length((b.now * b.rest.inverse()).point({0, -1000, 0}) - b.now.at) < 0.001f);
}

TEST(a_flare_that_falls_for_ever_is_gone) {
    Play p(1);
    p.draw(), p.hold(1), p.light(1);
    p.things.all[size_t(p.things.held(1))].now.at.y = 0, p.hand[1].at.at.x = 100, p.wait(0.5f); // (no floor there)
    p.hand[1].grip = 0, p.wait(8);
    CHECK(p.flares.all().empty() && p.gone.size() == 1 && !p.did(ASK_LAY));
}

TEST(a_flare_put_away_and_let_go_of_unlit) {
    Play p(1);
    p.draw(), p.hold(1);
    int one = p.things.held(1);
    p.hand[1].grip = 0;
    p.things.frame(kFrame, p.hand, {0, 1.6f, -0.3f}, room);
    CHECK(p.flares.stow(p.things, one, 1, p.world) && p.flares.all().empty() && !p.did(ASK_SPEND) && !p.did(ASK_GIVE)); // (the game counted it all the time)
    p.draw(), p.hold(1), one = p.things.held(1), p.hand[1].grip = 0, p.frames(1);
    CHECK(p.did(ASK_SPEND) && p.flares.keeps(one)); // (now it is the world's)
    p.game.count = 0, p.wait(3); CHECK(!p.did(ASK_LAY));
    CHECK(p.flares.stow(p.things, one, 0, p.world) && p.did(ASK_GIVE) && p.flares.hidden(one));
    p.game.count = 1, p.frames(1); CHECK(p.flares.all().empty());
    // If she can carry no more, it is there again.
    Play full(5);
    full.draw(), full.hold(1), one = full.things.held(1), full.hand[1].grip = 0, full.frames(1), full.flares.stow(full.things, one, 5, full.world);
    full.wait(1); CHECK(full.flares.hidden(one));
    full.wait(1); CHECK(!full.flares.hidden(one) && full.flares.all().size() == 1 && full.things.all[size_t(one)].shown);
}

TEST(a_flare_burns_down_by_the_games_time) {
    Play p(1);
    p.draw(), p.hold(1), p.light(1);
    p.frames(100, 0); CHECK(p.flares.all()[0].age == 0); // (the game stands)
    p.frames(1000, 0.1f); CHECK(p.flares.all()[0].burns());
    p.frames(250, 0.1f); CHECK(p.flares.all()[0].out() && !p.flares.seen(p.things) && p.things.held(1) >= 0); // (it is still in the hand)
    p.hand[1].grip = 0, p.frames(40, 0.1f); CHECK(p.flares.all().size() == 1);
    p.frames(20, 0.1f); CHECK(p.flares.all().empty() && p.gone.size() == 1);
}

TEST(a_scene_takes_her_hands_from_the_player) {
    Play p(2);
    p.draw(), p.hold(1), p.light(1), p.game.count = 1, p.wants = 0, p.draw(), p.hold(0), p.wait(4);
    p.scene = true, p.frames(5); CHECK(p.things.held(0) >= 0 && p.things.held(1) >= 0); // (a moment is no scene)
    p.asked.clear(), p.wait(4);
    CHECK(p.things.held(0) < 0 && p.things.held(1) < 0 && p.flares.all().size() == 1 && p.flares.all()[0].burns()); // the unlit one is in her pockets,
    CHECK(!p.did(ASK_SPEND) && p.did(ASK_LAY)); // the other on the floor
}

TEST(what_is_heard_of_flares_begins_once_and_ends) {
    Play p(2);
    std::map<std::string, int> on; // (how often each has begun, less how often it was ended)
    const auto hear = [&](float seconds) { for (int k = 0; k < int(seconds / kFrame); k++) { p.frames(1); for (const std::string s : p.flares.sounds(p.things)) if (s[0] == '-') on[s.substr(1, s.find('@') - 1)]--; else on[s]++; } };
    const auto is = [&](const char* s) { return on[s]; };
    p.draw(), p.hold(1), hear(0.1f); CHECK(on.empty());
    p.press[1] = true, hear(1); CHECK(is("Play_WPN_Flare_Burn_First_Spark") == 1 && is("Play_Flare_Held") == 0);
    hear(3); CHECK(is("Play_WPN_Flare_Burn_First_Spark") == 0 && is("Play_WPN_FLARE_Ignite_B") == 1 && is("Play_Flare_Held") == 1 && is("Play_WPN_Flare_Hold_metal_Debris") == 1);
    p.game.count = 1, p.wants = 0, p.draw(), p.hold(0), p.press[0] = true, hear(5); // the second: its sparks and that it catches are heard, burning is as it was
    CHECK(is("Play_WPN_FLARE_Ignite_B") == 2 && is("Play_Flare_Held") == 1 && is("Play_WPN_Flare_Burn_First_Spark") == 0);
    p.hand[1].grip = 0, hear(1); CHECK(is("Play_Flare_Throw") == 1 && is("Play_Flare_Held") == 1);
    p.hand[0].grip = 0, hear(1); CHECK(is("Play_Flare_Throw") == 2 && is("Play_Flare_Held") == 0 && is("Play_WPN_Flare_Hold_metal_Debris") == 0);
}
