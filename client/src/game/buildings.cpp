#include "game/buildings.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "game/mapactors.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/pool.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::buildings {
namespace {

namespace msg = net::msg;
using ped::Vec3;

constexpr size_t kMost = 4096;           // server removals kept for the session
constexpr float kDown = 2000.0f;         // how far down SA-MP puts them
constexpr float kAway = -1000.0f;        // an entity below this has been put away already
constexpr uint8_t kAwayArea = 1;         // the interior they go to: not drawn and not hit outside it
constexpr ULONGLONG kLookEveryMs = 250;  // at most, for what the map loads and what comes back
constexpr ULONGLONG kTellEveryMs = 5000;
constexpr ULONGLONG kReportAfterMs = 3000;  // after the last new removal: those that found nothing go to the log
constexpr int kReportMost = 40;
constexpr ULONGLONG kNearEveryMs = 30000;    // removals near the player that hide no actor go to the log
constexpr float kNearRange = 120.0f;
constexpr int kModels = 20000;               // model infos

struct Removal {
    int model = -1;  // -1: any
    Vec3 at;
    float radius = 0;
    int found = 0;  // entities it has put away
};

// Lamps for a park path (model 1215) that this game's own map has in the air and on roads, where the original has a
// street lamp, a parasol or a fence and no such lamp for metres. Their actors are called after no model.
constexpr char kStrayLamp[] = "streetlight_bollardpark";
constexpr int kStrayLampModel = 1215;
constexpr float kStrayRadius = 1.0f;
constexpr Vec3 kStrayLamps[] = {
    {147.95f, -1927.73f, 3.55f}, {1005.21f, -2273.36f, 16.09f}, {2547.25f, 1218.93f, 10.06f},
    {1465.66f, 661.60f, 14.27f}, {1217.26f, 1789.74f, 12.71f},
};
bool g_strays_added = false;

std::vector<Removal> g_all;
size_t g_server_removals = 0;
std::vector<std::string> g_names;        // of the removals' models, "" for any
std::unordered_set<size_t> g_described;  // removals near the player already in the log
ULONGLONG g_near_at = 0;
std::unordered_map<int, std::vector<size_t>> g_by_model;
std::vector<size_t> g_any_model;
size_t g_done = 0;  // the removals that have been run over the pools
ULONGLONG g_looked_at = 0, g_told_at = 0, g_report_at = 0;
int g_came_back = 0;  // since the last time it was told
bool g_on = true;

// The game's pools of what a map is made of. Objects come from the map's dummies when the player is near them.
struct PoolOf {
    uintptr_t global, stride;
    uint32_t sum = 0;  // of the slots' flags, at the last look: it changes when a slot is taken or freed
};
PoolOf g_pools[] = {
    {off::kBuildingPool, off::kBuildingSize},
    {off::kDummyPool, off::kDummySize},
    {off::kObjectPool, off::kObjectStride},
};

// What has been put away, to see whether the game gives it a picture again.
struct Moved {
    const PoolOf* pool;
    int32_t slot;
    uint8_t flag;  // the slot's flag byte then: another value means another entity
};
std::vector<Moved> g_moved;

std::vector<Gone> g_gone;
std::unordered_set<uint64_t> g_gone_known;

const pool::Pool* pool_of(const PoolOf& info) { return mem::at<pool::Pool*>(info.global); }

uintptr_t entity_at(const PoolOf& info, const pool::Pool* p, int32_t slot) {
    return reinterpret_cast<uintptr_t>(p->objects) + static_cast<uintptr_t>(slot) * info.stride;
}

uint32_t sum_of(const pool::Pool* p) {
    uint32_t sum = 0;
    for (int32_t i = 0; p && p->flags && i < p->size; ++i) sum = sum * 31 + p->flags[i];
    return sum;
}

Vec3 position(uintptr_t e) {
    const uintptr_t m = mem::field<uintptr_t>(e, off::kEntityMatrix);
    return m ? mem::field<Vec3>(m, 0x30) : mem::field<Vec3>(e, off::kEntityPosition);
}

// Not a part of the map, which removals are about: the server's objects, and those of the game's scripts, an open
// parachute for one.
bool made_by_script(const PoolOf& info, uintptr_t e) {
    if (info.global != off::kObjectPool) return false;
    const uint8_t by = mem::field<uint8_t>(e, off::kObjectMadeBy);
    return by == 2 || by == 6 || objects::id_of(e) >= 0;
}

bool within(const Removal& r, const Vec3& p) {
    const float dx = p.x - r.at.x, dy = p.y - r.at.y, dz = p.z - r.at.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz) <= r.radius;
}

// Of the removal's own model also straight above or below its point: the DE moved some models' pivots (see
// mapactors.cpp), not sideways.
bool within_repivoted(const Removal& r, const Vec3& p) {
    const float dx = p.x - r.at.x, dy = p.y - r.at.y, dz = p.z - r.at.z;
    return within(r, p) || (std::sqrt(dx * dx + dy * dy) <= r.radius + 0.05f && std::fabs(dz) <= r.radius + 3.0f);
}

Removal* removal_for(const std::vector<size_t>* list, size_t from, const Vec3& p, bool same_model) {
    if (!list) return nullptr;
    for (const size_t i : *list)
        if (i >= from && (same_model ? within_repivoted(g_all[i], p) : within(g_all[i], p))) return &g_all[i];
    return nullptr;
}

// The game's own entity of that model nearest to p: whether a removal takes it (mapactors::Nearest).
int nearest_entity(int model, const float p[3], float flat, float up) {
    float nearest = flat;
    int state = -1;
    for (const PoolOf& info : g_pools) {
        const pool::Pool* pool = pool_of(info);
        if (!pool || !pool->objects || !pool->flags) continue;
        for (int32_t i = 0; i < pool->size; ++i) {
            if (pool->flags[i] & 0x80) continue;
            const uintptr_t e = entity_at(info, pool, i);
            if (mem::field<int16_t>(e, off::kEntityModel) != model || !mem::field<uintptr_t>(e, 0)) continue;
            Vec3 at = position(e);
            const bool away = at.z < kAway;
            if (away) at.z += kDown;
            const float dx = at.x - p[0], dy = at.y - p[1];
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d > nearest || std::fabs(at.z - p[2]) > up || made_by_script(info, e)) continue;
            nearest = d;
            const auto it = g_by_model.find(model);
            state = away || removal_for(it != g_by_model.end() ? &it->second : nullptr, 0, at, true) ||
                    removal_for(&g_any_model, 0, at, false);
        }
    }
    return state;
}

// An entity tied to an actor of the map that is not a moving object of its own: the game's DeleteRwObject tells
// that actor the entity is gone (its event EntityRemoved).
bool tied_still(uintptr_t e) {
    const uint32_t flags = mem::field<uint32_t>(e, off::kEntityFlags2);
    return (flags & off::kEntityHasMapActor) && !(flags & off::kEntityOwnPicture);
}

void drop_picture(uintptr_t e) {
    using DeleteRwObject = void(__fastcall*)(uintptr_t);
    const uintptr_t vtable = mem::field<uintptr_t>(e, 0);
    if (vtable) reinterpret_cast<DeleteRwObject>(mem::field<uintptr_t>(vtable, off::kVtDeleteRwObject))(e);
}

// Its place on the map, once: the map loads and drops the same thing again and again.
void remember(uintptr_t e, int model) {
    const Vec3 at = position(e);
    uint64_t key = static_cast<uint64_t>(model);
    for (const float v : {at.x, at.y, at.z}) key = key * 0x100000001b3ull ^ static_cast<uint32_t>(std::lround(v * 10.0f));
    if (!g_gone_known.insert(key).second) return;
    Gone g;
    g.model = model;
    if (const uintptr_t m = mem::field<uintptr_t>(e, off::kEntityMatrix)) {
        for (int row = 0; row < 4; ++row)
            for (int i = 0; i < 3; ++i) g.matrix[row * 3 + i] = mem::field<float>(m, static_cast<uintptr_t>(row) * 0x10 + i * 4);
    } else {
        const float heading = mem::field<float>(e, off::kEntityHeading), c = std::cos(heading), s = std::sin(heading);
        const float turned[12] = {c, s, 0, -s, c, 0, 0, 0, 1, at.x, at.y, at.z};
        std::copy(std::begin(turned), std::end(turned), g.matrix);
    }
    g_gone.push_back(g);
}

// What SA-MP's client does: interior 1 and 2000 metres down.
void put_away(uintptr_t e) {
    mem::field<uint8_t>(e, off::kEntityArea) = kAwayArea;
    mem::field<float>(e, off::kEntityPosition + 8) -= kDown;
    if (const uintptr_t m = mem::field<uintptr_t>(e, off::kEntityMatrix)) mem::field<float>(m, 0x38) -= kDown;
    if (tied_still(e)) drop_picture(e);
}

std::string model_name(int model) {
    if (model < 0 || model >= kModels) return {};
    const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
    if (!info) return {};
    const char* text = reinterpret_cast<const char*>(info + off::kModelName);
    std::string name(text, strnlen(text, off::kModelNameSize));
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

// The removals from `from` on, over every entity of the pools.
struct Count {
    int moved = 0, linked = 0;
};
Count run(size_t from) {
    Count n;
    for (const PoolOf& info : g_pools) {
        const pool::Pool* p = pool_of(info);
        if (!p || !p->objects || !p->flags) continue;
        for (int32_t i = 0; i < p->size; ++i) {
            if (p->flags[i] & 0x80) continue;
            const uintptr_t e = entity_at(info, p, i);
            if (!mem::field<uintptr_t>(e, 0)) continue;
            const Vec3 at = position(e);
            if (at.z < kAway) continue;
            const int model = mem::field<int16_t>(e, off::kEntityModel);
            const auto it = g_by_model.find(model);
            Removal* r = removal_for(it != g_by_model.end() ? &it->second : nullptr, from, at, true);
            if (!r) r = removal_for(&g_any_model, from, at, false);
            if (!r || made_by_script(info, e)) continue;
            ++r->found;
            n.linked += (mem::field<uint32_t>(e, off::kEntityFlags2) & off::kEntityHasMapActor) != 0;
            remember(e, model);
            put_away(e);
            g_moved.push_back({&info, i, p->flags[i]});
            ++n.moved;
        }
    }
    return n;
}

// The game may make a picture for what has been put away again; it goes again.
void keep_away(ULONGLONG now) {
    size_t kept = 0;
    for (const Moved& m : g_moved) {
        const pool::Pool* p = pool_of(*m.pool);
        if (!p || m.slot >= p->size || p->flags[m.slot] != m.flag) continue;  // gone, or another entity there
        const uintptr_t e = entity_at(*m.pool, p, m.slot);
        if (mem::field<uintptr_t>(e, off::kEntityRwObject) && tied_still(e)) {
            drop_picture(e);
            ++g_came_back;
        }
        g_moved[kept++] = m;
    }
    g_moved.resize(kept);
    if (g_came_back > 0 && now - g_told_at >= kTellEveryMs) {
        SLOG("buildings: %d pictures came back for what is away, taken again", g_came_back);
        g_came_back = 0;
        g_told_at = now;
    }
}

// The removals that have found nothing: whether this game has that model at all, and how far the nearest one is.
// The server's positions are those of the original map.
void report() {
    int none = 0, told = 0;
    for (const Removal& r : g_all) {
        if (r.found > 0) continue;
        ++none;
        if (told >= kReportMost || r.model < 0) continue;
        float nearest = -1;
        Vec3 where{};
        for (const PoolOf& info : g_pools) {
            const pool::Pool* p = pool_of(info);
            if (!p || !p->objects || !p->flags) continue;
            for (int32_t i = 0; i < p->size; ++i) {
                if (p->flags[i] & 0x80) continue;
                const uintptr_t e = entity_at(info, p, i);
                if (!mem::field<uintptr_t>(e, 0) || mem::field<int16_t>(e, off::kEntityModel) != r.model) continue;
                const Vec3 at = position(e);
                const float dx = at.x - r.at.x, dy = at.y - r.at.y, dz = at.z - r.at.z;
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (nearest < 0 || d < nearest) {
                    nearest = d;
                    where = at;
                }
            }
        }
        ++told;
        if (nearest < 0)
            SLOG("buildings: found nothing for model %d at %.2f %.2f %.2f radius %.1f: none of it here", r.model, r.at.x,
                 r.at.y, r.at.z, r.radius);
        else
            SLOG("buildings: found nothing for model %d at %.2f %.2f %.2f radius %.1f: the nearest is %.2f m away, at "
                 "%.2f %.2f %.2f",
                 r.model, r.at.x, r.at.y, r.at.z, r.radius, nearest, where.x, where.y, where.z);
    }
    SLOG("buildings: %d of %zu removals have found nothing (yet)", none, g_all.size());
}

// The map's Unreal actors.
void hide_actors(ULONGLONG now, const ped::Vec3* player, bool whole) {
    const mapactors::Result r = mapactors::scan(whole);
    if (!r.ran) return;
    if (r.new_ones > 0 || r.shown_again > 0 || r.new_pieces > 0 || r.pieces_back > 0 || r.new_copies > 0 ||
        r.new_extras > 0 || r.extras_back > 0) {
        int covering = 0;
        for (size_t i = 0; i < g_all.size(); ++i) covering += mapactors::covers(i) > 0;
        SLOG("buildings: %d actors of the map hidden, %d new, %d shown again; %d things on them, %d new, %d shown again; "
             "%d pieces of bigger ones, %d new, %d shown again; %d copies of instanced meshes, %d new (%d of %zu removals "
             "cover some)",
             r.hidden, r.new_ones, r.shown_again, r.extras, r.new_extras, r.extras_back, r.pieces, r.new_pieces,
             r.pieces_back, r.copies, r.new_copies, covering, g_all.size());
    }
    // What the map calls the things near the player that the removals did not find, for the next version.
    if (!player || now - g_near_at < kNearEveryMs) return;
    g_near_at = now;
    int told = 0;
    for (size_t i = 0; i < g_all.size() && told < 5; ++i) {
        const Removal& m = g_all[i];
        if (mapactors::covers(i) > 0 || g_described.count(i) || g_names[i] == "#missing") continue;
        const float dx = m.at.x - player->x, dy = m.at.y - player->y, dz = m.at.z - player->z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > kNearRange) continue;
        g_described.insert(i);
        ++told;
        SLOG("buildings: no actor for model %d '%s' at %.2f %.2f %.2f radius %.1f, %.0f m from the player", m.model,
             g_names[i].c_str(), m.at.x, m.at.y, m.at.z, m.radius, d);
        mapactors::describe_near(i, m.radius + 3.0f);
    }
}

void add(const Removal& r, const std::string& name) {
    if (g_all.empty()) {
        for (int model = 0; model < kModels; ++model) mapactors::know_model(model_name(model), model);
        mapactors::set_nearest(&nearest_entity);
    }
    const size_t index = g_all.size();
    g_all.push_back(r);
    g_names.push_back(name);
    mapactors::add({name, r.at, r.radius, r.model});
    if (r.model < 0) g_any_model.push_back(index);
    else g_by_model[r.model].push_back(index);
}

}  // namespace

void configure(bool on) {
    if (on != g_on) SLOG("buildings: the removals are %s", on ? "on" : "off (samp-de.ini, remove_buildings=0)");
    g_on = on;
    if (!on || g_strays_added) return;
    g_strays_added = true;
    for (const Vec3& at : kStrayLamps) add({kStrayLampModel, at, kStrayRadius}, kStrayLamp);
}

bool on_rpc(uint8_t id, net::BitStream in) {
    if (id != msg::RemoveBuilding::kId) return false;
    msg::RemoveBuilding m;
    if (!g_on || !m.read(in)) return true;
    Removal r;
    r.model = static_cast<int32_t>(m.model);
    r.at = {m.pos.x, m.pos.y, m.pos.z};
    r.radius = m.radius;
    // The same again, after a reconnection: it is there already.
    const auto by_model = g_by_model.find(r.model);
    const std::vector<size_t>* candidates = r.model < 0 ? &g_any_model :
        by_model != g_by_model.end() ? &by_model->second : nullptr;
    if (candidates) {
        for (size_t index : *candidates) {
            const Removal& o = g_all[index];
            if (o.model == r.model && o.at.x == r.at.x && o.at.y == r.at.y && o.at.z == r.at.z && o.radius == r.radius)
                return true;
        }
    }
    if (g_server_removals >= kMost) {
        SLOG("buildings: more than %zu removals, model %d at %.1f %.1f %.1f left", kMost, r.model, r.at.x, r.at.y,
             r.at.z);
        return true;
    }
    std::string name = r.model < 0 ? std::string() : model_name(r.model);
    if (r.model >= 0 && name.empty()) name = "#missing";  // this game has no such model: no actor is it
    add(r, name);
    ++g_server_removals;
    return true;
}

bool removed_in_vain(int model, const ped::Vec3& at) {
    constexpr float kSamePlace = 0.5f;
    const auto it = g_by_model.find(model);
    if (it == g_by_model.end()) return false;
    for (const size_t i : it->second) {
        const Removal& r = g_all[i];
        const float dx = at.x - r.at.x, dy = at.y - r.at.y, dz = at.z - r.at.z;
        if (std::sqrt(dx * dx + dy * dy + dz * dz) <= r.radius + kSamePlace && !mapactors::covers(i)) return true;
    }
    return false;
}

const std::vector<Gone>& gone() { return g_gone; }

void look_now() {
    if (!g_all.empty()) hide_actors(GetTickCount64(), nullptr, true);
}

void update(const ped::Vec3* player) {
    if (g_all.empty()) return;
    const ULONGLONG now = GetTickCount64();
    hide_actors(now, player, false);
    if (g_done < g_all.size()) {
        const size_t from = g_done;
        g_done = g_all.size();
        const Count n = run(from);
        SLOG("buildings: %zu removals, %d of the map out of sight (%d with a map actor)", g_done - from, n.moved,
             n.linked);
        for (PoolOf& info : g_pools) info.sum = sum_of(pool_of(info));
        g_looked_at = now;
        g_report_at = now + kReportAfterMs;
        return;
    }
    if (g_report_at && now >= g_report_at) {
        g_report_at = 0;
        report();
    }
    if (now - g_looked_at < kLookEveryMs) return;
    g_looked_at = now;
    keep_away(now);
    // The map may load more of itself as the player moves, and makes objects of its dummies near him.
    bool changed = false;
    for (PoolOf& info : g_pools) {
        const uint32_t sum = sum_of(pool_of(info));
        changed |= sum != info.sum;
        info.sum = sum;
    }
    if (!changed) return;
    const Count n = run(0);
    if (n.moved > 0) SLOG("buildings: %d more out of sight, loaded since (%d with a map actor)", n.moved, n.linked);
}

}  // namespace sampde::buildings
