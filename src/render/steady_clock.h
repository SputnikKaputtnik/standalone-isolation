#pragma once

// The game's clock, as a steady one for what is drawn. The game's frames do not come one to each of ours: now and then one is late, and the next picture has
// two of them. What moves by the game's clock (smoke, flames, sparks) then stood still for a picture and went twice as far in the next, beside a hand and a head that
// move evenly. This goes by the time between the pictures shown, and is only led towards the game's: by a little each frame, never back.

#include <algorithm>
#include <cmath>
#include <deque>
#include <utility>

namespace iso {

class SteadyClock {
public:
    // The game's clock, of a frame of it that has come (more than one between two of ours, or none).
    void tell(double clock) {
        if (!told_any_ || clock < told_ || clock - told_ > kFar) begin(clock);
        else stands_ = clock == told_;
        told_ = clock, news_ = true;
    }
    // One of our frames, shown so many seconds after the one before. Its time by the game's clock.
    double frame(double passed) {
        if (!told_any_) return 0;
        passed = std::clamp(passed, 0.0, 0.1), real_ += passed;
        const bool news = std::exchange(news_, false);
        if (stands_) { // (paused: up to where it stands, and no farther)
            seen_.clear();
            return shown_ = std::max(shown_, std::min(told_, shown_ + passed));
        }
        if (news) { // how fast the game's time goes (a script may slow it)
            seen_.push_back({real_, told_});
            while (seen_.size() > 2 && real_ - seen_[1].first >= 0.6) seen_.pop_front();
            if (const double over = real_ - seen_.front().first; over >= 0.4) rate_ = (told_ - seen_.front().second) / over;
            if (std::abs(rate_ - 1) < 0.12) rate_ = 1;
        }
        double step = passed * rate_;
        if (news) {
            const double off = told_ - shown_ - step;
            if (std::abs(off) > kFar) { begin(told_); return shown_; }
            step += std::clamp(off * 0.04, -0.2 * step, 0.2 * step);
        }
        return shown_ = std::max(shown_, std::min(shown_ + step, told_ + kAhead)); // (a game that hangs is not run away from)
    }
    double now() const { return shown_; }

private:
    static constexpr double kFar = 0.25, kAhead = 0.1; // seconds
    void begin(double clock) { shown_ = told_ = clock, rate_ = 1, stands_ = false, told_any_ = true, seen_.clear(); }
    double told_ = 0, shown_ = 0, real_ = 0, rate_ = 1;
    bool told_any_ = false, news_ = false, stands_ = false;
    std::deque<std::pair<double, double>> seen_; // our time, the game's
};

} // namespace iso
