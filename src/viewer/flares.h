#pragma once

// Flares, as things of ours: capped, struck, burning, out; in a hand, on their way, or lying. The game keeps count of those in her pockets, and hands one out; from then on it is one of these. It is told what
// its world has to know: that one was used up, that a light can be seen in her hands, and where one lies burning, so that whoever looks for her comes to look there. docs/VR_MOMENTS.md, "Flares".

#include "render/flare_fire.h"
#include "viewer/things.h"

#include <functional>

namespace iso {

class Flares {
public:
    struct One {
        int thing, number;     // its body among the things; its own, for as long as it is there
        float age = -1;        // seconds since it was struck; below 0: capped
        bool hers = false;     // the game still counts it among those in her pockets
        bool in_hand = true;   // as of the frame before,
        float high = 0;        // and how high up that was, metres
        uint32_t laid = 0;     // the game's own that lies where this one does: LiveAsk::number of when it was put there; 0: none
        float still = 0;       // seconds that it has been out, in no hand
        float stows = 0;       // seconds more to wait for the game to have it in her pockets again,
        uint32_t counted = 0;  // who had so many
        bool capped() const { return age < 0; }
        bool burns() const { return FlareFire::burns(age); }
        bool out() const { return age >= FlareFire::kBurns; }
    };
    // What is done for them.
    struct World {
        std::function<int()> make;                                // another body, its cap on: its number among the things (-1: there are no more)
        std::function<void(int)> unmake, uncap;                   // a body is gone; its cap comes off
        std::function<uint32_t(uint32_t, const LiveAsk&)> ask;    // of the game: ASK_..; the number it gets
    };
    static constexpr float kLies = 5; // seconds that a burnt-out one is still there once no hand has it

    void clear() { all_.clear(), comes_ = -1, sent_ = false, scene_ = 0; }
    const std::vector<One>& all() const { return all_; }
    const One* of(int thing) const { for (const One& f : all_) if (f.thing == thing) return &f; return nullptr; }
    bool is(int thing) const { return thing >= 0 && (thing == comes_ || of(thing)); }
    bool hidden(int thing) const { const One* f = of(thing); return thing == comes_ || (f && f->stows > 0); }
    bool keeps(int thing) const { const One* f = of(thing); return f && f->capped() && f->stows <= 0; } // it goes into her pockets at her chest
    int comes() const { return comes_; } // the body of one that is on its way to a hand (-1: none)
    // The hand with one that its trigger would light (-1: none); a light that others see is in her hands.
    int unlit(const Things& t) const { for (const int h : {1, 0}) if (const One* f = of(t.held(h)); f && f->capped()) return h; return -1; }
    bool any_in_hand(const Things& t) const { return of(t.held(0)) || of(t.held(1)); }
    bool seen(const Things& t) const { for (const int h : {0, 1}) if (const One* f = of(t.held(h)); f && f->burns()) return true; return false; }

    // What is to be heard of them, at the ears, as the game's own has it in her hand (EQUIPMENT\FLARE_HELD): sparks while one is struck, then that it catches, and that it burns. What one that lies sounds like
    // is the game's to play, at the one that it has there; one let go of fades until then. An event by its name; "-": that one ends, "@" and so many ms from now.
    std::vector<const char*> sounds(const Things& t) {
        bool strikes = false, burns = false;
        int caught = 0, thrown = 0;
        for (const One& f : all_) {
            const bool held = t.all[size_t(f.thing)].hand >= 0;
            strikes |= held && !f.capped() && !f.burns() && !f.out(), burns |= held && f.burns(), caught += f.burns() || f.out(), thrown += !held && f.burns();
        }
        std::vector<const char*> all;
        if (strikes != strikes_) all.push_back(strikes ? "Play_WPN_Flare_Burn_First_Spark" : "-Play_WPN_Flare_Burn_First_Spark");
        if (caught > caught_ && burns) all.push_back("Play_WPN_FLARE_Ignite_B");
        if (burns != burns_) {
            if (burns) all.insert(all.end(), {"Play_Flare_Held", "Play_WPN_Flare_Hold_metal_Debris"});
            else all.insert(all.end(), {thrown > thrown_ ? "-Play_Flare_Held@1500" : "-Play_Flare_Held", "-Play_WPN_Flare_Hold_metal_Debris"});
        }
        if (thrown > thrown_) all.push_back("Play_Flare_Throw");
        strikes_ = strikes, burns_ = burns, caught_ = caught, thrown_ = thrown;
        return all;
    }

    // Before Things::frame. What the game has put into her hand is hers no longer to hold: it goes back to being counted, and one of these comes to the player's hand, the one
    // it was chosen for (`wants`, or -1), or else the right one, or the other, if they `may` take one. No more of them than she has.
    void comes(Things& t, const Things::Hand (&hands)[2], const bool (&may)[2], const LiveHeld& game, int wants, float dt, const World& world) {
        if (!game.is) sent_ = false;
        else if (!sent_) {
            sent_ = true, world.ask(ASK_AWAY, {});
            const auto hers = std::count_if(all_.begin(), all_.end(), [](const One& f) { return f.hers; });
            if (comes_ < 0 && uint32_t(hers) < game.count && (comes_ = world.make()) >= 0) waits_ = 0;
        }
        if (comes_ < 0) return;
        waits_ += dt;
        for (const int h : {wants, 1, 0}) if (h >= 0 && hands[h].is && may[h] && t.held(h) < 0 && (t.all[size_t(comes_)].grips[h] || waits_ > 1)) {
            put(t, comes_, h, hands[h]).hers = true, comes_ = -1;
            return;
        }
        if (waits_ > 3) world.unmake(comes_), comes_ = -1; // (no hand is free: it stays in her pockets)
    }
    // One of these, just made, into a hand: held as it is held best, and without a grip until there has been one.
    One& put(Things& t, int thing, int h, const Things::Hand& hand) {
        t.give(thing, h, hand, {0, 1, 0});
        t.all[size_t(thing)].kept = hand.grip < Things::kGrip, t.all[size_t(thing)].shown = true;
        // (Its `rest` stays where its body was made: what is drawn of it is measured from there.)
        all_.push_back({thing, ++numbers_});
        return all_.back();
    }
    // Let go of at her chest: into her pockets, if she can carry it. True if it is on its way there.
    bool stow(Things& t, int thing, uint32_t count, const World& world) {
        for (size_t i = 0; i < all_.size(); i++) if (One& f = all_[i]; f.thing == thing && f.capped() && f.stows <= 0) {
            if (f.hers) { remove(i, world); return true; }
            world.ask(ASK_GIVE, {}), f.stows = 1.5f, f.counted = count, t.all[size_t(thing)].awake = false, t.all[size_t(thing)].shown = false;
            return true;
        }
        return false;
    }
    // Struck, by the hand that has it (or by nobody: for a look at one).
    bool strike(int thing, const World& world) {
        for (One& f : all_) if (f.thing == thing && f.capped() && f.stows <= 0) {
            f.age = 0, world.uncap(thing);
            if (std::exchange(f.hers, false)) world.ask(ASK_SPEND, {});
            return true;
        }
        return false;
    }
    // After Things::frame. dt: the game's time, that stands as it does. pressed: a trigger, just now; gripped: that hand's grip is closed. scene: a scene of the game's has her hands. The hands that lit one (1, 2).
    int frame(Things& t, const bool (&pressed)[2], const bool (&gripped)[2], bool scene, uint32_t count, float dt, const World& world) {
        int lit = 0;
        scene_ = scene ? scene_ + dt : 0;
        const auto end = [&](One& f) { if (LiveAsk with{}; f.laid) with.of = f.laid, world.ask(ASK_END, with), f.laid = 0; };
        for (size_t i = 0; i < all_.size();) {
            One& f = all_[i];
            Things::Thing& b = t.all[size_t(f.thing)];
            if (f.stows > 0) {
                if (count > f.counted) { remove(i, world); continue; }
                if ((f.stows -= dt) <= 0) f.stows = 0, b.awake = b.shown = true; // (she can carry no more)
                i++;
                continue;
            }
            if (b.hand >= 0) f.high = b.now.at.y;
            if (!b.out || b.now.at.y < f.high - kFalls) { end(f), remove(i, world); continue; } // (it fell out of the world)
            if (b.hand >= 0 && scene_ > kScene) { // her hands are not the player's now: what burns falls, and what does not goes into her pockets
                t.drop(f.thing);
                if (f.capped()) { const size_t many = all_.size(); stow(t, f.thing, count, world); if (all_.size() < many) continue; }
            }
            const int h = b.hand;
            if (h >= 0 && gripped[h]) b.kept = false;
            if (h >= 0 && pressed[h] && strike(f.thing, world)) lit |= 1 << h;
            else if (f.age >= 0) f.age += dt;
            if (h < 0 && f.stows <= 0) {
                if (f.hers) f.hers = false, world.ask(ASK_SPEND, {}); // (let go of: it is the world's)
                if (f.burns() && !f.laid && !b.awake) f.laid = world.ask(ASK_LAY, lies(b, FlareFire::kBurns - f.age));
            } else end(f);
            f.still = f.out() && h < 0 ? f.still + dt : 0;
            f.in_hand = h >= 0;
            if (f.still > kLies) { remove(i, world); continue; }
            i++;
        }
        return lit;
    }

private:
    static constexpr float kFalls = 60; // metres: farther down there is no floor to come
    static constexpr float kScene = 0.3f; // seconds: shorter ones are no scenes
    void remove(size_t i, const World& world) { world.unmake(all_[i].thing), all_.erase(all_.begin() + ptrdiff_t(i)); }
    // How it lies, for the game to put its own there: that one lies along its z, and is put by its burning end.
    static LiveAsk lies(const Things::Thing& b, float left) {
        const Stand& s = b.now;
        const Things::V x = s.x, y = gt3r::render::cross(s.y, s.x), z = s.y, at = s.at + s.y * kEnd;
        LiveAsk with{};
        const float rows[12] = {x.x, y.x, z.x, at.x, x.y, y.y, z.y, at.y, x.z, y.z, z.z, at.z};
        std::copy_n(rows, 12, with.rows), with.left = left;
        return with;
    }
    static constexpr float kEnd = 0.1158f; // metres from its middle
    std::vector<One> all_;
    int comes_ = -1, numbers_ = 0;
    bool sent_ = false;       // the game has been asked to put away what it holds
    float waits_ = 0, scene_ = 0;
    bool strikes_ = false, burns_ = false; // what is heard just now,
    int caught_ = 0, thrown_ = 0;          // and how many burn, and do so in no hand
};

} // namespace iso
