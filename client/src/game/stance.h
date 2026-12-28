#pragma once

#include <algorithm>
#include <array>

// A server can give its players vehicles of its own: where they see a low sports car, this game has the pick-up that goes by
// the same number. The middle of theirs is nearer to the road. Ours was put there, stood half a metre in the road and was
// pushed out by the game, ten times a second. How much nearer it is tells the ground under the packets.
namespace sampde::stance {

constexpr float kSame = 0.15f;   // metres: springs and the unevenness of this game's roads, 0.08 in the packets of San Andreas's own
constexpr float kLeast = 0.2f;   // nothing on wheels has its middle nearer to the road

class Stance {
public:
    // rest: the middle of ours above the road it stands on; theirs: the middle in a packet above the ground there.
    void look(float rest, float theirs) {
        const float lower = rest - theirs;
        if (theirs < kLeast || lower < -kSame) return;  // in the air it is higher: that says nothing
        seen_[next_] = lower;
        next_ = (next_ + 1) % seen_.size();
        count_ = std::min(count_ + 1, seen_.size());
        std::array<float, 9> s = seen_;
        const auto end = s.begin() + count_;
        // Of the first few the least, then the one in the middle.
        const auto one = s.begin() + (count_ < 3 ? 0 : count_ / 2);
        std::nth_element(s.begin(), one, end);
        lift_ = *one > kSame ? *one : 0.0f;
    }
    float lift() const { return lift_; }  // what its packets lack
    // To be added to the height of one that is so far above the ground: never more than puts it on its wheels.
    float lift(float rest, float theirs) const { return std::clamp(rest - theirs, 0.0f, lift_); }

private:
    std::array<float, 9> seen_{};
    size_t next_ = 0, count_ = 0;
    float lift_ = 0;
};

}  // namespace sampde::stance
