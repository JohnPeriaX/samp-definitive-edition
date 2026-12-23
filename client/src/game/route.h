#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "game/ped.h"

// The way along the roads that this game draws on its radar and on the map of its menu: here also to the server's
// checkpoint, and on foot.
namespace sampde::route {

bool install();  // false: the game's code is not what it should be, everything stays as the game has it

inline float apart(const ped::Vec3& a, const ped::Vec3& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

// Which mark the way leads to: the player's own on the map or the server's checkpoint, whichever came last.
class Choice {
public:
    enum class Way { kNone, kOwn, kGoal };

    Way look(const ped::Vec3* own, const ped::Vec3* goal, uint64_t now_ms) {
        // The own one moves with a click of the player. A server that has us follow somebody sets its checkpoint again
        // and again, a little further each time: that is still the same one.
        own_.look(own, 1.0f, 0, now_ms, last_);
        goal_.look(goal, kOther, 2000, now_ms, last_);
        if (!own_.there && !goal_.there) return Way::kNone;
        if (own_.there && goal_.there) return own_.order > goal_.order ? Way::kOwn : Way::kGoal;
        return own_.there ? Way::kOwn : Way::kGoal;
    }

    static constexpr float kOther = 50.0f;  // metres: a goal so far from the last one is another goal

private:
    struct Mark {
        bool there = false;
        ped::Vec3 at;
        uint64_t seen = 0;
        uint32_t order = 0;

        void look(const ped::Vec3* now_at, float other, uint64_t gap_ms, uint64_t now_ms, uint32_t& last) {
            if (now_at) {
                const bool gone = !there && (gap_ms == 0 || now_ms - seen > gap_ms);
                if (order == 0 || gone || apart(at, *now_at) > other) order = ++last;
                at = *now_at;
                seen = now_ms;
            }
            there = now_at != nullptr;
        }
    };
    Mark own_, goal_;
    uint32_t last_ = 0;
};

// How often the game may search. It goes through all the roads that are loaded, and searches whenever we are off the
// line: across a field that is in every frame. So a hundredth of the time at most, and less where no road leads.
class Pace {
public:
    bool may(uint64_t now_ms) const { return now_ms >= next_; }
    void at_once() { next_ = 0; }
    void searched(uint64_t now_ms, float took_ms, bool found) {
        const float wait = std::clamp(took_ms * 100.0f, 500.0f, 5000.0f);
        next_ = now_ms + static_cast<uint64_t>(found ? wait : std::max(wait, 1000.0f) * 2.0f);
    }

private:
    uint64_t next_ = 0;
};

}  // namespace sampde::route
