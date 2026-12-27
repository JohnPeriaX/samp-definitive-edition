#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

namespace sampde::net {

// When the server gets its acknowledgements.
//
// A server counts what a client acknowledges in a second and bans its address for a minute above a limit ("ackslimit",
// 3000 by default), also when it sent that many messages itself: a streamer does so where a player drives through a
// crowded place. SA-MP's client acknowledges at once whatever came, and is out. Here what is too much for one second
// waits for the next one. The message itself is handled when it comes; the server at worst sends it once more.
//
// Pure rules, without a socket and without a clock: the unit test plays the server.
class AckPace {
public:
    using Range = std::pair<uint16_t, uint16_t>;  // first and last number, both acknowledged

    // The server's second begins with any acknowledgement and ends with the first range that comes later than that, which
    // still counts. What was sent within a second and a half may well be handled within one, after a delay on the way or in
    // the server.
    static constexpr uint64_t kWindowMs = 1500;
    static constexpr size_t kPerWindow = 2700;
    static constexpr size_t kPerDatagram = 256;
    static constexpr size_t kLeastPerWindow = 600;
    // A message that comes again this soon after its acknowledgement was on its way already.
    static constexpr uint64_t kCrossedMs = 50;

    AckPace() { clear(); }

    void clear() {
        waiting_.clear();
        sent_.clear();
        in_window_ = 0;
        state_.assign(65536, 0);
    }

    // The server has banned the address all the same: its limit is a lower one. Kept by clear().
    void stricter() { per_window_ = std::max(per_window_ * 3 / 5, kLeastPerWindow); }
    size_t per_window() const { return per_window_; }

    // A reliable message came, for the first time or again.
    void came(uint16_t number, uint64_t now, uint32_t ping_ms) {
        const uint32_t was = state_[number];
        if (was == kWaiting) return;
        if (was != kNever && static_cast<uint32_t>(stamp(now) - was) < ping_ms + kCrossedMs) return;
        state_[number] = kWaiting;
        waiting_.push_back(number);
    }

    size_t waiting() const { return waiting_.size(); }

    // Whether something may be acknowledged now.
    bool any(uint64_t now) {
        forget(now);
        return !waiting_.empty() && in_window_ < per_window_;
    }

    // What the next datagram acknowledges, in ascending ranges that take no more than `room` bits: 17 for a single number,
    // 33 for more in a row. The oldest go first.
    std::vector<Range> take(uint64_t now, size_t room) {
        std::vector<Range> ranges;
        if (!any(now)) return ranges;
        const size_t most = std::min({waiting_.size(), per_window_ - in_window_, kPerDatagram});
        std::vector<uint16_t> numbers(waiting_.begin(), waiting_.begin() + static_cast<std::ptrdiff_t>(most));
        std::sort(numbers.begin(), numbers.end());
        size_t bits = 0, taken = 0;
        for (const uint16_t n : numbers) {
            const bool goes_on = !ranges.empty() && ranges.back().second + 1 == n;
            const size_t more = goes_on ? (ranges.back().first == ranges.back().second ? 16 : 0) : 17;
            if (bits + more > room) break;
            bits += more;
            if (goes_on) ranges.back().second = n;
            else ranges.emplace_back(n, n);
            ++taken;
        }
        if (!taken) return ranges;
        const uint32_t at = stamp(now);
        for (size_t i = 0; i < taken; ++i) state_[numbers[i]] = at;
        if (taken == most) {
            waiting_.erase(waiting_.begin(), waiting_.begin() + static_cast<std::ptrdiff_t>(most));
        } else {  // no room for all of them: the others stay in their order
            waiting_.erase(std::remove_if(waiting_.begin(), waiting_.end(),
                                          [&](uint16_t n) { return state_[n] != kWaiting; }),
                           waiting_.end());
        }
        sent_.emplace_back(now, taken);
        in_window_ += taken;
        return ranges;
    }

private:
    static constexpr uint32_t kNever = 0, kWaiting = 1;

    // The time in a form that is never one of the two marks.
    static uint32_t stamp(uint64_t now) { return static_cast<uint32_t>(now) | 2u; }

    void forget(uint64_t now) {
        while (!sent_.empty() && now - sent_.front().first >= kWindowMs) {
            in_window_ -= sent_.front().second;
            sent_.pop_front();
        }
    }

    std::deque<uint16_t> waiting_;                    // came, not acknowledged yet, the oldest first
    std::deque<std::pair<uint64_t, size_t>> sent_;    // when and how many, within the window
    size_t in_window_ = 0;
    size_t per_window_ = kPerWindow;
    std::vector<uint32_t> state_;                     // of each number: never, waiting, or when it was acknowledged
};

}  // namespace sampde::net
