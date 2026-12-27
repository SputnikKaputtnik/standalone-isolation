// How it is taught that violet things go to the chest (viewer/stash.h), and the words of it (viewer/hint.h).
#include "test_framework.h"

#include "viewer/hint.h"
#include "viewer/stash.h"

using namespace iso;

namespace {
using Says = StashLesson::Says;
constexpr float kFrame = 1 / 36.0f;
const gr::Vec3 kChest{0, 1.2f, 0.14f}, kHand{0.2f, 1.3f, 0.5f}, kEye{0, 1.6f, 0};
void run(StashLesson& l, float seconds, int thing, const gr::Vec3& at = kHand, bool there = false) { for (float t = 0; t < seconds; t += kFrame) l.frame(kFrame, thing, at, kEye, kChest, there, 0.5f); }
int sparks(const StashLesson& l) { const auto d = l.drawn(1); return int(std::count_if(d.tip.begin(), d.tip.end(), [](const auto& m) { return m[3] > 0; })); }
} // namespace

TEST(stash_is_shown_first_and_told_later) {
    StashLesson l;
    run(l, 1, -1);
    CHECK(l.drawn(1).much == 0 && l.says() == Says::Nothing);
    run(l, 2, 7);
    CHECK(l.drawn(1).much == 1 && sparks(l) > 0 && l.says() == Says::Nothing);
    CHECK(l.drawn(0).much == 0); // (all is dark)
    run(l, 2.2f, 7);
    CHECK(l.says() == Says::Stash);
    run(l, 0.1f, 7, kChest, true);
    CHECK(l.says() == Says::LetGo);
    run(l, 0.1f, 7);
    CHECK(l.says() == Says::Stash);
}
TEST(stash_needs_no_words_for_who_is_quick) {
    StashLesson l;
    run(l, 1.5f, 7), run(l, 0.5f, 7, kChest, true);
    CHECK(l.says() == Says::Nothing);
    run(l, 0.5f, 7, kChest, true); // (but for who holds it there and waits)
    CHECK(l.says() == Says::LetGo);
}
TEST(stash_begins_anew_with_the_next_thing) {
    StashLesson l;
    run(l, 5, 7), run(l, 0.5f, -1);
    CHECK(l.says() == Says::Nothing && l.drawn(1).much == 0);
    run(l, 1, 9);
    CHECK(l.says() == Says::Nothing && l.drawn(1).much == 1);
}
TEST(stash_sparks_go_from_the_thing_to_the_chest) {
    StashLesson l;
    float nearest = 9;
    int most = 0;
    for (int i = 0; i < 36 * 3; i++) {
        l.frame(kFrame, 7, kHand, kEye, kChest, false, 0);
        const auto d = l.drawn(1);
        most = std::max(most, sparks(l));
        for (size_t k = 0; k < d.tip.size(); k++) if (d.tip[k][3] > 0) {
            const gr::Vec3 p{d.tip[k][0], d.tip[k][1], d.tip[k][2]}, tail{d.tail[k][0], d.tail[k][1], d.tail[k][2]};
            CHECK(gr::length(p - kChest) + gr::length(p - kHand) < gr::length(kHand - kChest) + 0.12f);
            CHECK(gr::length(p - tail) < 0.09f);
            nearest = std::min(nearest, gr::length(p - kChest));
        }
    }
    CHECK(most >= 5);
    CHECK(nearest < 0.05f);
    run(l, 1.5f, 7, kChest, true); // (none from what is there)
    CHECK(sparks(l) == 0);
}
TEST(hint_changes_its_words_only_unseen_and_has_all_their_letters) {
    Hint h;
    CHECK(h.frame(0.1f, 0) > 0 && h.what() == 0);
    CHECK(h.frame(0.05f, 1) > 0 && h.what() == 0);
    h.frame(0.2f, 1), h.frame(0.1f, 1);
    CHECK(h.what() == 1);
    for (const char c : std::string("RTLIGNITESTASHATCHESTLETGO")) CHECK(std::any_of(Hint::letter(c), Hint::letter(c) + 7, [](uint8_t row) { return row != 0; }));
    const Hint::Picture p = Hint::picture("RT", true, {"IGNITE"});
    CHECK(p.wide == 62 * 4 && p.high == 17 * 4 && std::abs(p.metres() - 0.115f) < 1e-5f && p.rgba.size() == size_t(p.wide * p.high * 4));
}
