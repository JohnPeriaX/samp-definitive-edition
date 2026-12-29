#include "game/carriage.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <tuple>

#include "game/car.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::carriage {
namespace {

using mem::at;
using mem::field;

constexpr uint32_t kAway = 500;      // ms of the game that our player was not at its wheel: another one may have been
constexpr ULONGLONG kJustNow = 250;  // ms: longer ago is a game that stands still
constexpr int kTowing = 10000;       // the hook goes no higher with something on it
constexpr ULONGLONG kToldFor = 150;  // ms, some packets: a key that was pressed and let go at once
constexpr float kLater = 1.2f, kLatest = 12;  // a packet may take that much longer than usual, and ticks at most

const uint16_t* (*g_theirs)() = nullptr;
uint16_t (*g_ours)() = nullptr;

using PartWayFn = int32_t(__fastcall*)(uintptr_t pad, uintptr_t car, float most);
using MovePartsFn = uint8_t(__fastcall*)(uintptr_t car, float to);
using PlaneInputsFn = void(__fastcall*)(uintptr_t car, uint8_t pad);
using HydraulicsFn = void(__fastcall*)(uintptr_t car);
using PadAxisFn = int32_t(__fastcall*)(uintptr_t pad);
PartWayFn o_part_way = nullptr;
MovePartsFn o_move_parts = nullptr;
PlaneInputsFn o_plane_inputs = nullptr;
HydraulicsFn o_hydraulics = nullptr;
PadAxisFn o_tilt_lr = nullptr, o_tilt_ud = nullptr;

// The one our player drives.
struct Own {
    uintptr_t car = 0;
    uint32_t time = 0;     // of the game, at the last frame
    ULONGLONG real = 0;
    int way = 0;           // its part went in that frame
    uint16_t before = 0;   // where the nozzles were until then
    bool stays = false;    // where the numpad or another driver has left it, until this game's key is pressed
    uint16_t tilt = 0;     // of its hydraulics: the keys that tilt it as it is tilted
    bool as_in_sa = false; // SA's keys move them, not this game's
    ULONGLONG jumped = 0;  // when they took it up or down
};
Own g_own;

// Of every vehicle with something that moves.
struct State {
    uintptr_t car = 0;
    float left = 0;     // of a step
    bool horn = false;  // its driver holds it
};
std::array<State, 32> g_states;
size_t g_next_state = 0;

State& state_of(uintptr_t car) {
    for (State& s : g_states)
        if (s.car == car) return s;
    State& s = g_states[g_next_state++ % g_states.size()];
    s = {car};
    return s;
}

constexpr int sign(int v) { return (v > 0) - (v < 0); }

uint16_t& place(uintptr_t car) { return field<uint16_t>(car, off::kVehiclePart); }

float ticks() { return at<float>(off::kTimeStep); }

int driver_type(uintptr_t car) {  // 0 = our player, 1 = another one
    const uintptr_t driver = field<uintptr_t>(car, off::kVehicleDriver);
    return driver ? field<int32_t>(driver, off::kPedType) : -1;
}

uint16_t held() { return at<uint16_t>(off::kPads + off::kPadDisabled) == 0 ? g_ours() : uint16_t{0}; }

int by_our_keys() { return sign(up_down(held())); }

// Our player is at its wheel in this frame. True: it was not until now.
bool takes(uintptr_t car) {
    const uint32_t now = at<uint32_t>(off::kTimeMs);
    const bool anew = g_own.car != car || now - g_own.time > kAway;
    if (anew) g_own = {car};
    g_own.time = now;
    g_own.real = GetTickCount64();
    return anew;
}

// Which way it can still go.
int within(uintptr_t car, const Part& p, int way) {
    const int least = p.most == part(525).most && car::trailer(car) ? kTowing : 0;
    return (way > 0 && place(car) >= p.most) || (way < 0 && place(car) <= least) ? 0 : way;
}

void moves(uintptr_t car, const Part& p, int way) {
    place(car) = static_cast<uint16_t>(moved(p, place(car), way, ticks(), state_of(car).left));
}

// Which way the ramp, the forks or the hook go in this frame.
int g_way = 0;
bool g_asked = false;

int32_t __fastcall hk_part_way(uintptr_t pad, uintptr_t car, float most) {
    const Part p = car ? part(car::model(car)) : Part{};
    if (!p.down) return o_part_way(pad, car, most);
    g_asked = true;
    int way = 0;
    const uint16_t* theirs = g_theirs();
    if (theirs) {
        way = within(car, p, p.down * sign(up_down(*theirs)));
        // At its lowest a hook takes the vehicle behind it. Another player's takes the one that player's packets say.
        if (way > 0 && p.most == part(525).most && place(car) + p.on * ticks() >= p.most) {
            place(car) = static_cast<uint16_t>(p.most - 1);
            way = 0;
        }
    } else if (driver_type(car) == 0) {
        const bool anew = takes(car);
        const int by_keys = p.down * by_our_keys();
        const uintptr_t action = at<uintptr_t>(off::kPartAction);
        // What the game's key wants is where it is now: else it went on by itself to where the last vehicle's is.
        if (action && (anew || by_keys || g_own.stays)) field<float>(action, off::kPartActionWish) = place(car);
        g_own.stays = by_keys != 0;
        way = g_own.way = within(car, p, by_keys ? by_keys : sign(static_cast<int16_t>(o_part_way(pad, car, most))));
    }
    g_way = way;
    return way * 128;
}

// The drum of a cement truck turns by the stick itself, up or not, and slowly back without it.
uint8_t turn_drum(uintptr_t car) {
    const uint16_t* theirs = g_theirs();
    const int type = driver_type(car);
    const int stick = theirs ? up_down(*theirs) : type == 0 ? up_down(g_ours()) : 0;
    if (!stick || type < 0 || type > 1) return o_move_parts(car, -1.0f);
    const uintptr_t pad = off::kPads + static_cast<uintptr_t>(type) * off::kPadSize;
    uint16_t& disabled = at<uint16_t>(pad + off::kPadDisabled);
    int16_t& up = at<int16_t>(pad + off::kPadRightStickUp);
    const uint16_t disabled_before = disabled;
    const int16_t up_before = up;
    if (theirs) disabled = 0;
    up = static_cast<int16_t>(-stick);
    const uint8_t result = o_move_parts(car, -1.0f);
    disabled = disabled_before;
    up = up_before;
    return result;
}

uint8_t __fastcall hk_move_parts(uintptr_t car, float to) {
    const int model = car::model(car);
    const Part p = part(model);
    if (to >= 0.0f || (!p.down && model != kMixer)) return o_move_parts(car, to);
    if (model == kMixer) return turn_drum(car);
    const uint16_t before = place(car);
    g_way = 0;
    g_asked = false;
    const uint8_t result = o_move_parts(car, to);
    // Four vehicles at a time have a shape that moves along, and those with hydraulics take them as well. Of a fifth one
    // the part is at least seen to move.
    const int type = driver_type(car);
    if (!g_asked && field<uint8_t>(car, off::kEntityStatus) >> 3 == 0 && (type == 0 || type == 1))
        hk_part_way(off::kPads + static_cast<uintptr_t>(type) * off::kPadSize, car, static_cast<float>(p.most));
    place(car) = before;
    moves(car, p, g_way);
    return result;
}

// A plane reads its driver's controls. All that this game does to the nozzles of a Hydra: to and fro by one key.
void __fastcall hk_plane_inputs(uintptr_t car, uint8_t pad) {
    if (car::model(car) != kHydra) return o_plane_inputs(car, pad);
    constexpr Part p = part(kHydra);
    const uint16_t before = place(car);
    const uint16_t* theirs = g_theirs();
    if (theirs || driver_type(car) != 0) {
        o_plane_inputs(car, pad);
        place(car) = before;
        moves(car, p, theirs ? within(car, p, sign(up_down(*theirs))) : 0);
        return;
    }
    if (takes(car)) g_own.stays = true;
    int32_t& to = at<int32_t>(off::kNozzlesWay);
    if (g_own.stays) to = before * 2 >= p.most ? 1 : -1;  // that key then sends them to the other end
    const int32_t to_before = to;
    o_plane_inputs(car, pad);
    const int by_keys = by_our_keys();
    if (by_keys) g_own.stays = true;
    else if (to != to_before) g_own.stays = false;
    place(car) = before;
    g_own.before = before;
    g_own.way = within(car, p, by_keys ? by_keys : g_own.stays ? 0 : sign(to));
    moves(car, p, g_own.way);
}

// --- hydraulics ---

const uint16_t* g_stick = nullptr;  // the keys they go by at this moment
bool g_asked_tilt = false;

int32_t tilt(PadAxisFn original, uintptr_t pad, int (*axis)(uint16_t), uint16_t less, uint16_t more) {
    g_asked_tilt = true;
    const uint16_t* keys = g_stick ? g_stick : g_theirs();
    if (keys) return axis(*keys);
    if (pad != reinterpret_cast<uintptr_t>(&at<uint8_t>(off::kPads))) return 0;
    int v = axis(held());
    if (!v) v = static_cast<int16_t>(original(pad));
    if (v) g_own.tilt |= v < 0 ? less : more;
    return v;
}
int32_t __fastcall hk_tilt_lr(uintptr_t pad) { return tilt(o_tilt_lr, pad, &left_right, kLeft, kRight); }
int32_t __fastcall hk_tilt_ud(uintptr_t pad) { return tilt(o_tilt_ud, pad, &up_down, kUp, kDown); }

bool g_jumps = false;
uint8_t __fastcall jumps(uintptr_t) { return g_jumps; }

// The game's own function with SA's keys in place of its input devices.
void by_keys(uintptr_t car, uint16_t keys, bool jump) {
    static std::array<uintptr_t, 16> functions;
    alignas(16) static uint8_t action[0x200] = {};
    const uintptr_t a = reinterpret_cast<uintptr_t>(action);
    functions.fill(reinterpret_cast<uintptr_t>(&jumps));
    field<uintptr_t>(a, 0) = reinterpret_cast<uintptr_t>(functions.data());
    field<float>(a, off::kActionStrength) = 1.0f;

    uint16_t& disabled = at<uint16_t>(off::kPads + (driver_type(car) == 1 ? off::kPadSize : 0) + off::kPadDisabled);
    uintptr_t& action_now = at<uintptr_t>(off::kHydraulicsAction);
    uintptr_t(&devices)[2] = at<uintptr_t[2]>(off::kInputDevices);
    uint8_t &hopping = field<uint8_t>(car, off::kVehicleHopping), &status = field<uint8_t>(car, off::kEntityStatus);
    const auto before = std::tuple(disabled, action_now, devices[0], devices[1], hopping, status);
    disabled = 0;
    action_now = a;
    devices[0] = devices[1] = 0;
    g_jumps = jump;
    g_stick = &keys;
    const int shape = field<int8_t>(car, off::kVehicleShape);
    if (keys & kMission && !jump && shape >= 0) {  // all the wheels: no stick says that
        status = static_cast<uint8_t>((status & 7) | off::kStatusPhysics << 3);
        std::fill_n(&at<float>(off::kWheelsOut + static_cast<uintptr_t>(shape) * off::kWheelsOutSize), 4, 1.0f);
    }
    o_hydraulics(car);
    g_stick = nullptr;
    std::tie(disabled, action_now, devices[0], devices[1], hopping, status) = before;
}

void __fastcall hk_hydraulics(uintptr_t car) {
    if (const uint16_t* theirs = g_theirs()) {
        State& s = state_of(car);
        const bool horn = (*theirs & kHorn) != 0;
        const bool pressed = horn && !s.horn;
        s.horn = horn;
        return by_keys(car, *theirs, pressed);
    }
    if (driver_type(car) != 0) return o_hydraulics(car);
    takes(car);
    const uintptr_t pad = reinterpret_cast<uintptr_t>(&at<uint8_t>(off::kPads));
    const uint16_t keys = held();
    const bool horn = mem::fn<uint8_t(__fastcall*)(uintptr_t)>(off::kFnPadHornDown)(pad) != 0;
    const uint16_t before = place(car);
    const auto high = [&] { return place(car) >= off::kHydraulicsHigh; };
    const bool was_high = high();
    g_asked_tilt = false;
    g_own.tilt = 0;
    o_hydraulics(car);
    if (high() != was_high) {
        g_own.jumped = GetTickCount64();
        return;
    }
    // At a keyboard this game leaves them alone but in a mode of its own, where the mouse tilts the car.
    if (horn || keys & (kUp | kDown | kLeft | kRight | kMission)) g_own.as_in_sa = true;
    if (!horn && !(keys & kMission) && (g_asked_tilt || !g_own.as_in_sa)) return;
    place(car) = before;
    by_keys(car, keys, horn);
}

}  // namespace

int moved(const Part& p, int from, int way, float ticks, float& left) {
    if (way == 0) {
        left = 0;
        return from;
    }
    const float go = (way > 0 ? p.on : p.back) * ticks + left;
    const int steps = static_cast<int>(go);
    left = go - static_cast<float>(steps);
    return std::clamp(from + way * steps, 0, p.most);
}

bool lean_of(uint32_t special, float& lean) {
    const float v = std::bit_cast<float>(special);
    if (!(std::fabs(v) <= 1.0f)) return false;
    lean = v;
    return true;
}

void Lean::hear(uint32_t special, float every) {
    float lean = 0;
    if (!lean_of(special, lean) || (!told_ && lean == 0)) return;
    to_ = lean;
    left_ = told_ ? std::min(every * kLater, kLatest) : 0;
    told_ = true;
}

float Lean::next(float from, float ticks) {
    const float part = left_ > ticks ? ticks / left_ : 1;
    left_ = std::max(left_ - ticks, 0.0f);
    return from + (to_ - from) * part;
}

bool on_two_wheels(uintptr_t car) { return car::kind(car) == car::Kind::Bike || car::kind(car) == car::Kind::Bmx; }

float lean(uintptr_t car) { return field<float>(car, off::kBikeLean); }

void lean(uintptr_t car, float angle) {
    field<float>(car, off::kBikeLean) = field<float>(car, off::kBikeLeanWanted) = angle;
    field<uint8_t>(car, off::kBikeLeanDone) = 0;
}

void install(const uint16_t* (*theirs)(), uint16_t (*ours)()) {
    g_theirs = theirs;
    g_ours = ours;
    const auto hook = [](const char* name, uintptr_t rva, const char* sig, auto detour, auto& original) {
        return hooks::attach(name, &at<uint8_t>(rva), sig, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original));
    };
    if (hook("which way a vehicle's part goes", off::kFnPartWay, off::kSigPartWay, &hk_part_way, o_part_way))
        hook("CAutomobile::UpdateMovingCollision", off::kFnMoveParts, off::kSigMoveParts, &hk_move_parts, o_move_parts);
    hook("CPlane::ProcessControlInputs", off::kFnPlaneInputs, off::kSigPlaneInputs, &hk_plane_inputs, o_plane_inputs);
    if (hook("hydraulics, left and right", off::kFnPadTiltLR, off::kSigPadTiltLR, &hk_tilt_lr, o_tilt_lr) &&
        hook("hydraulics, up and down", off::kFnPadTiltUD, off::kSigPadTiltUD, &hk_tilt_ud, o_tilt_ud))
        hook("CAutomobile::HydraulicControl", off::kFnHydraulics, off::kSigHydraulics, &hk_hydraulics, o_hydraulics);
}

uint32_t told(uintptr_t car) {
    if (car::model(car) == kHydra) return pack(place(car), g_own.car == car ? g_own.before : place(car));
    return on_two_wheels(car) ? std::bit_cast<uint32_t>(lean(car)) : 0;
}

uint16_t keys(uintptr_t car) {
    const ULONGLONG now = GetTickCount64();
    if (g_own.car != car || now - g_own.real > kJustNow) return 0;
    const int stick = g_own.way * part(car::model(car)).down;
    const uint16_t moves = stick < 0 ? kUp : stick > 0 ? kDown : uint16_t{0};
    return static_cast<uint16_t>(moves | g_own.tilt | (now - g_own.jumped < kToldFor ? kHorn : 0));
}

void hear(uintptr_t car, uint32_t special) {
    if (car::model(car) != kHydra) return;
    const auto angle = [&](int shift) { return static_cast<uint16_t>(std::min(special >> shift & 0xffff, 5000u)); };
    place(car) = angle(0);
    field<uint16_t>(car, off::kVehiclePartBefore) = angle(16);
}

}  // namespace sampde::carriage
