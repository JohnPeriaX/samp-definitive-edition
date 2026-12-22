#include "game/actors.h"

#include <windows.h>

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "game/footing.h"
#include "game/native.h"
#include "game/ped.h"
#include "game/skins.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::actors {
namespace {

namespace msg = net::msg;

constexpr ULONGLONG kGiveUpMs = 10000;  // a skin or a file of animations that does not load in this time
constexpr int kMadePerFrame = 2;
constexpr int kPedType = 5;             // samp.dll: create_char 5, skin, x, y, z - 1
constexpr int kIgnoresAll = 0x10006;    // the decision maker samp.dll gives it
constexpr float kRadiansPerDegree = 3.14159265f / 180.0f;
constexpr float kFeet = 1.0f;           // metres under the middle of a ped
constexpr float kDrop = 2.0f;           // under its feet: a floor that near is the one it stands on
constexpr float kFallen = 0.3f;
constexpr ULONGLONG kLookMs = 250;      // how often each one's floor is looked for...
constexpr int kLooksPerFrame = 8;       // ...but not more of them at once

struct Animation {
    std::string file, name;
    float delta = 4.1f;
    bool loop = false, lock_x = false, lock_y = false, freeze = false;
    int time = 0;
};

struct Actor {
    int skin = 0;
    msg::Vec pos;
    float angle = 0, health = 100;
    bool invulnerable = true;
    int32_t handle = -1;
    bool asked = false, missing = false;
    ULONGLONG asked_at = 0;
    bool animate = false;  // `animation` is still to be played
    Animation animation;
    bool file_asked = false;
    ULONGLONG file_asked_at = 0;
    footing::Watch watch;
    ULONGLONG looked_at = 0;  // 0: at once
};

std::map<int, Actor> g_actors;  // by the server's id
std::vector<int32_t> g_dropped;
bool g_reset = false;

void drop(Actor& a) {
    if (a.handle >= 0) g_dropped.push_back(a.handle);
    a.handle = -1;
    if (a.asked) native::release_model(a.skin);
    a.asked = false;
}

uintptr_t ped_of(const Actor& a) { return a.handle >= 0 ? ped::from_handle(a.handle) : 0; }

void set_health(Actor& a) {
    const uintptr_t p = ped_of(a);
    if (!p) return;
    if (a.health > 0) ped::set_health(p, a.health);
    else native::Command(0x0321).i(a.handle).run();  // kill_char_instantly, as samp.dll does at 0 or less
}

void set_invulnerable(Actor& a) {
    if (!ped_of(a)) return;
    const int all = a.invulnerable ? 1 : 0;
    native::Command(0x02AB).i(a.handle).i(all).i(all).i(all).i(1).i(all).run();  // set_char_proofs
}

ped::Vec3 place_of(const Actor& a) { return {a.pos.x, a.pos.y, a.pos.z}; }

// The server's actors come before the floor of the room they stand in, or stand where the game has loaded no ground.
void look_under(int id, Actor& a, uintptr_t p) {
    const ped::Vec3 place = place_of(a);
    const float feet = ped::position(p).z - kFeet;
    const bool held = footing::held(p);
    float floor = 0;
    const bool found = footing::floor_under(place, place.z - std::fmin(feet, place.z - kFeet) + kDrop, floor);
    switch (a.watch.look(held, found, floor, feet)) {
    case footing::Watch::Do::kLetGo:
        footing::let_go(p);
        break;
    case footing::Watch::Do::kHold:
        if (std::fabs(feet + kFeet - place.z) > kFallen) {
            static int told = 0;
            if (told < 20 && ++told) SLOG("actors: actor %d fell to %.1f: back to %.1f %.1f %.1f", id, feet + kFeet, place.x, place.y, place.z);
            ped::teleport(p, place);
            if (!a.animation.name.empty()) a.animate = true;  // falling ended it
        }
        footing::hold(p);
        break;
    case footing::Watch::Do::kNothing:
        break;
    }
}

// Plays it once the file is there; false: wait.
bool play(Actor& a, ULONGLONG now) {
    const Animation& n = a.animation;
    const char* file = n.file.c_str();
    if (!native::animations_exist(file)) return true;  // no such file: nothing to play
    if (_stricmp(file, "PED") != 0 && !native::animations_loaded(file)) {
        if (!a.file_asked) {
            native::request_animations(file);
            a.file_asked = true;
            a.file_asked_at = now;
        }
        return now - a.file_asked_at > kGiveUpMs;
    }
    // task_play_anim_non_interruptable: the name has room for 23 characters, the file for 15
    native::Command(0x0812)
        .i(a.handle)
        .s(n.name.c_str(), 23)
        .s(file, 15)
        .f(n.delta)
        .i(n.loop)
        .i(n.lock_x)
        .i(n.lock_y)
        .i(n.freeze)
        .i(n.time)
        .run();
    return true;
}

}  // namespace

bool on_rpc(uint8_t id, const net::BitStream& data) {
    net::BitStream in = data;
    switch (id) {
    case msg::ActorShow::kId: {
        msg::ActorShow m;
        if (!m.read(in)) return true;
        auto old = g_actors.find(m.id);
        if (old != g_actors.end()) drop(old->second);  // samp.dll deletes the old one first
        Actor a;
        a.skin = static_cast<int>(m.skin);
        if (const int like = skins::shown(a.skin); like >= 0) a.skin = like;  // one this game can show
        a.pos = m.pos;
        a.angle = m.angle;
        a.health = m.health;
        a.invulnerable = m.invulnerable != 0;
        g_actors[m.id] = a;
        return true;
    }
    case msg::ActorHide::kId: {
        msg::ActorHide m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it != g_actors.end()) {
            drop(it->second);
            g_actors.erase(it);
        }
        return true;
    }
    case msg::ActorAnimation::kId: {
        msg::ActorAnimation m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it == g_actors.end()) return true;
        Actor& a = it->second;
        a.animation = {m.file, m.name, m.delta, m.loop, m.lock_x, m.lock_y, m.freeze, static_cast<int>(m.time)};
        a.animate = true;
        a.file_asked = false;
        return true;
    }
    case msg::ActorStop::kId: {
        msg::ActorStop m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it == g_actors.end()) return true;
        it->second.animate = false;
        if (ped_of(it->second)) native::Command(0x0792).i(it->second.handle).run();  // clear_char_tasks_immediately
        return true;
    }
    case msg::ActorAngle::kId: {
        msg::ActorAngle m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it == g_actors.end()) return true;
        it->second.angle = m.angle;
        if (const uintptr_t p = ped_of(it->second)) ped::set_heading(p, m.angle * kRadiansPerDegree);
        return true;
    }
    case msg::ActorPos::kId: {
        msg::ActorPos m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it == g_actors.end()) return true;
        it->second.pos = m.pos;
        if (const uintptr_t p = ped_of(it->second)) {
            ped::teleport(p, place_of(it->second));  // CEntity::Teleport
            footing::hold(p);
            it->second.looked_at = 0;
        }
        return true;
    }
    case msg::ActorHealth::kId: {
        msg::ActorHealth m;
        if (!m.read(in)) return true;
        auto it = g_actors.find(m.id);
        if (it == g_actors.end()) return true;
        it->second.health = m.health;
        set_health(it->second);
        return true;
    }
    default:
        return false;
    }
}

void update(bool in_world) {
    if (g_reset) {
        g_reset = false;
        for (auto& [id, a] : g_actors) drop(a);
        g_actors.clear();
    }
    for (const int32_t handle : g_dropped)
        if (ped::from_handle(handle)) native::Command(0x009B).i(handle).run();  // delete_char
    g_dropped.clear();
    if (!in_world) return;
    const ULONGLONG now = GetTickCount64();
    int made = 0, looks = 0;
    for (auto& [id, a] : g_actors) {
        if (a.missing) continue;
        if (a.handle >= 0 && !ped::from_handle(a.handle)) a.handle = -1;  // the game took it away
        if (a.handle < 0) {
            if (made >= kMadePerFrame || !ped::pool_has_room()) continue;
            if (!native::is_ped_model(a.skin)) {
                a.missing = true;
                SLOG("actors: actor %d has skin %d, which this game has not", id, a.skin);
                continue;
            }
            if (!a.asked) {
                native::request_model(a.skin);
                a.asked = true;
                a.asked_at = now;
            }
            if (!native::model_loaded(a.skin)) {
                if (now - a.asked_at > kGiveUpMs) {
                    a.missing = true;
                    SLOG("actors: skin %d of actor %d did not load", a.skin, id);
                }
                continue;
            }
            native::Command make(0x009A);  // create_char
            make.i(kPedType).i(a.skin).f(a.pos.x).f(a.pos.y).f(a.pos.z - 1.0f).out();
            a.missing = true;  // should the game fail in there, this one is not tried again
            make.run();
            a.missing = false;
            a.handle = make.out_int();
            ++made;
            if (!ped::from_handle(a.handle)) {
                a.handle = -1;
                a.missing = true;
                SLOG("actors: the game made no ped for actor %d", id);
                continue;
            }
            native::Command(0x0173).i(a.handle).f(a.angle).run();           // set_char_heading
            native::Command(0x0446).i(a.handle).i(0).run();                 // set_char_suffers_critical_hits
            native::Command(0x060B).i(a.handle).i(kIgnoresAll).run();       // set_char_decision_maker
            footing::hold(ped_of(a));
            a.watch = {};
            a.looked_at = 0;
            set_health(a);
            set_invulnerable(a);
            if (!a.animation.name.empty()) a.animate = true;  // what it played before the game took it away
            a.file_asked = false;
            SLOG("actors: actor %d, skin %d, is ped %d", id, a.skin, a.handle);
        }
        const uintptr_t p = ped_of(a);
        const bool falls = !footing::held(p) && !ped::standing(p);
        if (looks < kLooksPerFrame && (falls || now - a.looked_at >= kLookMs) && !ped::dying(p)) {
            ++looks;
            a.looked_at = now;
            look_under(id, a, p);
        }
        if (a.animate && play(a, now)) a.animate = false;
    }
}

void reset() { g_reset = true; }

int id_of(uintptr_t ped) {
    for (const auto& [id, a] : g_actors) {
        if (ped && ped_of(a) == ped) return id;
    }
    return -1;
}

}  // namespace sampde::actors
