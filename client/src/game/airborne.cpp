#include "game/airborne.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "game/follow.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "net/animations.h"

namespace sampde::airborne {
namespace {

using mem::field;

constexpr float kRests = 0.003f;       // per tick: who stands on something goes up and down slower than this
constexpr float kMoves = 0.01f;        // and this is no longer the end of a jump
constexpr float kPull = 0.1f;          // part of its way to its player it makes good per tick,
constexpr float kPullInAir = 0.2f;     // and in the air, where little time is left for it
constexpr float kOther = 0.5f;         // metres: not the same height any more
constexpr float kJumps = 0.05f;        // per tick: faster than this it goes up by a jump only
constexpr double kAlone = 15;          // ticks it is left alone: a packet comes every five, and one or two get lost
constexpr double kPatience = 12;       // ticks the key waits for the game,
constexpr double kGameTakes = 2;       // which takes it at once if it can
constexpr float kRises = 0.03f;        // per tick, its player: still on the way up,
constexpr float kMissed = 0.25f;       // or already so much higher
constexpr float kLegs = 1.0f;          // from the middle of somebody down to the feet
constexpr float kStepDown = 0.6f;      // the ground may be so much lower here than where its player is
constexpr double kLookAgain = 5;
constexpr double kTakesOffAgain = 10;  // something else the game does with it keeps it from jumping
constexpr float kLower = 0.7f;         // it stands so much lower: more than the ground may differ,
constexpr double kLowerFor = 15;       // and not only because it comes later

struct Set {
    std::vector<int> ids;
    explicit Set(std::initializer_list<const char*> names) {
        for (const char* name : names) ids.push_back(net::animations::find("PED", name));
    }
    bool has(int id) const { return id && std::find(ids.begin(), ids.end(), id) != ids.end(); }
};

bool of_file(int animation, const char* start) {
    const char* const name = net::animations::name(animation);
    return name && std::strncmp(name, start, std::strlen(start)) == 0;
}

}  // namespace

Told told(int animation, float up, float before) {
    static const Set flies{"JUMP_GLIDE", "FALL_GLIDE", "FALL_FALL"}, leaps{"JUMP_LAUNCH", "JUMP_LAUNCH_R"},
        lands{"JUMP_LAND", "FALL_LAND", "FALL_COLLAPSE"};
    const bool rests = std::fabs(up) < kRests;
    // At the top of a jump it stands still for one packet, on an edge that has caught it for all of them.
    if (flies.has(animation)) return rests && std::fabs(before) < kRests ? Told::kGround : Told::kAir;
    if (std::fabs(up) > kMoves && (leaps.has(animation) || lands.has(animation))) return Told::kAir;
    if (leaps.has(animation)) return Told::kLeaves;
    if (of_file(animation, "PED:CLIMB") || of_file(animation, "PED:SWIM") || of_file(animation, "SWIM:") ||
        of_file(animation, "PARACHUTE:"))
        return Told::kElse;
    return rests || lands.has(animation) ? Told::kGround : Told::kElse;
}

void Flight::packet(const Packet& p) {
    const Told was = told_;
    told_ = p.flies ? Told::kElse : told(p.animation, p.up, up_);
    const double passed = p.time - came_;
    // Nothing is as even as a fall: its speed tells to the millisecond when a packet was sent, whenever it comes.
    took_ = 0;
    if (was == Told::kAir && told_ == Told::kAir && p.up < up_) took_ = (up_ - p.up) / follow::gravity();
    else if (was == Told::kAir || told_ == Told::kAir) took_ = follow::kAsLong;
    // Somebody who is thrown about falls too, whatever the animation is.
    falls_ = told_ == Told::kAir ||
             (told_ == Told::kElse && !p.flies && passed > 1 && passed < 3 * kAlone && p.up - up_ < -follow::gravity() / 2 * passed);
    // Its first packet with the key may have got lost.
    if (p.jump || (told_ == Told::kLeaves && was != Told::kLeaves && task_ != Task::kLeaps && !alone_)) pressed_ = p.time;
    up_ = p.up;
    came_ = p.time;
}

bool Flight::jumps(double time) const {
    return time - pressed_ < kPatience && (told_ == Told::kGround || told_ == Told::kLeaves);
}

void Flight::sees(Task task) {
    if (task == Task::kLeaps && task_ != Task::kLeaps) pressed_ = kNever;
    task_ = task;
}

Step Flight::step(const Now& n, const std::function<bool(float down)>& ground) {
    Step s;
    s.up = n.up;
    const float off = n.to - n.z;
    const Task was = task_;
    sees(n.task);
    const bool leaves = !n.stands && n.up > kJumps && was != Task::kFlies && (n.task == Task::kLeaps || n.task == Task::kFlies);
    if (n.stands || told_ == Told::kAir || told_ == Told::kElse || n.time - left_ > kAlone) alone_ = false;
    if (leaves && !alone_ && (told_ == Told::kGround || told_ == Told::kLeaves)) {
        alone_ = true;
        left_ = n.time;
    }
    if (told_ == Told::kElse || n.swims) {
        if (!n.stands) s.up = n.to_up + off * kPull;
        else if (std::fabs(off) > kOther) s.up += off * kPull;
        return s;
    }
    if (alone_) {
        s.alone = true;
        return s;
    }
    if (told_ == Told::kAir) {
        // Also out of its own jump that is not off the ground yet: the key came late.
        const bool rises = n.to_up > kRises || off > kMissed;
        s.takes_off = rises && n.task != Task::kClimbs && (n.stands || n.task != Task::kFlies) && n.time - raised_ > kTakesOffAgain;
        if (s.takes_off) raised_ = n.time;
        if (!n.stands || s.takes_off) s.up = n.to_up + off * kPullInAir;
        return s;
    }
    if (n.stands) {
        looked_ = kNever;
        s.leaps = told_ == Told::kLeaves && n.task != Task::kLeaps && n.task != Task::kClimbs && jumps(n.time) && n.time - pressed_ > kGameTakes;
        if (s.leaps) pressed_ = kNever;
        if (off < kLower) lower_ = kNever;
        else if (lower_ == kNever) lower_ = n.time;
        s.lifts = off > kLower && n.time - lower_ > kLowerFor;
        if (s.lifts) s.up = off * kPull;
        else if (std::fabs(off) > kOther) s.up += off * kPull;
        return s;
    }
    // Down to the ground it falls like everybody, and lands by itself: led there it came down ever slower and hung in the
    // air a little above it, for seconds.
    if (looked_ == kNever || n.time - looked_ > kLookAgain) {
        looked_ = n.time;
        nothing_ = off > kStepDown || !ground(kLegs + kStepDown - off);
    }
    if (nothing_) s.up = off * kPull;
    return s;
}

// --- of the game ----------------------------------------------------------------------------------

namespace {

bool g_ready = false;

template <typename Fn>
Fn method(uintptr_t object, uintptr_t offset) {
    return field<Fn>(field<uintptr_t>(object, 0), offset);
}

// Both kinds are made in the same way where the game makes them, all fields empty (0x1363788, 0x1353cca).
uintptr_t make_task(uintptr_t methods) {
    const uintptr_t task = g_ready ? mem::fn<uintptr_t(__fastcall*)(size_t)>(off::kFnNewTask)(off::kSmallTaskSize) : 0;
    if (task) field<uintptr_t>(task, 0) = reinterpret_cast<uintptr_t>(&mem::at<uint8_t>(methods));
    return task;
}

// The game may fail on a ped whose model it has not made well.
void does(uintptr_t ped, uintptr_t task) {
    __try {
        mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(off::kFnSetTask)(field<uintptr_t>(ped, off::kPedIntelligence), task);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

}  // namespace

bool install() {
    const auto is_of = [](uintptr_t methods, const char* type) {  // what its GetTaskType returns
        return hooks::check("the type of a task", mem::at<const void*>(methods + off::kVtTaskType), type);
    };
    g_ready = hooks::check("CTask::operator new", &mem::at<uint8_t>(off::kFnNewTask), off::kSigNewTask) &&
              hooks::check("CPedIntelligence sets a task", &mem::at<uint8_t>(off::kFnSetTask), off::kSigSetTask) &&
              hooks::check("CTaskComplexJump", &mem::at<uint8_t>(off::kJumpMade), off::kSigJumpMade) &&
              hooks::check("CTaskComplexInAirAndLand", &mem::at<uint8_t>(off::kFlightMade), off::kSigFlightMade) &&
              is_of(off::kVtableJump, "B8 D3 00 00 00 C3") && is_of(off::kVtableInAirAndLand, "B8 F0 00 00 00 C3");
    return g_ready;
}

Task task_of(uintptr_t ped) {
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    uintptr_t task = 0;
    for (uintptr_t k = 0; mind && !task && k < off::kPrimaryTasks; ++k)
        task = field<uintptr_t>(mind, off::kIntelligenceTasks + k * sizeof(uintptr_t));
    for (int depth = 0; task && depth < 8; ++depth) {
        const uintptr_t below = method<uintptr_t(__fastcall*)(uintptr_t)>(task, off::kVtSubTask)(task);
        if (!below) break;
        task = below;
    }
    switch (task ? method<int32_t(__fastcall*)(uintptr_t)>(task, off::kVtTaskType)(task) : -1) {
        case off::kTaskSimpleJump: return Task::kLeaps;
        case off::kTaskSimpleInAir: return Task::kFlies;
        case off::kTaskSimpleLand: return Task::kLands;
        case off::kTaskSimpleClimb: return Task::kClimbs;
        default: return Task::kNone;
    }
}

void leap(uintptr_t ped) {
    if (const uintptr_t task = make_task(off::kVtableJump)) does(ped, task);
}

void take_off(uintptr_t ped) {
    lift(ped);  // as at the end of the game's own leap (0x135372e)
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    for (uintptr_t k = 0; k < off::kScriptedTask; ++k)  // a blow or a fall goes before whatever it is to do
        if (field<uintptr_t>(mind, off::kIntelligenceTasks + k * sizeof(uintptr_t))) return;
    if (const uintptr_t task = make_task(off::kVtableInAirAndLand)) {
        field<uint8_t>(task, off::kInAirByJump) = 1;
        does(ped, task);
    }
}

void lift(uintptr_t ped) { field<uint32_t>(ped, off::kPedFlags) &= ~off::kPedStanding; }

}  // namespace sampde::airborne
