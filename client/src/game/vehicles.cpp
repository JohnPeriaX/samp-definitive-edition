#include "game/vehicles.h"

#include "debuglog.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <utility>

#include "config.h"
#include "game/adrift.h"
#include "game/car.h"
#include "game/carpaint.h"
#include "game/carparts.h"
#include "game/carriage.h"
#include "game/follow.h"
#include "game/footing.h"
#include "game/gangzones.h"
#include "game/mapmark.h"
#include "game/memory.h"
#include "game/mounted.h"
#include "game/native.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/plates.h"
#include "game/pool.h"
#include "game/radarmap.h"
#include "game/remote.h"
#include "game/riders.h"
#include "game/route.h"
#include "game/vehicleprototype.h"
#include "game/vehicle_handling_instance.h"
#include "game/seats.h"
#include "game/stance.h"
#include "game/wreck.h"
#include "hooks.h"
#include "log.h"
#include "net/clock.h"
#include "net/messages.h"

namespace sampde::vehicles {
namespace {

namespace msg = net::msg;
using ped::Vec3;

constexpr float kTickUs = 20000.0f;          // the game counts speed per 1/50 s
constexpr float kStaleTicks = 150.0f;        // without a packet for so long the driver is gone or paused
constexpr float kUntoldTicks = 50.0f;        // and nobody tells any more where one goes that nobody drives
constexpr float kRolls = 0.02f;              // per tick: it is still on its way
constexpr int kToldPerFrame = 3;
constexpr ULONGLONG kHitchAgainMs = 1000;
constexpr float kLift = 0.25f;               // SA-MP puts new cars a little above their place
constexpr float kNearEnough = 200.0f;        // metres: a car farther off waits for its ground without asking
constexpr float kSinksNear = 200.0f;         // metres: farther off one that is under water is not lost (samp.dll 0x1b8d0)
constexpr float kDegreesPerRadian = 180.0f / 3.14159265f;
constexpr int kGroundChecks = 8;             // parked cars looked at per frame
constexpr float kHome = 1.5f;                // metres along the ground: farther off its place it was pushed away
constexpr float kFallen = 0.3f;              // metres under its place
constexpr float kDrop = 2.0f;                // under its lowest point: so far down it is let go at once...
constexpr float kDeep = 100.0f;              // ...and so far when what is around has had its time to come
constexpr ULONGLONG kSettledMs = 5000;
constexpr float kObjectsAround = 100.0f;
constexpr ULONGLONG kSlowModelMs = 10000;
constexpr ULONGLONG kStrobeOverMs = 1500;   // a strobe light changes several times a second
constexpr ULONGLONG kFlyingMs = 2000;        // a helicopter whose pilot's first packet comes this soon was in the air
constexpr float kMostTurn = 0.02f;           // of a followed vehicle, per tick and axis
constexpr float kUnderWheels = 0.5f;         // metres: the ground its driver is on
constexpr float kOnWheels = 0.9f;            // how far up the roof points: it stands on the wheels, not on its side
constexpr float kOtherMake = 0.3f;           // metres lower: worth a line in the log
constexpr float kDeeper = 0.4f;              // metres into the ground: no spring gives way that far
constexpr ULONGLONG kOnSpringsMs = 500;      // it has found its feet where it was put
constexpr float kLongest = 50.0f;            // metres: no part of a vehicle is farther from its middle
constexpr float kSeatFromMiddle = 8.0f;      // and no seat farther than this
constexpr int kFirstComponent = 1000, kLastComponent = 1193;
constexpr int kNitro5 = 1008, kNitro10 = 1010;  // and 1009 with two boosts between them
constexpr uint64_t kPartsUs = 3000;             // for the parts of one vehicle in a frame
constexpr float kReaches = 45.0f;               // ticks: a packet of somebody on a vehicle is hardly more behind it
constexpr float kRollsAlone = 0.1f;             // per tick: a parked one that the player on it pushes does not go so fast

// What the server has changed since the last update.
enum Change : uint32_t {
    kPosition = 1, kAngle = 2, kHealth = 4, kColour = 8, kPaintjob = 16, kInterior = 32, kDamage = 64, kParams = 128,
    kSpeed = 256, kTrailer = 512, kLock = 1024, kPlate = 2048
};

struct Vehicle {
    msg::VehicleAdd info;       // as the server wants it, kept up to date
    vehicle_handling_instance::Registry::Owner instance_handling;
    msg::VehicleParams params;
    uint32_t changes = 0;
    int32_t handle = -1;        // in the pool of the game, -1 = not there
    ULONGLONG asked_at = 0;     // when its model was requested
    bool told_slow = false;
    bool impossible = false;    // this game has no such vehicle
    bool frozen = false;        // waits for the ground under it, or
    bool stays = false;         // is held where the server has it: it slides away in our game alone
    ULONGLONG back_at = 0;      // when it was put back there
    footing::Watch watch;
    Wreck wreck;
    bool arrives = false;       // the changes are how it was when it came
    int proof = -1;             // nothing harms it, -1 = not told yet
    Vec3 speed, turn_speed;     // kSpeed
    bool has_turn_speed = false;
    Parts parts;                 // its components
    ULONGLONG component_at = 0;  // when the last model of one was asked for
    int trailer = -1;
    ULONGLONG hitched_at = 0;
    bool strobed = false;        // one front lamp is broken in a whole front,
    ULONGLONG lamps_at = 0;      // and when the server last changed its lamps

    net::CarSync sync;          // of its driver
    uint64_t sync_us = 0;
    follow::Track track;
    follow::Glider glider;
    follow::Turner turner;
    stance::Stance stance;
    carriage::Lean lean;
    float raised = 0;           // what that adds to the height in the last packet
    ULONGLONG made_at = 0;      // when it came into the world here
    bool driven = false;
    bool own_ground = false;    // where its driver has it no other vehicle carries it
    bool fresh = false, first = false;

    bool led = false;           // nobody drives it, another player tells where it goes: `track` is that way then
    bool ours = false;          // our player sat at its wheel, or pulled it, in the last frame
    adrift::Watch loose;
    bool telling = false;       // it moves, and the server hears of that from us
    ULONGLONG told_at = 0;      // when we last told it where it is,
    Vec3 told_speed;            // and how fast it went
    adrift::State towed;        // behind another player's vehicle
    bool towed_fresh = false;

    std::string number;         // on its plates, as the server has sent it; empty: SA-MP's own
    plates::Shown plate;

    int32_t blip = -1;          // its marker on the radar
    int blip_kind = 0;          // kNoMarker, kScanned or kObjective

    aboard::Trail trail;        // where it has been in the last second or two
};

// SA-MP's markers of vehicles (samp.dll CVehicle::ProcessMarkers): the server's objective gets a big yellow one, with the
// arrow above it; every empty vehicle within 200 m a small faint blue square on the radar. Colours 1006 and 1004 of
// samp.dll's radar colour table.
constexpr int kNoMarker = 0, kScanned = 2, kObjective = 3;  // the second is also the blip's display (2 radar, 3 both)
constexpr float kScannerDistance = 200.0f;
constexpr uint32_t kObjectiveColour = 0xE2C063FF;
std::vector<int32_t> g_doomed_blips;

net::ServerInfo g_server;
std::map<int, Vehicle> g_vehicles;
vehicle_handling_instance::Registry g_instance_handling;
struct DoomedVehicle {
    int32_t handle;
    vehicle_handling_instance::Registry::Owner instance_handling;
};
std::vector<DoomedVehicle> g_doomed;
std::vector<uintptr_t> g_gliding;  // in this frame
std::vector<std::pair<uintptr_t, float>> g_leaning;
std::vector<uintptr_t> g_others;   // those other players drive in this frame, with a ground of their own
bool g_no_crashes = false;         // the server's word: vehicles with drivers pass through each other
int g_ground_next = 0;          // where the round of the parked cars goes on

uintptr_t car_of(const Vehicle& v) { return v.handle < 0 ? 0 : car::from_handle(v.handle); }



Vehicle* get(int id) {
    auto it = g_vehicles.find(id);
    return it == g_vehicles.end() ? nullptr : &it->second;
}

adrift::State state_of(uintptr_t c) { return {car::position(c), car::rotation(c), car::speed(c), car::turn_speed(c)}; }

void hold(Vehicle& v, uintptr_t c) {
    car::freeze(c);
    car::set_speed(c, {});
    car::set_turn_speed(c, {});
    v.frozen = true;
}

void let_go(Vehicle& v, uintptr_t c) {
    car::unfreeze(c);
    v.frozen = v.stays = false;
}

// Where the server has it: a new copy of it would have to start there, and there it has to be when nobody moves it.
void set_place(Vehicle& v, const Vec3& p, const rot::Quat& rotation) {
    v.info.pos = {p.x, p.y, p.z};
    const rot::Vec3 front = rot::to_basis(rotation).forward;
    v.info.angle = std::atan2(-front.x, front.y) * kDegreesPerRadian;
}

void remove(Vehicle& v) {
    if (v.blip >= 0) g_doomed_blips.push_back(v.blip);
    v.blip = -1;
    v.blip_kind = kNoMarker;
    if (v.handle >= 0) g_doomed.push_back({v.handle, std::move(v.instance_handling)});
    else v.instance_handling.reset();
    v.handle = -1;
    v.trail.clear();
}

void delete_doomed() {
    for (const int32_t blip : g_doomed_blips) native::Command(0x0164).i(blip).run();  // remove_blip
    g_doomed_blips.clear();
    for (const auto& doomed : g_doomed) {
        const int32_t handle = doomed.handle;
        const uintptr_t c = car::from_handle(handle);
        if (!c) continue;
        car::take_everybody_out(c);
        native::Command(0x00A6).i(handle).run();  // delete_car
    }
    g_doomed.clear();
}

bool occupied(uintptr_t c) {
    if (car::sitting(c, 0)) return true;
    for (int seat = 1, seats = car::passenger_seats(c); seat <= seats; ++seat)
        if (car::sitting(c, seat)) return true;
    return false;
}

void mark(Vehicle& v, uintptr_t c, const Vec3* me_at) {
    int want = kNoMarker;
    if (v.params.objective == 1) {
        want = kObjective;
    } else if (me_at && !occupied(c)) {
        const Vec3 p = car::position(c);
        const float dx = p.x - me_at->x, dy = p.y - me_at->y, dz = p.z - me_at->z;
        if (dx * dx + dy * dy + dz * dz < kScannerDistance * kScannerDistance) want = kScanned;
    }
    if (want == v.blip_kind) return;
    if (v.blip >= 0) native::Command(0x0164).i(v.blip).run();  // remove_blip
    v.blip = -1;
    v.blip_kind = want;
    if (want == kNoMarker) return;
    native::Command add(0x0161);  // add_blip_for_car_old: car, colour, display
    add.i(v.handle).i(1).i(want).out().run();
    v.blip = add.out_int();
    if (v.blip < 0) return;
    native::Command(0x0165).i(v.blip).i(static_cast<int32_t>(want == kObjective ? kObjectiveColour : radarmap::kScannedColour)).run();
    // SA's own 0161 leaves the size at 1 (a small square), 0187 for a player's ped makes it 3; the DE drew both alike.
    native::Command(0x0168).i(v.blip).i(want == kObjective ? 3 : 1).run();  // change_blip_scale
}

// SA-MP has no traffic: every vehicle is the server's. The DE still puts cars on the roads far away, with the
// generators of traffic and parked cars off. Once a second whatever is in the pool and not the server's goes, but
// the wagons of a train (the server makes only the engine) and what the local player sits in.
bool train_model(int model) {
    return model == 449 || model == 537 || model == 538 || model == 569 || model == 570 || model == 590;
}

ULONGLONG g_strangers_at = 0;

void remove_strangers(uintptr_t me) {
    const ULONGLONG now = GetTickCount64();
    if (now - g_strangers_at < 1000) return;
    g_strangers_at = now;
    const auto* p = mem::at<const pool::Pool*>(off::kVehiclePool);
    if (!p) return;
    const uintptr_t mine = me ? ped::vehicle(me) : 0;
    const Vec3 at = me ? ped::position(me) : Vec3{};
    static int told = 0;
    for (int32_t i = 0; i < p->size; ++i) {
        if (p->flags[i] & 0x80) continue;
        const uintptr_t c = reinterpret_cast<uintptr_t>(p->objects) + static_cast<uintptr_t>(i) * off::kVehicleSize;
        if (c == mine || id_of(c) >= 0) continue;
        const int model = mem::field<int16_t>(c, off::kEntityModel);
        if (train_model(model)) continue;
        const int32_t handle = car::handle_of(c);
        if (handle < 0) continue;
        if (told < 30 && ++told) {
            const Vec3 pos = car::position(c);
            const float dx = pos.x - at.x, dy = pos.y - at.y;
            SLOG("vehicles: the game's own vehicle %d (model %d) at %.0f %.0f %.0f, %.0f m away: removed", handle, model,
                 pos.x, pos.y, pos.z, std::sqrt(dx * dx + dy * dy));
        }
        native::Command(0x00A6).i(handle).run();  // delete_car, its people with it
    }
}

// --- how a vehicle looks and works ------------------------------------------------------------

void paint(const Vehicle& v) {
    native::Command(0x0229).i(v.handle).i(v.info.colour1).i(v.info.colour2).run();  // change_car_colour
}

void apply_lock(const Vehicle& v) { native::Command(0x020A).i(v.handle).i(v.params.doors == 1 ? 2 : 1).run(); }  // lock_car_doors

// In the order of samp.dll 0xe3d0. Whatever is neither 0 nor 1 stays as it is.
void apply_params(Vehicle& v, uintptr_t c) {
    const msg::VehicleParams& p = v.params;
    const auto set = [](uint8_t value) { return value <= 1; };
    apply_lock(v);
    const int lights = p.lights == 1 ? 2 : (set(p.lights) || g_server.manual_engine) ? 1 : 0;
    native::Command(0x067F).i(v.handle).i(lights).run();  // force_car_lights: 0 = by the time of day, 1 = off, 2 = on
    if (set(p.boot)) car::set_door(c, 1, p.boot == 1);
    if (set(p.bonnet)) car::set_door(c, 0, p.bonnet == 1);
    if (set(p.alarm)) car::set_alarm(c, p.alarm == 1);
    if (set(p.siren)) car::set_siren(c, p.siren == 1);
    for (int k = 0; k < 4; ++k)
        if (set(p.door[k])) car::set_door(c, 2 + k, p.door[k] == 1);
    for (int k = 0; k < 4; ++k)
        if (set(p.window[k])) car::set_window(c, 2 + k, p.window[k] == 0);  // 0 is an open one
}

// What keep_engine wants, by the vehicle's slot in the pool: the sound of a vehicle asks for it (engine_wish).
constexpr int32_t kWishSlots = 4096;
struct EngineWish {
    int32_t handle = -1;
    int8_t engine = -1;
    uint16_t insisted = 0;  // frames in a row the game had started it again
};
EngineWish g_wishes[kWishSlots];

// The engine starts and stops by itself when somebody gets in or out, so this has to insist.
void keep_engine(const Vehicle& v, uintptr_t c, int id) {
    // What the server said; else it runs while somebody is at the wheel, or never when the server switches the engines
    // (samp.dll 0x1ba64).
    const bool said = v.params.engine == 0 || v.params.engine == 1;
    int wanted = said ? v.params.engine : !g_server.manual_engine && (v.driven || car::sitting(c, 0)) ? 1 : 0;
    // A helicopter or a plane nobody sits in: the game stops its engine and its rotor (as under SA-MP, which set it
    // once when the server said); started again every frame against it, it fought the game each frame.
    const car::Kind kind = car::kind(c);
    if (wanted == 1 && !v.driven && (kind == car::Kind::Heli || kind == car::Kind::Plane) && !car::sitting(c, 0))
        wanted = -1;
    const int32_t slot = v.handle >> 8;
    EngineWish* wish = slot >= 0 && slot < kWishSlots ? &g_wishes[slot] : nullptr;
    if (wish) {
        if (wish->handle != v.handle) *wish = EngineWish{v.handle};
        wish->engine = static_cast<int8_t>(wanted);
    }
    if (wanted < 0 || car::wrecked(c) || car::engine(c) == (wanted == 1)) {
        if (wish) wish->insisted = 0;
        return;
    }
    native::Command(0x0918).i(v.handle).i(wanted).run();  // set_car_engine_on
    if (wish && ++wish->insisted == 30)
        SLOG("vehicles: the game turns the engine of vehicle %d (model %d) %s again every frame, the server wants it %s", id,
             car::model(c), wanted ? "off" : "on", wanted ? "on" : "off");
}

void queue_component(Vehicle& v, int component, bool add) {
    if (component >= kFirstComponent && component <= kLastComponent) v.parts.said(component, add);
}

bool has_component(uintptr_t c, int component) {
    const int16_t* const on = &mem::field<int16_t>(c, off::kVehicleUpgrades);
    return std::find(on, on + off::kVehicleUpgradeCount, component) != on + off::kVehicleUpgradeCount;
}

bool refill(uintptr_t c, int component) {
    return mounted::fill_nitro(c, component == kNitro5 ? 5 : component == kNitro10 ? 10 : 2);
}

// All in one frame, as samp.dll does it (0xb1a70, 0xb1b50): the car is never drawn without a part that is only changed.
void work_on_components(Vehicle& v, uintptr_t c, int id) {
    using Do = Parts::Step::Do;
    std::deque<Parts::Step>& steps = v.parts.steps();
    if (steps.empty()) return;
    const car::Kind kind = car::kind(c);
    if (kind != car::Kind::Automobile && kind != car::Kind::MonsterTruck) {  // nothing to screw them on
        steps.clear();
        return;
    }
    for (Parts::Step& s : steps) {
        if (s.what != Do::kRenew) continue;
        const bool nitro = s.component >= kNitro5 && s.component <= kNitro10;
        const bool on = has_component(c, s.component);
        if (nitro ? !on || !refill(c, s.component) : !on) s.what = Do::kPutOn;  // the game takes the old one off
    }
    std::erase_if(steps, [](const Parts::Step& s) { return s.what == Do::kRenew; });

    // First all the models, each part needs its own.
    const ULONGLONG now = GetTickCount64();
    bool ready = true;
    for (Parts::Step& s : steps) {
        if (s.what != Do::kPutOn) continue;
        if (!s.asked) {
            native::Command(0x06E9).i(s.component).run();  // request_vehicle_mod
            s.asked = true;
            v.component_at = now;
        }
        ready &= native::Command(0x06EA).i(s.component).run();  // has_vehicle_mod_loaded
    }
    if (!ready && now - v.component_at <= kSlowModelMs) return;
    const uint64_t begin = net::now_us();
    while (!steps.empty()) {
        const Parts::Step s = steps.front();
        steps.pop_front();
        if (s.what == Do::kTakeOff) {
            native::Command(0x06E8).i(v.handle).i(s.component).run();  // remove_vehicle_mod
            continue;                                                  // never the last thing before a picture
        }
        if (native::Command(0x06EA).i(s.component).run()) {
            native::Command(0x06E7).i(v.handle).i(s.component).out().run();  // add_vehicle_mod
            native::Command(0x06EB).i(s.component).run();                    // mark_vehicle_mod_as_no_longer_needed
        } else {
            SLOG("vehicles: component %d of vehicle %d does not load", s.component, id);
        }
        if (net::now_us() - begin > kPartsUs) break;  // a new car with many of them
    }
}

void set_angle(const Vehicle& v) { native::Command(0x0175).i(v.handle).f(v.info.angle).run(); }  // set_car_heading

// The server puts the vehicle elsewhere while our player is getting in: in SA-MP the game takes it along, there or under
// the ground on the way.
void stay_behind(uintptr_t c, const Vec3& to) {
    constexpr float kElsewhere = 10.0f;
    const uintptr_t me = ped::local();
    if (!me || ped::vehicle(me)) return;
    const Vec3 at = car::position(c);
    if (std::hypot(to.x - at.x, to.y - at.y, to.z - at.z) < kElsewhere) return;
    if (ped::task_vehicle(me, off::kTaskEnterAsDriver) != c && ped::task_vehicle(me, off::kTaskEnterAsPassenger) != c) return;
    SLOG("vehicles: vehicle %d is put elsewhere while the player gets in: it stays here", id_of(c));
    native::Command(0x0792).i(ped::handle_of(me)).run();  // clear_char_tasks_immediately
}

void apply_changes(Vehicle& v, uintptr_t c) {
    const uint32_t changes = v.changes;
    v.changes = 0;
    if (changes & kPosition) {
        if (v.frozen) v.stays = false;  // the server has another place for it
        stay_behind(c, {v.info.pos.x, v.info.pos.y, v.info.pos.z});
        car::teleport(c, {v.info.pos.x, v.info.pos.y, v.info.pos.z});
        v.first = true;  // its driver's packets start anew there
    }
    if (changes & kAngle) set_angle(v);
    if (changes & kHealth) car::set_health(c, v.info.health);
    if (changes & kPaintjob && v.info.paintjob) {
        const int paintjob = carpaint::paintjob(c, v.info.paintjob - 1);
        if (paintjob != carpaint::kKeep) native::Command(0x06ED).i(v.handle).i(paintjob).run();  // give_vehicle_paintjob
    }
    if (changes & (kColour | kPaintjob)) paint(v);
    if (changes & kInterior) car::set_area(c, v.info.interior);
    if (changes & kDamage) {
        const car::Damage d = {v.info.panels, v.info.doors, v.info.lights, v.info.tyres};
        car::set_damage(c, d, v.arrives);
        v.strobed = car::left_by_strobe(d);
        if (v.arrives) v.lamps_at = 0;
    }
    v.arrives = false;
    if (changes & kParams) apply_params(v, c);
    else if (changes & kLock) apply_lock(v);
    if (changes & kSpeed) {
        if (v.has_turn_speed) car::set_turn_speed(c, v.turn_speed);
        else car::set_speed(c, v.speed);
    }
    if (changes & (kPosition | kSpeed) && !v.frozen) car::wake(c);
    if (changes & kPlate) plates::put(mem::field<uintptr_t>(c, off::kEntityRwObject), v.number, v.plate);
    if (changes & kTrailer) {
        const Vehicle* t = v.trailer >= 0 ? get(v.trailer) : nullptr;
        const uintptr_t now = car::trailer(c), wanted = t ? car_of(*t) : 0;
        if (now && now != wanted) native::Command(0x07AC).i(car::handle_of(now)).i(v.handle).run();  // detach
        if (wanted && now != wanted) {
            native::Command(0x0893).i(t->handle).i(v.handle).run();  // attach
            v.hitched_at = GetTickCount64();
        }
        if (t && !wanted && !t->impossible) v.changes |= kTrailer;  // it is still on its way
    }
}

// Once the blinking has stopped both lamps shine.
void after_strobe(int id, Vehicle& v, uintptr_t c) {
    if (!v.strobed || GetTickCount64() - v.lamps_at < kStrobeOverMs) return;
    v.strobed = false;
    car::mend_front_lamps(c);
    DLOG("vehicles: a strobe light has left vehicle %d with lights %02X: both lamps shine", id, v.info.lights);
}

// --- into the world ----------------------------------------------------------------------------

using PlaceOnRoadFn = void(__fastcall*)(uintptr_t car);
PlaceOnRoadFn o_place_on_road = nullptr;
bool g_creating = false;

// The server's vehicles stand where the server says, not on the road nearby: see kFnPlaceOnRoad.
void __fastcall hk_place_on_road(uintptr_t car) {
    if (!g_creating) o_place_on_road(car);
}

// False: nothing has happened yet, the model is on its way.
bool create(int id, Vehicle& v) {
    const msg::VehicleAdd& info = v.info;
    const int requested_model = static_cast<int>(info.model);
    const bool custom = vehicleprototype::is_custom(requested_model);
    const int model = custom ? vehicleprototype::game_model(requested_model) : requested_model;
    const ULONGLONG now = GetTickCount64();
    if (custom) {
        const auto state = vehicleprototype::prepare(model);
        if (state == vehicleprototype::State::unavailable) v.impossible = true;
        if (state != vehicleprototype::State::ready) return false;
    }
    if (!v.asked_at) {
        const int kind = native::vehicle_kind(model);
        if (kind < 0 || kind == static_cast<int>(car::Kind::Train)) {
            SLOG("vehicles: vehicle %d cannot be shown, model %d %s", id, model, kind < 0 ? "is not here" : "is a train");
            v.impossible = true;
            return false;
        }
        native::request_model(model);
        v.asked_at = now;
    }
    if (!native::model_loaded(model)) {
        if (now - v.asked_at > kSlowModelMs && !v.told_slow) {
            SLOG("vehicles: model %d of vehicle %d is slow to load", model, id);
            v.told_slow = true;
        }
        return false;
    }
    v.asked_at = 0;
    v.told_slow = false;
    if (car::free_slots() < 1) return false;

    native::Command make(0x00A5);  // create_car
    v.impossible = true;           // should the game fail in there, this one is not tried again
    g_creating = true;
    make.i(model).f(info.pos.x).f(info.pos.y).f(info.pos.z).out().run();
    g_creating = false;
    v.impossible = false;
    native::release_model(model);
    v.handle = make.out_int();
    const uintptr_t c = car::from_handle(v.handle);
    if (!c) {
        SLOG("vehicles: vehicle %d, model %d: create_car failed", id, model);
        v.handle = -1;
        v.impossible = true;
        return true;
    }
    if (!custom) {
        const uintptr_t structure = mem::field<uintptr_t>(c, 1456);
        if (structure) {
            const uint8_t idx = mem::field<uint8_t>(structure, 222);
            const uintptr_t table = mem::g_base + 0x5656020;
            DLOG("vehicles: vanilla model %d structure+222 %u handling mask %#x", model, idx,
                 idx < 250 ? mem::field<uint32_t>(table + static_cast<uintptr_t>(idx) * 148, 4) : 0);
        }
    }
    if (custom && (!vehicleprototype::bind_handling(c) || !vehicleprototype::ensure_suspension(c))) {
        SLOG("vehicles: vehicle %d, model %d: handling or suspension is unavailable", id, model);
        native::Command(0x00A6).i(v.handle).run();
        v.handle = -1;
        v.impossible = true;
        return true;
    }
    const bool two_wheels = car::kind(c) == car::Kind::Bike || car::kind(c) == car::Kind::Bmx;
    const bool lift = !v.driven && !two_wheels && car::kind(c) != car::Kind::Boat;
    // create_car has put it on the road nearby.
    car::teleport(c, {info.pos.x, info.pos.y, info.pos.z + (lift ? kLift : 0.0f)});
    set_angle(v);
    car::freeze(c);
    v.frozen = true;
    v.stays = false;
    v.watch = {};
    v.first = true;
    v.made_at = GetTickCount64();
    v.wreck = {};
    v.loose.settles();
    v.trail.clear();
    v.arrives = true;
    v.proof = -1;
    v.parts.on_a_new_copy();
    v.changes = kHealth | kColour | kPaintjob | kInterior | kDamage | kParams | kPlate | (v.trailer >= 0 ? kTrailer : 0u);
    return true;
}

// --- out of it ---------------------------------------------------------------------------------

bool burnt(uintptr_t c) { return car::wrecked(c) || car::health(c) <= 0.0f; }

// True: it is taken out of the world, for good or to be made anew.
bool wreck_goes(int id, Vehicle& v, uintptr_t c, uintptr_t me) {
    if (c && me && ped::vehicle(me) == c) return false;  // first our player has to die in there
    const Wreck::Do what = v.wreck.look(c && burnt(c), GetTickCount64());
    if (what == Wreck::Do::kNothing) return false;
    const bool anew = what == Wreck::Do::kMakeAnew;
    SLOG("vehicles: vehicle %d (model %u) had blown up here: %s", id, v.info.model,
         anew ? "it is whole for the server, so it is made anew" : "the wreck goes");
    if (c && !v.driven) set_place(v, car::position(c), car::rotation(c));
    remove(v);
    return true;
}

// --- moving ------------------------------------------------------------------------------------

bool flies(uintptr_t c) { return car::kind(c) == car::Kind::Heli || car::kind(c) == car::Kind::Plane; }

// Ticks since the last packet about it.
float age_of(const Vehicle& v, uint64_t now) { return now > v.sync_us ? static_cast<float>(now - v.sync_us) / kTickUs : 0.0f; }

// Its wheels are on something solid.
bool stands(uintptr_t c) {
    const bool two_wheels = car::kind(c) == car::Kind::Bike || car::kind(c) == car::Kind::Bmx;
    return car::wheels_down(c) >= (two_wheels ? 1 : 3);
}

// track: v's own, or as it is on our ground.
void move(int id, Vehicle& v, uintptr_t c, const follow::Track& track, bool glides, uint64_t now) {
    const follow::Motion at = {car::position(c), car::rotation(c), car::speed(c)};
    const follow::Frame frame = {static_cast<double>(now) / follow::kTickUs, mem::at<float>(off::kTimeStep), v.fresh, v.first};
    follow::Correction to;
    if (glides) {
        g_gliding.push_back(c);
        v.turner.on = false;
        to = follow::glide(at, track, frame, v.glider);
    } else {
        v.glider.on = false;
        const follow::Body body = {car::floats(c), stands(c), [c](const Vec3& place) {
                                       float floor = 0;
                                       return footing::floor_under(place, car::depth(c) + kUnderWheels, floor, c);
                                   },
                                   [c, top = at.position.z](const Vec3& place) {
                                       float floor = 0;
                                       const float rest = car::rest_height(c);
                                       return rest > 0 && footing::floor_under({place.x, place.y, top}, rest + kUnderWheels, floor, 0, c) &&
                                              place.z < floor + rest - kDeeper && place.z > floor - kDeeper;
                                   }};
        to = follow::correct(at, track, frame, body, v.turner);
    }
    if (to.place) {
        if (!v.first)
            DLOG("vehicles: vehicle %d (model %u, %s) is put %.1f %.1f %.1f m on from %.1f %.1f %.1f, its wheels %s, packets every %.0f ms",
                 id, v.info.model, glides ? "gliding" : "by its physics", to.position.x - at.position.x,
                 to.position.y - at.position.y, to.position.z - at.position.z, at.position.x, at.position.y, at.position.z,
                 stands(c) ? "down" : "up", track.every * 20.0f);
        car::teleport(c, to.position);
    }
    if (to.place || glides) {
        car::set_turn_speed(c, {});
    } else {
        // As samp.dll does: the synced rotation leads, the physics may only help.
        const Vec3 t = car::turn_speed(c);
        car::set_turn_speed(c, {std::clamp(t.x, -kMostTurn, kMostTurn), std::clamp(t.y, -kMostTurn, kMostTurn),
                                std::clamp(t.z, -kMostTurn, kMostTurn)});
    }
    car::set_rotation(c, to.rotation);
    if (to.push) {
        car::set_speed(c, to.speed);
        car::wake(c);
    }
}

// Two vehicles that other players drive have hit each other where they are, and what came of it is in the packets of both
// drivers. Here each of them is late, one more than the other: when this game pushed them apart once again, they climbed
// each other and were put back ten times a second. One that stands on another one is still carried by it.
using PreCollision = void(__fastcall*)(uintptr_t vehicle, uintptr_t other, bool shift, bool* no_collision, bool* ignored,
                                       bool* fixed, bool* stuck);
PreCollision o_pre_collision = nullptr;

uintptr_t cab_of(uintptr_t c) { return mem::field<uintptr_t>(c, off::kVehicleTowedBy); }

bool is_others(uintptr_t c) {
    const auto among = [](uintptr_t x) { return x && std::find(g_others.begin(), g_others.end(), x) != g_others.end(); };
    return among(c) || among(cab_of(c));
}

void __fastcall hk_pre_collision(uintptr_t vehicle, uintptr_t other, bool shift, bool* no_collision, bool* ignored, bool* fixed,
                                 bool* stuck) {
    if (remote::carried(other)) {
        *no_collision = true;
        return;
    }
    if ((mem::field<uint8_t>(other, off::kEntityStatus) & 7) == off::kEntityIsVehicle && cab_of(vehicle) != other &&
        cab_of(other) != vehicle) {
        const bool pass = g_no_crashes && car::sitting(vehicle, 0) && car::sitting(other, 0);  // samp.dll 0xa0dd0
        if (pass || (is_others(vehicle) && is_others(other))) {
            *no_collision = true;
            return;
        }
    }
    o_pre_collision(vehicle, other, shift, no_collision, ignored, fixed, stuck);
}

void follow_driver(int id, Vehicle& v, uintptr_t c, uint64_t now) {
    const net::CarSync& s = v.sync;
    const bool glides = follow::glides(flies(c), car::ground_loaded(c), v.track);
    if (age_of(v, now) > kStaleTicks && !glides) {  // what glides hangs where the packets ended
        v.glider.on = v.turner.on = false;
        return;
    }
    if (v.frozen) let_go(v, c);
    // One that came into view with somebody at the controls has been flying for a while.
    if (v.first && car::kind(c) == car::Kind::Heli && car::engine(c) && GetTickCount64() - v.made_at < kFlyingMs)
        car::rotor_at_speed(c);
    if (v.fresh) {
        const Vec3& there = v.track.last.position;
        float floor = 0;
        const bool swims = car::floats(c), ground = !swims && footing::floor_under(there, car::depth(c) + kUnderWheels, floor, 0, c);
        v.own_ground = glides || swims || ground;
        v.raised = 0;
        if (const float rest = car::rest_height(c), theirs = there.z - floor; ground && rest > 0) {
            const float before = v.stance.lift();
            if (rot::to_basis(v.track.last.rotation).up.z > kOnWheels) v.stance.look(rest, theirs);
            v.raised = v.stance.lift(rest, theirs);
            if (before == 0 && v.stance.lift() > kOtherMake)
                DLOG("vehicles: vehicle %d (model %u) is another one for its driver: %.2f m above the road, ours %.2f", id, v.info.model,
                     theirs, rest);
        }
    }
    follow::Track track = v.track;
    track.last.position.z += v.raised;
    move(id, v, c, track, glides, now);
    if (v.own_ground) g_others.push_back(c);
    if (v.fresh) {
        car::set_health(c, s.car_health);
        v.wreck.told(s.car_health, true, GetTickCount64());
        if (car::siren(c) != s.siren) car::set_siren(c, s.siren);
        if (car::kind(c) == car::Kind::Plane && car::gear_up(c) != s.gear_up)
            native::Command(0x08E6).i(v.handle).i(s.gear_up ? 1 : 0).run();  // set_plane_undercarriage_up
        carriage::hear(c, s.special);
        if (v.first) v.lean = {};
        if (carriage::on_two_wheels(c)) v.lean.hear(s.special, v.track.every);
        const int trailer = s.trailer ? s.trailer : -1;
        const bool lost = trailer >= 0 && car::trailer(c) != find(trailer) && GetTickCount64() - v.hitched_at > kHitchAgainMs;
        if (trailer != v.trailer || lost) {
            v.trailer = trailer;
            v.changes |= kTrailer;
        }
    }
    if (v.lean.told()) g_leaning.emplace_back(c, v.lean.next(carriage::lean(c), mem::at<float>(off::kTimeStep)));
    v.fresh = v.first = false;
}

// Nobody drives it: it goes where another player tells, and rests where that one says it does.
void follow_teller(int id, Vehicle& v, uintptr_t c, uint64_t now) {
    if (age_of(v, now) > kUntoldTicks) {
        v.led = v.fresh = v.glider.on = v.turner.on = false;
        return;
    }
    follow::Track track = v.track;
    adrift::State told = {track.last.position, track.last.rotation, track.last.speed, {}};
    if (v.frozen && v.stays && v.fresh && !adrift::rests_there(state_of(c), told)) let_go(v, c);  // theirs goes somewhere
    if (v.frozen) {  // nothing solid is there yet
        if (std::exchange(v.fresh, false)) {
            car::teleport(c, told.position);
            car::set_rotation(c, told.rotation);
        }
        return;
    }
    const adrift::State here = state_of(c);
    if (car::wheels_down(c) > 0) told = adrift::on_own_ground(here, told);
    track.last = {told.position, told.rotation, told.speed};
    const bool rests = adrift::rests_there(here, told);
    const bool rolls = std::hypot(told.speed.x, told.speed.y, told.speed.z) > kRolls;
    const bool glides = rolls && follow::glides(flies(c), car::ground_loaded(c), v.track);
    if (!glides) track.between = 0;  // tilted as on our ground, it is no way to turn on in
    if (!rests) move(id, v, c, track, glides, now);
    else v.glider.on = v.turner.on = false;
    v.fresh = v.first = false;
}

// A trailer behind another player's vehicle hangs on that here as well; only what it is off is made good.
void follow_cab(Vehicle& v, uintptr_t c) {
    v.towed_fresh = false;
    const adrift::Correction to = adrift::trailer(state_of(c), v.towed);
    if (!to.any) return;
    if (to.place) car::teleport(c, to.to.position);
    car::set_rotation(c, to.to.rotation);
    if (v.frozen) return;
    car::set_speed(c, to.to.speed);
    car::set_turn_speed(c, to.to.turn);
    car::wake(c);
}

// Something solid under a parked car that is at `at`, seen from `from` above it.
bool floor_of(const Vehicle& v, uintptr_t c, const Vec3& at, const Vec3& from, float& floor) {
    const float lowest = from.z - at.z + car::depth(c);
    if (footing::floor_under(from, lowest + (v.frozen ? kDrop : kDeep), floor, c)) return true;
    return v.frozen && GetTickCount64() - v.made_at > kSettledMs && !objects::waiting_near(from, kObjectsAround) &&
           footing::floor_under(from, lowest + kDeep, floor, c);
}

// A parked car must not fall through ground that is not there: not loaded yet or any more, an object of the server that
// is still to come, or nothing at all in this game. A few per frame in turn.
void check_ground(const Vec3& me) {
    const int count = static_cast<int>(g_vehicles.size());
    if (count == 0) return;
    auto it = g_vehicles.upper_bound(g_ground_next);
    for (int k = 0; k < std::min(count, kGroundChecks); ++k) {
        if (it == g_vehicles.end()) it = g_vehicles.begin();
        Vehicle& v = it->second;
        const int id = g_ground_next = it->first;
        ++it;
        const uintptr_t c = car_of(v);
        if (!c || v.driven || car::sitting(c, 0) || (v.frozen && v.stays)) continue;
        const Vec3 p = car::position(c);
        const Vec3 place = {v.info.pos.x, v.info.pos.y, v.info.pos.z};
        const bool home = std::fabs(p.x - place.x) < kHome && std::fabs(p.y - place.y) < kHome;
        const bool loaded = std::fabs(p.x - me.x) < kNearEnough && std::fabs(p.y - me.y) < kNearEnough && car::ground_loaded(c);
        const bool carried = car::floats(c) || car::towed(c);  // by the water, by another vehicle: needs no floor
        float floor = p.z - 1.0f;
        const bool ground = loaded && (carried || floor_of(v, c, p, {p.x, p.y, home ? std::max(p.z, place.z) : p.z}, floor));
        // On its wheels or on its roof, its middle is above the floor.
        switch (v.watch.look(v.frozen, ground, floor, p.z)) {
        case footing::Watch::Do::kLetGo:
            let_go(v, c);
            break;
        case footing::Watch::Do::kHold:
            if (!carried && p.z < place.z - kFallen && (home || (loaded && !ground))) {
                static int told = 0;
                if (told < 20 && ++told)
                    SLOG("vehicles: vehicle %d (model %u) fell from %.1f %.1f %.1f to %.1f: back it goes", id, v.info.model,
                         place.x, place.y, place.z, p.z);
                car::teleport(c, place);  // the server and the other players have it there
                set_angle(v);
            }
            hold(v, c);
            break;
        case footing::Watch::Do::kNothing:
            break;
        }
    }
}

}  // namespace

void configure(const net::ServerInfo& server) { g_server = server; }

void reset() {
    for (auto& [id, v] : g_vehicles) remove(v);
    g_vehicles.clear();
    g_instance_handling.clear();
    vehicleprototype::reset();
    for (EngineWish& w : g_wishes) w = EngineWish{};
    g_no_crashes = false;
}

bool on_rpc(uint8_t id, net::BitStream in) {
    using namespace net::msg;
    if (id == 200) {
        auto peek = in;
        uint8_t action = 0;
        if (peek.read_u8(action) && action == vehicle_handling_instance::kAction) {
            vehicle_handling_instance::Message message;
            if (!vehicle_handling_instance::decode(in, message)) {
                SLOG("vehicle instance: rejected malformed state");
                return true;
            }
            Vehicle* vehicle = get(message.vehicle);
            if (vehicle && static_cast<uint32_t>(vehicle->info.model) != message.model) {
                SLOG("vehicle instance: rejected model mismatch vehicle=%u model=%u", message.vehicle, message.model);
                return true;
            }
            auto owner = g_instance_handling.replace(std::move(message));
            if (!owner) {
                SLOG("vehicle instance: rejected stale generation");
                return true;
            }
            if (vehicle) vehicle->instance_handling = owner;
            SLOG("vehicle instance: state vehicle=%u model=%u generation=%u overrides=%zu attached=%d",
                 owner->definition.vehicle, owner->definition.model, owner->definition.generation,
                 owner->definition.overrides.size(), vehicle != nullptr);
            return true;
        }
        if (action == vehicle_handling_instance::kRetireAction) {
            vehicle_handling_instance::Retirement retirement;
            if (vehicle_handling_instance::decode_retirement(in, retirement)) {
                g_instance_handling.erase(retirement.vehicle, retirement.generation);
                SLOG("vehicle instance: retired vehicle=%u generation=%u", retirement.vehicle, retirement.generation);
            } else SLOG("vehicle instance: rejected malformed retirement");
            return true;
        }
        vehicleprototype::on_rpc(in);
        return true;
    }
    bool ok = true;
    const auto change = [](int vehicle, uint32_t what) {
        Vehicle* v = get(vehicle);
        if (v) v->changes |= what;
        return v;
    };
    switch (id) {
    case VehicleAdd::kId: {
        VehicleAdd m;
        if (!(ok = m.read(in))) break;
        if (Vehicle* old = get(m.id)) remove(*old);
        Vehicle v;
        v.info = m;
        auto instance = g_instance_handling.current(m.id);
        if (instance && instance->definition.model == static_cast<uint32_t>(m.model)) v.instance_handling = instance;
        if (m.body_colour1 != 0xFFFFFFFF) v.info.colour1 = static_cast<uint8_t>(m.body_colour1);
        if (m.body_colour2 != 0xFFFFFFFF) v.info.colour2 = static_cast<uint8_t>(m.body_colour2);
        for (const uint8_t mod : m.mods)
            if (mod) queue_component(v, mod + 999, true);
        g_vehicles[m.id] = std::move(v);
        break;
    }
    case VehicleRemove::kId: {
        VehicleRemove m;
        if (!(ok = m.read(in))) break;
        if (Vehicle* v = get(m.id)) {
            if (v->instance_handling)
                g_instance_handling.suspend(m.id, v->instance_handling->definition.generation);
            remove(*v);
        }
        g_vehicles.erase(m.id);
        break;
    }
    case VehiclePos::kId: {
        VehiclePos m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kPosition)) {
                v->info.pos = m.pos;
                v->watch = {};
                v->led = false;
                v->loose.settles();
            }
        break;
    }
    case VehicleAngle::kId: {
        VehicleAngle m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kAngle)) v->info.angle = m.angle;
        break;
    }
    case VehicleHealth::kId: {
        VehicleHealth m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kHealth)) {
                // Also over a packet of its driver that waits for this frame: the server had that before it said so.
                v->info.health = v->sync.car_health = m.health;
                v->wreck.told(m.health, false, GetTickCount64());
            }
        break;
    }
    case VehicleParams::kId: {
        VehicleParams m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kParams)) v->params = m;
        break;
    }
    case VehiclePlate::kId: {
        VehiclePlate m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kPlate)) v->number = m.text;
        break;
    }
    case VehicleCollisions::kId: {
        VehicleCollisions m;
        if ((ok = m.read(in))) g_no_crashes = m.off;
        break;
    }
    case VehicleForPlayer::kId: {
        VehicleForPlayer m;
        if (!(ok = m.read(in))) break;
        if (Vehicle* v = change(m.id, kLock)) {
            v->params.doors = m.locked ? 1 : 0;
            v->params.objective = m.objective;
        }
        break;
    }
    case VehicleInterior::kId: {
        VehicleInterior m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kInterior)) v->info.interior = m.interior;
        break;
    }
    case VehicleDamage::kId: {
        VehicleDamage m;
        if ((ok = m.read(in))) {
            if (Vehicle* v = change(m.id, kDamage)) {
                v->info.panels = m.panels;
                v->info.doors = m.doors;
                if (v->info.lights != m.lights) v->lamps_at = GetTickCount64();
                v->info.lights = m.lights;
                v->info.tyres = m.tyres;
            }
        }
        break;
    }
    case VehicleTyres::kId: {
        VehicleTyres m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.id, kDamage)) v->info.tyres = m.tyres;
        break;
    }
    case VehicleTuning::kId: {
        VehicleTuning m;
        if (!(ok = m.read(in))) break;
        Vehicle* v = get(static_cast<int>(m.vehicle));
        if (!v) break;
        if (m.event == VehicleTuning::Paintjob) {
            v->info.paintjob = static_cast<uint8_t>(m.arg1 + 1);
            v->changes |= kPaintjob;
        } else if (m.event == VehicleTuning::Component) {
            queue_component(*v, static_cast<int>(m.arg1), true);
        } else if (m.event == VehicleTuning::Colours) {
            v->info.colour1 = static_cast<uint8_t>(m.arg1);
            v->info.colour2 = static_cast<uint8_t>(m.arg2);
            v->changes |= kColour;
        }
        break;
    }
    case VehicleComponentGone::kId: {
        VehicleComponentGone m;
        if ((ok = m.read(in)))
            if (Vehicle* v = get(m.id)) queue_component(*v, m.component, false);
        break;
    }
    case TrailerAttach::kId: {
        TrailerAttach m;
        if ((ok = m.read(in)))
            if (Vehicle* v = m.trailer != m.vehicle ? change(m.vehicle, kTrailer) : nullptr) v->trailer = m.trailer;
        break;
    }
    case TrailerDetach::kId: {
        TrailerDetach m;
        if ((ok = m.read(in)))
            if (Vehicle* v = change(m.vehicle, kTrailer)) v->trailer = -1;
        break;
    }
    case VehicleSpeed::kId: {
        VehicleSpeed m;
        if (!(ok = m.read(in))) break;
        Vehicle* v = change(id_of(ped::vehicle(ped::local())), kSpeed);
        if (!v) break;
        v->has_turn_speed = m.turn != 0;
        (m.turn ? v->turn_speed : v->speed) = {m.speed.x, m.speed.y, m.speed.z};
        break;
    }
    default:
        return false;
    }
    if (!ok) SLOG("vehicles: rpc %u does not parse", id);
    return true;
}

void driven(const net::CarSync& s, uint64_t received_us) {
    Vehicle* v = get(s.vehicle);
    if (!v) return;
    if (!v->driven) v->first = true;
    v->driven = true;
    v->led = false;
    v->fresh = true;
    v->sync = s;
    if (v->first) v->track = {};
    follow::add(v->track, {{s.x, s.y, s.z}, rot::normalized(rot::conjugate({s.qw, s.qx, s.qy, s.qz})), {s.vx, s.vy, s.vz}},
                static_cast<double>(received_us) / follow::kTickUs);
    v->sync_us = received_us;
    set_place(*v, v->track.last.position, v->track.last.rotation);
    v->watch = {};
    v->info.health = s.car_health;
}

void undriven(int id) {
    Vehicle* v = get(id);
    if (!v || !v->driven) return;
    v->driven = v->glider.on = false;
    v->loose.rolls_on();
}

void empty_at(const net::EmptySync& s, uint64_t received_us) {
    Vehicle* v = get(s.vehicle);
    if (!v || v->driven || v->ours) return;
    const uintptr_t c = car_of(*v);
    if (c && car::towed(c)) return;
    const adrift::State told = adrift::read(s);
    const Vec3 was = {v->info.pos.x, v->info.pos.y, v->info.pos.z};
    if (std::hypot(told.position.x - was.x, told.position.y - was.y, told.position.z - was.z) > 0.5f) v->watch = {};
    if (!v->led) v->track = {};
    v->led = v->fresh = true;
    follow::add(v->track, {told.position, told.rotation, told.speed}, static_cast<double>(received_us) / follow::kTickUs);
    v->sync_us = received_us;
    set_place(*v, told.position, told.rotation);
}

void trailer_at(int cab, const net::TrailerSync& s) {
    Vehicle *pulls = get(cab), *v = get(s.vehicle);
    if (!pulls || !v || pulls == v || v->driven || v->ours) return;
    if (pulls->trailer != s.vehicle) {
        pulls->trailer = s.vehicle;
        pulls->changes |= kTrailer;
    }
    v->led = false;
    v->towed = adrift::read(s);
    v->towed_fresh = true;
    v->watch = {};
    v->loose.rolls_on();
    set_place(*v, v->towed.position, v->towed.rotation);
}

bool gliding(uintptr_t vehicle) { return std::find(g_gliding.begin(), g_gliding.end(), vehicle) != g_gliding.end(); }

bool leaning(uintptr_t vehicle, float& angle) {
    const auto it = std::find_if(g_leaning.begin(), g_leaning.end(), [vehicle](const auto& l) { return l.first == vehicle; });
    if (it != g_leaning.end()) angle = it->second;
    return it != g_leaning.end();
}

void install() {
    vehicleprototype::install();
    car::install();
    carpaint::install();
    radarmap::install();
    gangzones::install();
    route::install();
    mapmark::install();
    hooks::attach("CAutomobile::PlaceOnRoadProperly", &mem::at<uint8_t>(off::kFnPlaceOnRoad), off::kSigPlaceOnRoad,
                  reinterpret_cast<void*>(&hk_place_on_road), reinterpret_cast<void**>(&o_place_on_road));
    hooks::attach("CVehicle::SpecialEntityPreCollisionStuff", &mem::at<uint8_t>(off::kFnVehiclePreCollision),
                  off::kSigVehiclePreCollision, reinterpret_cast<void*>(&hk_pre_collision),
                  reinterpret_cast<void**>(&o_pre_collision));
}

bool prepare_prototype_physics() {

    for (auto& [id, v] : g_vehicles) {
        if (!vehicleprototype::is_custom(v.info.model) || v.handle < 0) continue;
        const uintptr_t c = car_of(v);
        if (c && !vehicleprototype::ensure_suspension(c)) {
            SLOG("vehicles: vehicle %d, model %d: suspension is unavailable before physics", id, v.info.model);
            remove(v);
            v.impossible = true;
            return false;
        }
    }
    return true;
}

void update(bool in_world) {
    g_creating = false;
    delete_doomed();
    g_leaning.clear();
    if (!in_world) {
            g_gliding.clear();
        g_others.clear();
        for (auto& [id, v] : g_vehicles) remove(v);
        delete_doomed();
        for (int model = vehicleprototype::kFirstSlot; model < vehicleprototype::kFirstSlot + (vehicleprototype::kLastSlot - vehicleprototype::kFirstSlot + 1); ++model)
                vehicleprototype::release_if_unused(model);
        return;
    }
    {
        for (int model = vehicleprototype::kFirstSlot; model < vehicleprototype::kFirstSlot + (vehicleprototype::kLastSlot - vehicleprototype::kFirstSlot + 1); ++model) {
            if (std::none_of(g_vehicles.begin(), g_vehicles.end(), [model](const auto& item) {
                    return vehicleprototype::is_custom(item.second.info.model) &&
                           vehicleprototype::game_model(item.second.info.model) == model;
                })) vehicleprototype::release_if_unused(model);
        }
    }
    const uintptr_t me = ped::local();
    const uintptr_t mine = me ? ped::vehicle(me) : 0;
    const uintptr_t ours_pulls = mine && car::sitting(mine, 0) == me ? car::trailer(mine) : 0;
    const uint64_t now = net::now_us();
    g_gliding.clear();
    g_others.clear();
    bool created = false;  // one per frame, each takes a while
    for (auto& [id, v] : g_vehicles) {
        uintptr_t c = car_of(v);
        if (v.handle >= 0 && !c) {
            SLOG("vehicles: the game has removed vehicle %d", id);
            v.handle = -1;
            if (v.blip >= 0) g_doomed_blips.push_back(v.blip);
            v.blip = -1;
            v.blip_kind = kNoMarker;
        }
        if (wreck_goes(id, v, c, me)) continue;
        if (!c) {
            if (v.impossible || created || v.wreck.away()) continue;
            created = create(id, v);
            if (!(c = car_of(v))) continue;
        }
        if (v.changes) apply_changes(v, c);
        after_strobe(id, v, c);
        work_on_components(v, c, id);
        keep_engine(v, c, id);
        const bool ours = me && car::sitting(c, 0) == me;
        // Like in SA-MP only the driver's game knows what happens to a vehicle. Here the others are out of harm.
        const int proof = ours ? 0 : 1;
        if (v.proof != proof) {
            v.proof = proof;
            car::set_proof(c, proof != 0);
        }
        if (v.driven && !ours) follow_driver(id, v, c, now);
        else if (v.led && !ours) follow_teller(id, v, c, now);
        if (v.towed_fresh) follow_cab(v, c);
        if (ours && v.frozen) let_go(v, c);
        const bool pulled = ours_pulls && ours_pulls == c;
        if (ours || pulled) {
            set_place(v, car::position(c), car::rotation(c));  // the server hears it with every packet of ours
            v.led = false;
            v.loose.rolls_on();
        }
        v.ours = ours || pulled;
        if (ours && !(v.changes & kTrailer)) v.trailer = id_of(car::trailer(c));  // our own game knows best what hangs there
        v.trail.add({static_cast<double>(now) / kTickUs, car::position(c), car::rotation(c)});
        const Vec3 me_at = me ? ped::position(me) : Vec3{};
        mark(v, c, me ? &me_at : nullptr);
    }
    if (me) check_ground(ped::position(me));
    remove_strangers(me);
}

void tell(const std::vector<Vec3>& others, net::Session& server, bool heard) {
    const uintptr_t me = ped::local();
    if (!me) return;
    const Vec3 me_at = ped::position(me);
    const ULONGLONG now = GetTickCount64();
    const uintptr_t inside = ped::vehicle(me);
    int told = 0;
    for (auto& [id, v] : g_vehicles) {
        const uintptr_t c = car_of(v);
        if (!c || v.driven || v.ours) {
            v.stays = false;
            continue;
        }
        if (v.frozen) {
            v.loose.settles();
            // Ours is the word about it now: as in SA-MP it may roll, and the server hears of it.
            if (v.stays && heard && adrift::is_nearest(car::position(c), me_at, others)) v.stays = false;
            continue;
        }
        // samp.dll 0x6bc0: one with a driver, on a hook or with a trailer of its own is somebody else's matter.
        if (car::sitting(c, 0) || car::towed(c) || car::trailer(c) || car::wrecked(c)) continue;
        const adrift::State here = state_of(c);
        const Vec3 known = {v.info.pos.x, v.info.pos.y, v.info.pos.z};
        const bool floats = car::floats(c);
        const auto goes_back = [&v = v, now] {
            v.changes |= kPosition | kAngle;
            v.loose.settles();
            v.back_at = now;
        };
        if (v.stays && now - v.back_at > kOnSpringsMs && car::wheels_down(c) > 0) {
            hold(v, c);
            continue;
        }
        if (!v.loose.look(here, floats, now)) {
            if (std::exchange(v.telling, false))
                DLOG("vehicles: vehicle %d has come to rest at %.1f %.1f %.1f", id, here.position.x, here.position.y, here.position.z);
            if (v.loose.astray(here.position, known, floats)) {
                v.stays = v.loose.slides() && !floats;
                SLOG("vehicles: vehicle %d (model %u) went %.1f m in our game alone: back it goes to %.1f %.1f %.1f%s", id, v.info.model,
                     std::hypot(here.position.x - known.x, here.position.y - known.y), known.x, known.y, known.z,
                     v.stays ? ", and stays there" : "");
                goes_back();
            }
            continue;
        }
        const float x = here.position.x - me_at.x, y = here.position.y - me_at.y, z = here.position.z - me_at.z;
        if (!heard || x * x + y * y + z * z > adrift::kWithin * adrift::kWithin) {
            v.loose.unheard();
            continue;
        }
        if (now - v.told_at < adrift::kEveryMs || told >= kToldPerFrame) continue;
        // The first player inside tells; when nobody is, the nearest one. A passenger of another vehicle is not asked.
        int seat = 0;
        bool somebody = false;
        for (int k = 1, seats = car::passenger_seats(c); k <= seats && !seat && !somebody; ++k) {
            const uintptr_t who = car::sitting(c, k);
            if (who == me) seat = k;
            else somebody = who && online::player_of(who) >= 0;
        }
        if (somebody || (!seat && ((inside && car::sitting(inside, 0) != me) || !adrift::is_nearest(here.position, me_at, others)))) {
            v.loose.unheard();
            continue;
        }
        // One that falls through this game's ground goes back, see check_ground(); the server need not know.
        float floor = 0;
        if (!floats && !footing::floor_under(here.position, kDeep, floor, c)) continue;
        const float off = std::hypot(here.position.x - known.x, here.position.y - known.y, here.position.z - known.z);
        if (off > adrift::kFarthestJump) {  // it rolled while nobody could tell: for all the others it is still there
            SLOG("vehicles: vehicle %d (model %u) has rolled %.0f m and the server does not know: back it goes", id, v.info.model, off);
            goes_back();
            continue;
        }
        const bool goes_on = now - v.told_at < 1000;
        if (!std::exchange(v.telling, true))
            DLOG("vehicles: vehicle %d (model %u) moves with nobody at the wheel, seat %d is ours: the server hears of it", id,
                 v.info.model, seat);
        adrift::State say = here;
        if (seat && goes_on) say.speed = adrift::coasting(here.speed, v.told_speed);
        net::EmptySync s;
        s.vehicle = static_cast<uint16_t>(id);
        s.seat = static_cast<uint8_t>(seat);
        s.health = car::health(c);
        adrift::write(say, s);
        server.send_empty(s);
        v.told_at = now;
        v.told_speed = say.speed;
        v.led = false;
        set_place(v, here.position, here.rotation);
        ++told;
    }
}

uintptr_t find(int id) {
    const Vehicle* v = get(id);
    return v ? car_of(*v) : 0;
}

bool known(int id) { return get(id) != nullptr; }

void counts(int& in_world, int& models) {
    bool used[212] = {};
    in_world = models = 0;
    for (const auto& [id, v] : g_vehicles) {
        if (v.handle < 0) continue;
        ++in_world;
        const int m = static_cast<int>(v.info.model) - 400;
        if (m >= 0 && m < 212 && !used[m]) {
            used[m] = true;
            ++models;
        }
    }
}

int engine_wish(uintptr_t vehicle) {
    const int32_t handle = vehicle ? car::handle_of(vehicle) : -1;
    const int32_t slot = handle >> 8;
    if (handle < 0 || slot >= kWishSlots || g_wishes[slot].handle != handle) return -1;
    return g_wishes[slot].engine;
}

int id_of(uintptr_t vehicle) {
    const int32_t handle = vehicle ? car::handle_of(vehicle) : -1;
    if (handle < 0) return -1;
    for (const auto& [id, v] : g_vehicles) {
        if (v.handle == handle) return id;
    }
    return -1;
}

bool place(int id, Vec3& where) {
    const uintptr_t c = find(id);
    if (c) where = car::position(c);
    return c != 0;
}

bool point(int id, const Vec3& offset, Vec3& where) {
    const uintptr_t c = find(id);
    if (c) where = car::point(c, offset);
    return c != 0;
}

int with_seat_at(const Vec3& where, int& seat) {
    for (const auto& [id, v] : g_vehicles) {
        // The place the server knows counts: here it may have settled on its wheels since.
        const Vec3 d = {where.x - v.info.pos.x, where.y - v.info.pos.y, where.z - v.info.pos.z};
        if (std::fabs(d.x) > kSeatFromMiddle || std::fabs(d.y) > kSeatFromMiddle || std::fabs(d.z) > kSeatFromMiddle) continue;
        const uintptr_t c = car_of(v);
        if (!c || v.led || car::wrecked(c)) continue;
        const Vec3 middle = car::position(c);
        seat = seats::guess(c, car::offset(c, {middle.x + d.x, middle.y + d.y, middle.z + d.z}));
        if (seat >= 0) return id;
    }
    return -1;
}

uintptr_t to_ride(const Vec3& from) {
    uintptr_t best = 0;
    float least = 0;
    for (const auto& [id, v] : g_vehicles) {
        const uintptr_t c = car_of(v);
        if (!c || car::wrecked(c)) continue;
        const Vec3 p = car::position(c);
        const float middle = std::hypot(p.x - from.x, p.y - from.y, p.z - from.z);
        if (middle > kLongest) continue;
        const bool lets_in = !car::locked(c) && riders::free_passenger_seat(c) >= 0;
        const float rank = seats::rank(middle, car::distance(c, from), lets_in);
        if (rank < 0 || (best && rank >= least)) continue;
        least = rank;
        best = c;
    }
    return best;
}

float told_speed(uintptr_t vehicle) {
    const Vehicle* v = get(id_of(vehicle));
    if (!v || !v->driven) return -1.0f;
    return std::sqrt(v->sync.vx * v->sync.vx + v->sync.vy * v->sync.vy + v->sync.vz * v->sync.vz);
}

bool lost(int id) {
    const uintptr_t c = find(id), me = ped::local();
    if (!c) return false;
    if (burnt(c)) return true;
    if (!me || car::kind(c) == car::Kind::Boat || !car::under_water(c)) return false;
    const Vec3 p = car::position(c), at = ped::position(me);
    const float x = p.x - at.x, y = p.y - at.y, z = p.z - at.z;
    return x * x + y * y + z * z < kSinksNear * kSinksNear;
}

bool pass_each_other() { return g_no_crashes; }

bool was(int id, double ticks, aboard::Pose& then) {
    const Vehicle* v = get(id);
    if (!v || !car_of(*v) || !v->trail.count()) return false;
    then = v->trail.before(static_cast<float>(std::max(v->trail[0].time - ticks, 0.0)));
    return true;
}

bool carries(int id) {
    const Vehicle* v = get(id);
    if (!v || !car_of(*v) || !v->trail.count()) return false;
    if (v->driven || v->ours) return aboard::carries(v->trail);
    const Vec3 speed = v->trail.speed(0);
    return std::hypot(speed.x, speed.y, speed.z) > kRollsAlone;
}

namespace {

// How high the vehicle is at that place, looked at from above; all from its middle.
bool roof_at(uintptr_t c, float right, float front, const aboard::Size& size, float& up) {
    // bool CWorld::ProcessLineOfSight(a, b, CColPoint& hit, CEntity*& what, buildings, vehicles, ...), see footing.cpp
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, float*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool, bool,
                                 uintptr_t);
    alignas(16) float hit[32] = {};
    uintptr_t what = 0;
    const Vec3 from = car::point(c, {right, front, size.high.z + 0.5f}), to = car::point(c, {right, front, size.low.z});
    if (!mem::fn<Fn>(off::kFnProcessLineOfSight)(&from, &to, hit, &what, false, true, false, false, false, false, false, false, 0) ||
        what != c)
        return false;
    up = car::offset(c, {hit[0], hit[1], hit[2]}).z;
    return true;
}

}  // namespace

void boarded(aboard::Stand& s, const aboard::Packet& p, bool driverless) {
    static std::vector<aboard::Carrier> near_it;
    near_it.clear();
    for (const auto& [id, v] : g_vehicles) {
        const uintptr_t c = car_of(v);
        if (driverless && (v.driven || (c && car::sitting(c, 0)))) continue;
        const float* const box = c && v.trail.count() ? mem::fn<const float*(__fastcall*)(uintptr_t)>(off::kFnEntityBox)(c) : nullptr;
        if (!box) continue;
        const aboard::Size size = {{box[0], box[1], box[2]}, {box[3], box[4], box[5]}};
        const Vec3 at = v.trail[0].position, speed = v.trail.speed(0);
        const float reach = std::max(std::hypot(size.low.x, size.low.y), std::hypot(size.high.x, size.high.y)) + 3 +
                            kReaches * std::hypot(speed.x, speed.y);
        if (std::hypot(at.x - p.place.x, at.y - p.place.y) > reach) continue;
        near_it.push_back({id, &v.trail, size, [c, size](float right, float front, float& up) {
                               return roof_at(c, right, front, size, up);
                           }});
    }
    aboard::tell(s, near_it, p);
}

std::vector<Nearby> around(const Vec3& from, float within) {
    std::vector<Nearby> out;
    for (const auto& [id, v] : g_vehicles) {
        const uintptr_t car = v.handle >= 0 ? car::from_handle(v.handle) : 0;
        if (!car) continue;
        const Vec3 p = car::position(car);
        const float dx = p.x - from.x, dy = p.y - from.y, dz = p.z - from.z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > within) continue;
        Nearby n;
        n.id = id;
        n.model = v.info.model;
        n.kind = static_cast<int>(car::kind(car));
        n.seats = car::passenger_seats(car);
        n.trailer = v.trailer;
        n.colour1 = v.info.colour1;
        n.colour2 = v.info.colour2;
        n.health = car::health(car);
        n.distance = d;
        n.position = p;
        n.spawn = {v.info.pos.x, v.info.pos.y, v.info.pos.z};
        out.push_back(n);
    }
    return out;
}

bool colours(int id, int& colour1, int& colour2) {
    const auto it = g_vehicles.find(id);
    if (it == g_vehicles.end()) return false;
    colour1 = it->second.info.colour1;
    colour2 = it->second.info.colour2;
    return true;
}

}  // namespace sampde::vehicles
