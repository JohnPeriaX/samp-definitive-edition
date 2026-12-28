#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace sampde::net {

// How many of the server's messages were lost on the way. It numbers them all, but sends the more urgent ones first, and
// what was lost once more: many numbers come after a later one, hundreds of them while one joins. So a number is lost
// only when it has not come for a while; F5 had shown a quarter of everything as lost for that.
//
// Pure rules, without a clock of its own.
class LostCount {
public:
    static constexpr uint64_t kWaitMs = 1500;
    static constexpr size_t kMostWaiting = 4096;  // beyond it the oldest ones are given up

    void came(uint16_t number, uint64_t now) {
        if (!any_) {
            any_ = true;
            newest_ = number;
            return;
        }
        const int16_t ahead = static_cast<int16_t>(number - newest_);
        if (ahead > 0) {
            for (uint16_t n = static_cast<uint16_t>(newest_ + 1); n != number; ++n) missing_.push_back({n, now});
            newest_ = number;
            while (missing_.size() > kMostWaiting) give_up();
        } else if (ahead < 0) {
            ++late_;
            const auto it = std::find_if(missing_.begin(), missing_.end(), [&](const Missing& m) { return m.number == number; });
            if (it != missing_.end()) missing_.erase(it);
            else if (lost_) --lost_;  // it had been given up
        }
    }

    uint64_t lost(uint64_t now) {
        while (!missing_.empty() && now - missing_.front().since >= kWaitMs) give_up();
        return lost_;
    }
    uint64_t late() const { return late_; }

private:
    struct Missing {
        uint16_t number;
        uint64_t since;
    };
    void give_up() {
        missing_.pop_front();
        ++lost_;
    }

    std::deque<Missing> missing_;  // the oldest first
    bool any_ = false;
    uint16_t newest_ = 0;
    uint64_t lost_ = 0, late_ = 0;
};

}  // namespace sampde::net
