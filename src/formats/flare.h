#pragma once

// What a flare's fire is drawn with in a level: which of its surfaces (reds.bin). The level's scripts list them for each of the effects' own scripts, in the same order in every level
// (all 36 were looked at, 2026-12-28), but as other numbers in each. docs/SCENE.md, "A flare's fire".

#include <array>
#include <filesystem>
#include <set>

namespace iso {

struct FlareSurfaces {
    enum Part { Glow, Core, Bright, Smoke, Sparks, Hot, Flame, Bursts, Tail, Strikes, StrikesCore, StrikesBright, Spray, Flash, Struck, Great, kParts }; // of the one in a hand, as it burns; as it is struck; its great light
    std::array<int, kParts> of;   // -1: the level has none
    std::set<int> game;           // all that the game's own flares show, held or thrown: their fire, their lights
    bool any() const { return of[Flame] >= 0; }
};
FlareSurfaces find_flare(const std::filesystem::path& folder);

} // namespace iso
