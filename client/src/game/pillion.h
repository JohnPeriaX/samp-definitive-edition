#pragma once

#include <cstdint>

// Two on a motorbike, around every ProcessControl of a player's ped.
//
// The game seats everybody as the driver and changes a passenger's pose a moment later, once. In a session that change
// was missing: the passenger rode along with its arms stretched out to handlebars that are not there (2026-12-22). So the
// pose is looked after here. And the control of a passenger, when it comes after the driver's, takes back the driver's
// marks by which the game lays the hands on the handlebars. SA's bikes look right without that, these do not.
namespace sampde::pillion {

// When to help the game with a passenger's pose.
class Watch {
public:
    enum class Do { kNothing, kSoftly, kAtOnce };
    // `driving`: how far the ped is in the driver's pose, 0..1; -1: it is not, or it is leaving it.
    Do look(float driving, uint64_t now_ms) {
        if (driving < 0) {
            seen_ms_ = 0;
            return Do::kNothing;
        }
        if (helped_ms_ && now_ms - helped_ms_ < kAgainMs) {  // something puts it back all the time
            helped_ms_ = now_ms;
            return Do::kAtOnce;
        }
        if (driving < kWhole) return Do::kNothing;  // it is just sitting down
        if (!seen_ms_) seen_ms_ = now_ms;
        if (now_ms - seen_ms_ < kPatienceMs) return Do::kNothing;  // the game's own change is due now
        seen_ms_ = 0;
        helped_ms_ = now_ms;
        return Do::kSoftly;
    }

private:
    static constexpr float kWhole = 0.99f;
    static constexpr uint64_t kPatienceMs = 120, kAgainMs = 1000;
    uint64_t seen_ms_ = 0, helped_ms_ = 0;
};

struct Marks {
    uintptr_t bike = 0;  // 0: this ped is no passenger of one
    uint16_t hands = 0;  // left and right
};

// An animation that a script ordered lies over the pose of the seat. One that is to stay in its last picture ("freeze"
// with an end) has no task any more that would take it away: somebody who was given one while getting on rode along
// lying down (2026-12-23). In SA-MP the player stays like that as well; here it fades away.
// `group`, `id`: of an animation, `delta`: how it fades, 1/s; `ordered`: a script's animation still runs.
bool left_over(int group, int id, float delta, bool ordered);

bool install();  // before acting::install(), which hooks a function this one looks at
Marks before(uintptr_t ped);
void after(uintptr_t ped, const Marks& marks);
bool calm(uintptr_t ped);  // now: true if such an animation was there. It is in a vehicle

}  // namespace sampde::pillion
