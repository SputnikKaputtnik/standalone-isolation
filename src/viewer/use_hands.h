#pragma once

// Which hand uses what is pointed at: the right one by A, the left one by X. The game has one thing at a time that can be used, and one button for it, so
// one hand has its pointer: the one that is on something, or the truer of two (tools/recomp/runtime/own_view.c). The other hand's button takes it over, and
// is the game's once the game has come to what that hand is at. docs/VR_MOMENTS.md, "Two hands to point with".

namespace iso {

class UseHands {
public:
    static constexpr float kWaits = 0.6f, kLeast = 0.12f; // seconds for the game to come to it; that its button is down at least, to be seen by it
    struct Buttons { bool a = false, x = false; };

    // Once a frame. down: each hand's button, the left one first; on: is each at something that can be used; by: the hand that has the pointer; met: the game
    // has found what that is at, and would use it. What the game is told instead:
    Buttons frame(float dt, const bool (&down)[2], const bool (&on)[2], int by, bool met) {
        Buttons to;
        for (int h = 0; h < 2; h++) {
            const bool pressed = down[h] && !was_[h], mine = met && by == h;
            was_[h] = down[h];
            if (pressed) is_[h] = mine ? Uses : on[h] ? Waits : h == 1 && met ? Nothing : Plain, for_[h] = 0; // (A is not for what the other hand is at)
            else for_[h] += dt;
            if (is_[h] == Waits) {
                if (mine) is_[h] = Uses, for_[h] = 0;
                else if (for_[h] > kWaits) is_[h] = Nothing;
            }
            if (!down[h] && (is_[h] != Uses || for_[h] >= kLeast) && is_[h] != Waits) is_[h] = Nothing;
            if (is_[h] == Uses) to.a = true;
            if (is_[h] == Plain) (h ? to.a : to.x) = true;
        }
        return to;
    }
    // The hand whose button waits for the game to come to what it is at, and 1; 0: none.
    unsigned wants() const { return is_[0] == Waits ? 1 : is_[1] == Waits ? 2 : 0; }
    void clear() { *this = UseHands{}; }

private:
    enum Is { Nothing, Plain, Waits, Uses };
    Is is_[2] = {Nothing, Nothing};
    bool was_[2] = {};
    float for_[2] = {};
};

} // namespace iso
