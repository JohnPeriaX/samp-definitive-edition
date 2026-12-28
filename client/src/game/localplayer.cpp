#include "game/localplayer.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "game/acting.h"
#include "game/actors.h"
#include "game/adrift.h"
#include "game/car.h"
#include "game/carriage.h"
#include "game/damage.h"
#include "game/driveby.h"
#include "game/footing.h"
#include "game/heads.h"
#include "game/memory.h"
#include "game/mounted.h"
#include "game/native.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/orders.h"
#include "game/ped.h"
#include "game/remote.h"
#include "game/riders.h"
#include "game/seats.h"
#include "game/shots.h"
#include "game/surfing.h"
#include "game/vehicleprototype.h"
#include "game/vehicles.h"
#include "game/wreck.h"
#include "debuglog.h"
#include "input.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::localplayer {
namespace {

constexpr ULONGLONG kWaitForVehicleMs = 10000;  // the server may put us into one that is still loading
constexpr ULONGLONG kExitKeyMs = 60;            // the game lets only drivers out by itself
constexpr ULONGLONG kDamageEveryMs = 500;
constexpr float kOverFeet = 1.0f, kOverHead = 1.0f;  // metres from a ped's middle to its feet, and to a little above it
constexpr uint16_t kActionKey = 0x1, kKeyHorn = 0x2, kKeyEnterExit = 0x10;

struct Order {  // PutPlayerInVehicle
    int vehicle = -1;
    int seat = 0;
    ULONGLONG until = 0;
};

Order g_put;
bool g_leave = false;
uintptr_t g_into = 0, g_out_of = 0;  // the vehicles of the tasks that run
uintptr_t g_put_in = 0;              // the one the server has put us into
uintptr_t g_trusted = 0;             // the one we sit in, as far as the server may hear of it
uintptr_t g_stopped = 0;             // the locked one we were kept from getting on
bool g_passenger_key = false;
ULONGLONG g_exit_key_at = 0;
bool g_exit_key = false;
bool g_lean_key = false;
vehicles::LastDriven g_driven;
int g_damage_of = -1;                // the vehicle g_damage belongs to
car::Damage g_damage;
ULONGLONG g_damage_at = 0;

constexpr ULONGLONG kStatsEveryMs = 1000;    // like SA-MP
constexpr ULONGLONG kWeaponsEveryMs = 100;
constexpr ULONGLONG kDiesWithinMs = 2000;    // without health, until the game takes care of it
constexpr int kNobody = 0xFFFF;
// Weapon ids of SA-MP's death reasons.
constexpr int kCamera = 43, kHeliBlades = 50, kExplosion = 51, kUnknown = 255;

net::SpawnInfo g_spawn_info;
bool g_have_spawn_info = false;
bool g_dead = false;
bool g_restart_known = false;  // the game knows where to put us back
ULONGLONG g_died_at = 0;       // 0: the game has been told to let us die
ULONGLONG g_stats_at = 0, g_weapons_at = 0;
net::Session::WeaponSlot g_weapons_sent[off::kWeaponSlots];
bool g_weapons_known = false;
int g_aimed_player = kNobody, g_aimed_actor = kNobody, g_weapon_in_hand = 0;  // as told the server
int g_interior = 0;  // the one the server knows of: 0 until we tell it, as in SA-MP

void carry_out_orders(uintptr_t me) {
    if (g_leave) {
        if (const uintptr_t c = ped::vehicle(me)) riders::leave(me, c);
        g_leave = false;
    }
    if (g_put.vehicle < 0) return;
    const uintptr_t c = vehicles::find(g_put.vehicle);
    if (!c) {
        if (GetTickCount64() > g_put.until) {
            SLOG("localplayer: vehicle %d never came", g_put.vehicle);
            g_put.vehicle = -1;
        }
        return;
    }
    if (car::seat_of(c, me) != g_put.seat) {
        if (ped::vehicle(me)) {
            driveby::sit_back(me);
            car::take_out(me, riders::beside(c, g_put.seat));
        }
        const uintptr_t other = car::sitting(c, g_put.seat);
        if (other && other != me) car::take_out(other, riders::beside(c, g_put.seat));
        if (!car::put(me, c, g_put.seat)) SLOG("localplayer: no seat %d in vehicle %d", g_put.seat, g_put.vehicle);
    }
    g_put_in = g_trusted = c;  // locked or not
    g_put.vehicle = -1;
}

bool has_doors(uintptr_t c) {
    const car::Kind k = car::kind(c);
    return k != car::Kind::Bike && k != car::Kind::Bmx && k != car::Kind::Quad && k != car::Kind::Boat;
}

// Whether the server would see us get behind the wheel of a car it has locked for us. SA-MP's anticheats kick for that
// (an anticheat's "teleport into a vehicle"). One we sat in before it was locked, or the server put us into, is ours.
bool refused(uintptr_t me, uintptr_t c) {
    return c && c != g_trusted && c != g_put_in && car::locked(c) && car::seat_of(c, me) == 0;
}

// The doors of a locked car do not open for the game's ped, but a bike has none, and a door that is gone or open lets
// it in. So a rider is kept off a locked bike, and one who gets behind the wheel of a locked car all the same is taken
// out again before the server hears of it.
void keep_out_of_locked(uintptr_t me) {
    const uintptr_t into = ped::task_vehicle(me, off::kTaskEnterAsDriver);
    const acting::Doing doing = orders::doing();
    if (into && (doing.cuffed || doing.carrying) && !ped::vehicle(me)) {  // not with these hands (samp.dll 0x9e9d0)
        native::Command(0x0687).i(ped::handle_of(me)).run();              // clear_char_tasks
        return;
    }
    if (into && into != g_put_in && car::locked(into) && !has_doors(into) && !ped::vehicle(me)) {
        if (into != g_stopped) SLOG("localplayer: vehicle %d is locked for us: not getting on", vehicles::id_of(into));
        g_stopped = into;
        native::Command(0x0687).i(ped::handle_of(me)).run();  // clear_char_tasks
    }
    const uintptr_t c = ped::vehicle(me);
    if (c == g_trusted) return;
    if (refused(me, c)) {
        SLOG("localplayer: vehicle %d is locked for us: out again", vehicles::id_of(c));
        car::take_out(me, riders::beside(c, 0));
        return;
    }
    if (c) SLOG("localplayer: in vehicle %d, seat %d", vehicles::id_of(c), car::seat_of(c, me));
    g_trusted = c;
    if (!c) g_put_in = 0;
}

// The server hears about getting in and out when it begins.
void watch_tasks(uintptr_t me, net::Session& server) {
    uintptr_t into = ped::task_vehicle(me, off::kTaskEnterAsDriver);
    const bool passenger = into == 0;
    if (passenger) into = ped::task_vehicle(me, off::kTaskEnterAsPassenger);
    if (into != g_into) {
        g_into = into;
        const int id = vehicles::id_of(into);
        if (id >= 0 && ped::vehicle(me) != into) {
            const ped::Vec3 a = ped::position(me), b = car::position(into);
            const float d = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
            SLOG("localplayer: getting into vehicle %d as %s, %.1f m away%s", id, passenger ? "passenger" : "driver", d,
                 car::locked(into) ? ", locked" : "");
            if (!passenger) server.send_enter_vehicle(id, false);  // the passenger's key has told it already
        }
    }
    const uintptr_t out_of = ped::task_vehicle(me, off::kTaskLeaveVehicle);
    if (out_of != g_out_of) {
        g_out_of = out_of;
        const int id = vehicles::id_of(out_of);
        if (id >= 0) server.send_exit_vehicle(id);
        if (id >= 0) g_driven.lets_go();
    }
}

// As in SA-MP only the last one who drove a vehicle tells the server that it is lost, the driver when he is dead or out.
void report_lost(uintptr_t me, net::Session& server) {
    const uintptr_t c = ped::vehicle(me);
    g_driven.drives(c && car::sitting(c, 0) == me ? vehicles::id_of(c) : -1);
    const int id = g_driven.last();
    if (id < 0 || !vehicles::lost(id)) return;
    SLOG("localplayer: vehicle %d, which we drove, is lost", id);
    server.send_vehicle_death(id);
    g_driven.told();
}

// As samp.dll does it (0x6d90, 0xa6cd0), but for which vehicle is meant (seats::rank); the rest is the game's: it takes
// the free passenger's door nearest to the player, tries a locked one in vain, and puts the player into the seat when all
// that takes more than three seconds. Another press begins anew. The server hears of every press.
void passenger_key(uintptr_t me, net::Session& server) {
    const bool down = input::down('G');
    const bool pressed = down && !g_passenger_key;
    g_passenger_key = down;
    if (!pressed || ped::vehicle(me)) return;
    const uintptr_t c = vehicles::to_ride(ped::position(me));
    const int id = c ? vehicles::id_of(c) : -1;
    DLOG("localplayer: passenger's key: vehicle %d%s%s%s", id, c && car::locked(c) ? ", locked" : "",
         c && riders::free_passenger_seat(c) < 0 ? ", no seat free" : "", g_into ? ", getting in already" : "");
    if (id < 0) return;
    riders::enter(me, c, riders::kNearestSeat);
    server.send_enter_vehicle(id, true);
}

// SA lets go of a ledge on the key that gets out of vehicles (CTaskSimpleClimb::ProcessPed 0x680DC0: GetExitVehicle,
// then MakeAbortable), and SA-MP with it; this game keeps hanging. If it still hangs a moment after the key, its
// tasks go and it falls.
constexpr int kTaskClimb = 254;  // TASK_SIMPLE_CLIMB
constexpr ULONGLONG kLetGoMs = 150;
ULONGLONG g_let_go_at = 0;

void let_go(uintptr_t me, bool pressed, ULONGLONG now) {
    if (pressed && !ped::in_vehicle(me) && ped::task_running(me, kTaskClimb)) g_let_go_at = now;
    if (!g_let_go_at || now - g_let_go_at < kLetGoMs) return;
    g_let_go_at = 0;
    if (!ped::task_running(me, kTaskClimb)) return;  // the game did it
    const int32_t handle = ped::handle_of(me);
    if (handle < 0) return;
    native::Command(0x0792).i(handle).run();  // clear_char_tasks_immediately
    DLOG("localplayer: let go of a ledge on the enter/exit key");
}

void exit_key(uintptr_t me) {
    const remote::LocalInput input = remote::local_input();
    const bool down = !input.off && (input.keys & kKeyEnterExit) != 0;
    const ULONGLONG now = GetTickCount64();
    let_go(me, down && !g_exit_key, now);
    const uintptr_t c = ped::vehicle(me);
    if (down && !g_exit_key) {
        g_exit_key_at = now;
        DLOG("localplayer: enter/exit key: %s %d, seat %d%s%s", c ? "in vehicle" : "on foot", vehicles::id_of(c),
             car::seat_of(c, me), g_into ? ", getting in" : "", g_out_of ? ", getting out" : "");
    }
    g_exit_key = down;
    if (!g_exit_key_at || now - g_exit_key_at < kExitKeyMs) return;
    g_exit_key_at = 0;
    if (c && car::seat_of(c, me) > 0 && !g_out_of && !g_into) riders::leave(me, c);
}

// A passenger leans out of the window on the horn's key and shoots from there with what it has in its hand (samp.dll
// 0x77b5). It sits back when that is empty, and here also on the same key again: in SA-MP it stays out there.
void lean_key(uintptr_t me) {
    const uintptr_t c = ped::vehicle(me);
    const remote::LocalInput in = remote::local_input();
    const bool down = c && !in.off && ((in.keys & kKeyHorn) || input::down('H'));
    const bool pressed = down && !g_lean_key;
    g_lean_key = down;
    if (!c || g_into || g_out_of) return;
    if (driveby::leans(me)) {
        if (pressed || !driveby::can(me)) driveby::sit_back(me);
    } else if (pressed && car::sitting(c, 0) != me) {
        const bool out = driveby::lean_out(me);
        if (!out) DLOG("localplayer: no leaning out of vehicle %d, seat %d, with weapon %d", vehicles::id_of(c), car::seat_of(c, me), ped::weapon(me));
    }
}

void report_damage(uintptr_t me, net::Session& server) {
    const uintptr_t c = ped::vehicle(me);
    const int id = c && car::sitting(c, 0) == me ? vehicles::id_of(c) : -1;
    const ULONGLONG now = GetTickCount64();
    if (id < 0) {
        g_damage_of = -1;
        return;
    }
    if (id != g_damage_of) {  // what it had before we got in is no news
        g_damage_of = id;
        g_damage = car::damage(c);
        return;
    }
    if (now - g_damage_at < kDamageEveryMs) return;
    g_damage_at = now;
    const car::Damage d = car::damage(c);
    if (d == g_damage) return;
    g_damage = d;
    server.send_vehicle_damage(id, d.panels, d.doors, d.lights, d.tyres);
    DLOG("localplayer: vehicle %d now has panels %08X doors %08X lights %02X tyres %02X", id, d.panels, d.doors, d.lights, d.tyres);
}

float g_life = -1.0f;  // health + armour after the last frame, -1 = not known
bool g_life_set = false;

// What the local player fired, took and dealt since the last frame. The bullets go first: a server looks for the one
// behind each hit. A loss without a hit is not told to the server, only to the log: something of the story may still
// take health.
void report_hits(uintptr_t me, net::Session& server) {
    static std::vector<net::BulletSync> bullets;
    shots::take(bullets);
    if (!g_dead)
        for (const net::BulletSync& b : bullets) server.send_shot(b);
    static std::vector<damage::Report> reports;
    damage::take(reports);
    bool hurt = false;
    for (const damage::Report& r : reports) {
        using Kind = damage::Report::Kind;
        if (r.kind == Kind::Taken) {
            if (g_dead) continue;
            hurt = true;
        }
        if (r.kind == Kind::ToActor) server.send_damage_to_actor(r.other, r.amount, r.weapon, r.part);
        else server.send_damage(r.kind == Kind::Taken, r.other, r.amount, r.weapon, r.part);
        DLOG("localplayer: %s %d: %.1f by weapon %d in part %d",
             r.kind == Kind::Taken ? "hurt by" : r.kind == Kind::Given ? "hit player" : "hit actor", r.other, r.amount,
             r.weapon, r.part);
    }
    if (g_dead) return;
    const float life = ped::health(me) + ped::armour(me);
    if (!hurt && g_life >= 0.0f && !g_life_set && life < g_life - 0.01f)
        SLOG("localplayer: %.1f of the health went without a hit", g_life - life);
    g_life = life;
    g_life_set = false;
}

// After a spawn or a long move the world around may not be loaded: the game lets the player fall through it, and
// through the server's objects that are not made yet. SA has its ped wait in the air for it; so do we, for a while.
constexpr ULONGLONG kHoldAtMostMs = 15000;
constexpr float kObjectsAround = 40.0f;
ped::Vec3 g_hold_at{};
ULONGLONG g_hold_since = 0;
bool g_holding = false;
bool g_gave_up = false;  // where it waited in vain it does not wait again, until the player is far from there
ped::Vec3 g_gave_up_at{};
bool g_look_under = false;  // the server has just put the player here,
bool g_on_ground = false;   // and wants it on the ground, however high that is
ULONGLONG g_put_since = 0;
constexpr ULONGLONG kSettlesMs = 5000;

// This game's ground is not SA's everywhere. A ped comes up on a floor that is below its middle; where it is higher than
// that at the place the server gave, the player is put on it instead of falling through the world.
void out_of_the_ground(uintptr_t me) {
    if (!g_look_under) return;
    g_look_under = false;
    ped::Vec3 p = ped::position(me);
    if (g_on_ground) {
        g_on_ground = false;
        native::Command ground(0x02CE);  // get_ground_z_for_3d_coord
        ground.f(p.x).f(p.y).f(std::max(p.z, 1000.0f)).out().run();
        const float z = ground.out_float();
        SLOG("localplayer: the ground at %.1f %.1f is at %.1f", p.x, p.y, z);
        if (z <= -100.0f || z == 0.0f) return;
        p.z = z + kOverFeet;
        ped::teleport(me, p);
        return;
    }
    float floor = 0;
    if (!footing::floor_under({p.x, p.y, p.z + kOverHead}, kOverHead, floor)) return;
    SLOG("localplayer: the ground at %.1f %.1f %.1f is %.2f m higher here: the player stands on it", p.x, p.y, p.z,
         floor + kOverFeet - p.z);
    p.z = floor + kOverFeet;
    ped::teleport(me, p);
}

void hold_until_ground(uintptr_t me) {
    const ped::Vec3 p = ped::position(me);
    if (ped::vehicle(me) || surfing::on()) {
        g_holding = false;
        return;
    }
    // The server's objects may be what the player is to stand on where it has just been put. Who walks on is not stopped
    // for those that come later.
    const ULONGLONG now = GetTickCount64();
    const bool may_fall = g_look_under || (now - g_put_since < kSettlesMs && !ped::standing(me));
    const bool ready = car::ground_loaded(me) && !(may_fall && objects::waiting_near(p, kObjectsAround));
    if (g_gave_up) {
        const float dx = p.x - g_gave_up_at.x, dy = p.y - g_gave_up_at.y;
        if (dx * dx + dy * dy < 100.0f * 100.0f) return;
        g_gave_up = false;
    }
    if (!g_holding) {
        if (ready) {
            out_of_the_ground(me);
            return;
        }
        g_holding = true;
        g_hold_at = p;
        g_hold_since = now;
        SLOG("localplayer: the world at %.1f %.1f %.1f is not loaded yet: the player waits", p.x, p.y, p.z);
    } else {
        // Held here, the ped only moves if something put it elsewhere: the server's SetPlayerPos, which comes a frame
        // after its SetPlayerInterior. It waits there then; put back at the old place, the server's position was lost
        // and an anticheat kicked for a teleport ("on foot", code 102).
        const float dx = p.x - g_hold_at.x, dy = p.y - g_hold_at.y, dz = p.z - g_hold_at.z;
        if (dx * dx + dy * dy + dz * dz > 2.0f * 2.0f) {
            SLOG("localplayer: put at %.1f %.1f %.1f while waiting: it waits there", p.x, p.y, p.z);
            g_hold_at = p;
            g_hold_since = now;
        }
    }
    if (ready || now - g_hold_since > kHoldAtMostMs) {
        g_holding = false;
        g_gave_up = !ready;
        g_gave_up_at = p;
        SLOG("localplayer: %s after %llu ms", ready ? "the world is there" : "waited long enough",
             static_cast<unsigned long long>(now - g_hold_since));
        if (ready) out_of_the_ground(me);
        return;
    }
    ped::set_position(me, g_hold_at);
    ped::set_speed(me, {0.0f, 0.0f, 0.0f});
}

uint8_t player_state() { return mem::at<uint8_t>(off::kPlayers + off::kPlayerInfoState); }

// SA-MP's way to find what killed us and who: a weapon of another player's ped, or the vehicle it drove.
void death_reason(uintptr_t me, int& reason, int& killer) {
    const int weapon = ped::last_damage_weapon(me);
    const int who = online::player_of(ped::last_damage_by(me));
    killer = who >= 0 ? who : kNobody;
    if (weapon < 0) reason = kUnknown;
    else if (who >= 0) reason = weapon;
    else if (weapon < kCamera || weapon == kHeliBlades) reason = kUnknown;  // a weapon, but nobody's
    else reason = weapon;  // drowned, fell, burnt, blown up, run over
    if (weapon == kExplosion && who < 0) reason = kExplosion;
}

// Dying: the server hears it once, and the game puts us back at our spawn instead of a hospital. Once it has,
// the session spawns us like SA-MP does (or goes back to the class selection). Who spawns while still lying there
// is thrown out: the server takes the way from the body to the spawn for a teleport.
void watch_death(uintptr_t me, net::Session& server) {
    const bool dying = ped::health(me) <= 0.0f || ped::dying(me) || player_state() == 1;
    if (!g_dead) {
        if (!dying) return;
        g_dead = true;
        g_driven.lets_go();
        g_restart_known = false;
        g_died_at = GetTickCount64();
        int reason = kUnknown, killer = kNobody;
        death_reason(me, reason, killer);
        server.send_death(reason, killer);
        SLOG("localplayer: died, reason %d, killer %d", reason, killer);
        mem::at<uint8_t>(off::kPaysForDeath) = 0;  // money and weapons are the server's business
    }
    if (g_have_spawn_info && !g_restart_known) {
        g_restart_known = true;
        const net::SpawnInfo& s = g_spawn_info;
        native::Command(0x016E).f(s.x).f(s.y).f(s.z).f(s.rot).run();  // override_next_restart
    }
    if (dying || player_state() != 0) {
        if (g_died_at && GetTickCount64() - g_died_at > kDiesWithinMs) {
            g_died_at = 0;
            if (!ped::dying(me) && player_state() == 0) {
                SLOG("localplayer: no health, but the game lets us stand: dying its way");
                native::Command(0x0223).i(ped::handle_of(me)).i(0).run();  // set_char_health
            }
        }
        return;
    }
    g_dead = false;
    SLOG("localplayer: the game has put us back");
    server.respawn();
}

int32_t money() { return mem::at<int32_t>(off::kPlayers + off::kPlayerInfoMoney); }

void report_stats(uintptr_t me, net::Session& server) {
    const ULONGLONG now = GetTickCount64();
    if (now - g_stats_at >= kStatsEveryMs) {
        g_stats_at = now;
        server.send_stats(money(), orders::drunk_level());
    }
    // Whom we aim at (GetPlayerTargetPlayer, GetPlayerTargetActor) and what we carry: SA-MP looks ten times a second,
    // and at once when it is another target or another weapon in hand.
    const uintptr_t target = ped::aims_at(me);
    const int player = target ? online::player_of(target) : -1, actor = target ? actors::id_of(target) : -1;
    const int aimed_player = player >= 0 ? player : kNobody, aimed_actor = actor >= 0 ? actor : kNobody;
    const int in_hand = ped::weapon(me);
    const bool retarget = aimed_player != g_aimed_player || aimed_actor != g_aimed_actor;
    if (now - g_weapons_at < kWeaponsEveryMs && !retarget && in_hand == g_weapon_in_hand) return;
    g_weapons_at = now;
    g_weapon_in_hand = in_hand;
    net::Session::WeaponSlot slots[off::kWeaponSlots];
    uint32_t changed = 0;
    for (int i = 0; i < off::kWeaponSlots; ++i) {
        const ped::Weapon w = ped::weapon_in_slot(me, i);
        slots[i].weapon = static_cast<uint8_t>(std::clamp(w.type, 0, 255));
        slots[i].ammo = static_cast<uint16_t>(std::clamp(w.ammo, 0, 65535));
        if (!g_weapons_known || slots[i].weapon != g_weapons_sent[i].weapon || slots[i].ammo != g_weapons_sent[i].ammo)
            changed |= 1u << i;
    }
    if (!changed && !retarget) return;
    std::copy(std::begin(slots), std::end(slots), std::begin(g_weapons_sent));
    g_weapons_known = true;
    g_aimed_player = aimed_player;
    g_aimed_actor = aimed_actor;
    server.send_weapons(slots, changed, aimed_player, aimed_actor);
}

// The interior drawn changed: the player went through an entrance, or the server moved it. The server wants to hear
// of its own orders too: one that never does sends them again every second and takes us for a cheater.
void report_interior(net::Session& server) {
    const int area = mem::at<int32_t>(off::kCurrentArea);
    if (area == g_interior) return;
    SLOG("localplayer: in interior %d now, was %d", area, g_interior);
    g_interior = area;
    server.send_interior(area);
}

}  // namespace

void set_spawn_info(const net::SpawnInfo& s) {
    g_spawn_info = s;
    g_have_spawn_info = true;
    g_restart_known = false;
}

bool dead() { return g_dead; }

void life_set_by_server() { g_life_set = true; }

void reset() {
    g_put = Order();
    g_leave = false;
    g_into = g_out_of = 0;
    g_put_in = g_trusted = g_stopped = 0;
    g_driven = {};
    g_damage_of = -1;
    g_have_spawn_info = g_dead = g_weapons_known = false;
    g_aimed_player = g_aimed_actor = kNobody;
    g_interior = 0;
}

bool on_rpc(uint8_t id, net::BitStream in) {
    if (id == net::msg::PutInVehicle::kId) {
        net::msg::PutInVehicle m;
        if (m.read(in)) g_put = {m.vehicle, m.seat, GetTickCount64() + kWaitForVehicleMs};
        return true;
    }
    if (id == net::msg::kLeaveVehicle) {
        g_leave = true;
        g_put = Order();
        return true;
    }
    return false;
}

void stay_out() {
    g_put = Order();
    g_leave = false;
}

void put_at(const ped::Vec3& at) {
    const uintptr_t me = ped::local();
    if (!me) return;
    surfing::let_go();
    if (ped::vehicle(me)) {
        driveby::sit_back(me);
        car::take_out(me, at);
    } else {
        ped::teleport(me, at);
    }
    g_hold_at = at;  // if it waits for the world to load, then there
    g_hold_since = g_put_since = GetTickCount64();
    g_look_under = true;
    g_on_ground = false;
    DLOG("localplayer: put at %.2f %.2f %.2f", at.x, at.y, at.z);
}

// SA-MP asks for the ground at once: where nothing is loaded it finds none and puts the player under the map.
void put_on_ground(const ped::Vec3& at) {
    put_at({at.x, at.y, at.z + kOverFeet});
    g_on_ground = true;
}

void spawning(const net::SpawnInfo& s) {
    surfing::let_go();
    g_put_in = g_trusted = 0;
    g_put_since = GetTickCount64();
    g_look_under = true;
    const uintptr_t me = ped::local();
    const uintptr_t c = me ? ped::vehicle(me) : 0;
    if (!c) return;
    car::take_out(me, {s.x, s.y, s.z});
    SLOG("localplayer: out of vehicle %d for the spawn%s", vehicles::id_of(c), ped::vehicle(me) ? ", but still in it" : "");
}

// The head goes along with the camera.
void look_ahead(uintptr_t me) {
    static uint32_t told_at = 0;
    const uintptr_t cam = std::min<uint8_t>(mem::at<uint8_t>(off::kCameraActiveCam), 2) * off::kCamSize;
    heads::look(me, mem::at<ped::Vec3>(off::kCamFront + cam), heads::kOwnMs, acting::action_of(orders::doing()), told_at);
}

void update(bool in_world, net::Session& server) {
    const uintptr_t me = ped::local();
    if (!in_world || !me) {
        std::vector<damage::Report> nobodys;
        damage::take(nobodys);
        std::vector<net::BulletSync> bullets;
        shots::take(bullets);
        g_into = g_out_of = 0;
        g_life = -1.0f;
        g_holding = false;
        return;
    }
    report_hits(me, server);
    watch_death(me, server);
    report_lost(me, server);
    if (g_dead) {
        g_life = -1.0f;
        return;
    }
    hold_until_ground(me);
    report_stats(me, server);
    report_interior(server);
    carry_out_orders(me);
    keep_out_of_locked(me);
    watch_tasks(me, server);
    passenger_key(me, server);
    exit_key(me);
    lean_key(me);
    report_damage(me, server);
    look_ahead(me);
}

// Where we look and aim (packet 203).
void fill_aim(uintptr_t me, net::LocalState& s) {
    constexpr int kFromCar = 55;  // a passenger's who leans out; a driver has no such view in SA-MP
    const uintptr_t cam = std::min<uint8_t>(mem::at<uint8_t>(off::kCameraActiveCam), 2) * off::kCamSize;
    const int mode = mem::at<int16_t>(off::kCamMode + cam);
    const ped::Vec3 front = mem::at<ped::Vec3>(off::kCamFront + cam), at = mem::at<ped::Vec3>(off::kCamPlace + cam);
    const float length = front.x * front.x + front.y * front.y + front.z * front.z;
    const uintptr_t data = mem::field<uintptr_t>(me, off::kPedPlayerData);
    const uintptr_t c = ped::vehicle(me);
    if (mode < 0 || mode > 64 || (mode == kFromCar && !driveby::leans(me)) || !(length > 0.5f && length < 1.4f) ||
        !(std::fabs(at.x) < 20000.0f && std::fabs(at.y) < 20000.0f && std::fabs(at.z) < 20000.0f) || !data)
        return;
    s.aim.camera_mode = static_cast<uint8_t>(mode);
    s.aim.fx = front.x;
    s.aim.fy = front.y;
    s.aim.fz = front.z;
    s.aim.x = at.x;
    s.aim.y = at.y;
    s.aim.z = at.z;
    s.aim.pitch = mem::field<float>(data, off::kPlayerDataLookPitch);
    s.aim.set_view(mem::field<float>(mem::g_base + off::kCams + cam, off::kCamFov), mem::at<float>(off::kAspect));
    const int slot = mem::field<int8_t>(me, off::kPedWeaponSlot);
    if (slot >= 0 && slot < off::kWeaponSlots) {
        const uintptr_t weapon = me + off::kPedWeapons + static_cast<uintptr_t>(slot) * off::kWeaponSize;
        const int32_t clip = mem::field<int32_t>(weapon, off::kWeaponClip);
        s.aim.weapon = mem::field<int32_t>(weapon, off::kWeaponState) == 2 ? net::AimSync::kReloading
                                                                           : static_cast<uint8_t>(std::clamp(clip, 0, 2));
    }
    s.turret = c && mounted::has_turret(mem::field<int16_t>(c, off::kEntityModel));
    s.has_aim = true;
}

void fill(net::LocalState& s) {
    const uintptr_t me = ped::local();
    if (!me) return;
    s.has_ped = true;
    s.ped_model = static_cast<uint16_t>(mem::field<int16_t>(me, off::kEntityModel));  // for the client check type 2
    // Record the actual task and controls while diagnosing local jetpack behaviour.
    static ULONGLONG jetpack_log_at = 0;
    const ULONGLONG now = GetTickCount64();
    if (ped::task_running(me, off::kTaskJetpack) && now - jetpack_log_at >= 1000) {
        jetpack_log_at = now;
        const ped::Vec3 speed = ped::speed(me);
        const remote::LocalInput keys = remote::local_input();
        DLOG("localplayer: jetpack space %d shift %d keys %04X axes %d %d off %d standing %d speed %.3f %.3f %.3f",
             input::down(VK_SPACE), input::down(VK_SHIFT), keys.keys, keys.left_right, keys.up_down, keys.off,
             ped::standing(me), speed.x, speed.y, speed.z);
    }
    uintptr_t c = ped::vehicle(me);
    if (refused(me, c)) c = 0;  // on foot until it is out again
    if (c) s.car_model = static_cast<uint16_t>(vehicleprototype::external_model(mem::field<int16_t>(c, off::kEntityModel)));
    const int seat = car::seat_of(c, me);
    const ped::Vec3 p = seats::told(me), v = c ? car::speed(c) : ped::speed(me);
    s.x = p.x;
    s.y = p.y;
    s.z = p.z;
    s.vx = v.x;
    s.vy = v.y;
    s.vz = v.z;
    // The whole of it, as samp.dll does: the parachute's script turns the body every way.
    const rot::Quat turn = rot::conjugate(car::rotation(me));
    s.qw = turn.w;
    s.qx = turn.x;
    s.qy = turn.y;
    s.qz = turn.z;
    s.armour = ped::armour(me);
    s.weapon = static_cast<uint8_t>(ped::weapon(me));
    if (remote::available()) {
        const remote::LocalInput in = remote::local_input();
        s.keys = in.keys;
        s.left_right = in.left_right;
        s.up_down = in.up_down;
        if (in.off && !s.left_right && !s.up_down) {  // whatever this game binds to them
            const input::Arrows held = input::arrows();
            s.left_right = held.left_right;
            s.up_down = held.up_down;
        }
        if (!c) {
            acting::Doing d = orders::doing();
            d.jetpack = ped::task_running(me, off::kTaskJetpack);
            d.hands_up = ped::task_running(me, off::kTaskHandsUp);
            d.ducking = in.ducking;
            d.getting_in = g_into != 0;
            d.getting_out = g_out_of != 0;
            s.special_action = acting::action_of(d);
            acting::own_animation(me, s.anim_id, s.anim_flags);
            s.surf = surfing::told();
        }
        fill_aim(me, s);
    }
    // On a bicycle that key is the hop, which the others then see: it is told when this game's own key makes it hop.
    const bool bicycle = c && car::kind(c) == car::Kind::Bmx;
    s.keys |= static_cast<uint16_t>(input::extra_keys(c != 0) & (bicycle ? ~kActionKey : ~0));
    const int weapon_slot = mem::field<int8_t>(me, off::kPedWeaponSlot);
    if (weapon_slot >= 0 && weapon_slot < 13) {
        const ped::Weapon held = ped::weapon_in_slot(me, weapon_slot);
        if (held.type > 15 && held.type != 46 && held.ammo == 0) s.keys &= static_cast<uint16_t>(~0x4);
    }
    s.extra_key = input::extra_key(c != 0);

    const int id = vehicles::id_of(c);
    if (id < 0 || seat < 0) return;
    s.vehicle = id;
    s.seat = static_cast<uint8_t>(seat);
    s.drive_by = seat != 0 && driveby::leans(me);
    if (seat != 0) return;
    const rot::Quat q = rot::conjugate(car::rotation(c));
    const ped::Vec3 at = car::position(c);
    s.car.qw = q.w;
    s.car.qx = q.x;
    s.car.qy = q.y;
    s.car.qz = q.z;
    s.car.x = at.x;
    s.car.y = at.y;
    s.car.z = at.z;
    s.car.vx = v.x;
    s.car.vy = v.y;
    s.car.vz = v.z;
    s.car.car_health = car::health(c);
    s.car.siren = car::siren(c);
    s.car.gear_up = car::gear_up(c);
    s.car.special = carriage::told(c);
    s.keys |= carriage::keys(c);
    const uintptr_t pulled = car::trailer(c);
    const int trailer = vehicles::id_of(pulled);
    if (trailer <= 0) return;
    adrift::write({car::position(pulled), car::rotation(pulled), car::speed(pulled), car::turn_speed(pulled)}, s.trailer);
    s.car.trailer = s.trailer.vehicle = static_cast<uint16_t>(trailer);
}

}  // namespace sampde::localplayer
