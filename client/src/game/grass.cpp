#include "game/grass.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "game/buildings.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/surfaces.h"
#include "hooks.h"
#include "log.h"

namespace sampde::grass {
namespace {

using surfaces::Cover;
using surfaces::Piece;

constexpr ULONGLONG kLookEveryMs = 200;
constexpr ULONGLONG kKeepMs = 10000;      // a cover the threads may still ask, after the next one is there
constexpr ULONGLONG kLawnGoneMs = 3000;   // a proxy that has not been updated for so long is no more
constexpr ULONGLONG kTellEveryMs = 5000;
constexpr long long kBusyUs = 2000;       // a look goes on in the next frame after this
constexpr float kSmall = 0.5f;            // square metres from above: posts and signs cover no lawn
constexpr float kReach = 1.2f;            // metres up and down a change matters to a patch
constexpr size_t kChangesMost = 4096;
constexpr int kDropFramesMost = 300;      // a patch that does not go in so many updates stays as it is
constexpr int kModels = 20000;            // model infos
constexpr int kPatchesMost = 100000;      // more is not a list of patches

using UpdateFn = void(__fastcall*)(uintptr_t run, const float* camera, float seconds, uint8_t now);
using GroundFn = bool(__fastcall*)(const void* quad, const void* patch, float* point, float* weights);
UpdateFn o_update = nullptr;
GroundFn o_ground = nullptr;

struct Array {
    uintptr_t data;
    int32_t count, most;
};

struct Box {
    float min[3], max[3];
};

// The patches of one proxy, in metres.
struct Lawn {
    uintptr_t data = 0;
    int count = 0;
    std::vector<Box> patches;
    ULONGLONG seen = 0;
    int dropping = 0;  // updates in a row
};
std::unordered_map<uintptr_t, Lawn> g_lawns;
std::unordered_set<uint32_t> g_lawn_cells;
uint32_t g_lawns_version = 1;

// What has gone from the map or lies there.
enum class State { fresh, far_off, done };
struct Thing {
    int model = -1;
    float matrix[12] = {};
    State state = State::fresh;
    uint32_t lawns = 0;  // far_off: from these
    uint32_t pass = 0;
    std::shared_ptr<const Piece> piece;
};
std::unordered_map<uint64_t, Thing> g_things;
constexpr uint64_t kGoneKey = 1ull << 32;  // places by their number; below: the server's objects by theirs
uint32_t g_pass = 0;

// Patches that have grown before a change near them grow again.
struct Change {
    uint32_t version;
    Box box;
};
std::vector<Change> g_changes;
uint32_t g_version = 1, g_shown = 1;  // of the changes; of those the threads know

std::atomic<const Cover*> g_cover{nullptr};
std::unique_ptr<const Cover> g_cover_now;
std::vector<std::pair<std::unique_ptr<const Cover>, ULONGLONG>> g_cover_old;
std::atomic<int> g_left_out{0};

bool g_online = false, g_off = false, g_go_on = false;
ULONGLONG g_looked_at = 0, g_told_at = 0;
int g_again = 0;

Box box_of_patch(uintptr_t patch) {  // the game's centimetres, y the other way
    const float* const b = &mem::field<float>(patch, 0);
    return {{b[0] * 0.01f, b[4] * -0.01f, b[2] * 0.01f}, {b[3] * 0.01f, b[1] * -0.01f, b[5] * 0.01f}};
}

bool touch(const Box& a, const Box& b) {
    return a.min[0] <= b.max[0] && a.max[0] >= b.min[0] && a.min[1] <= b.max[1] && a.max[1] >= b.min[1] &&
           a.min[2] <= b.max[2] + kReach && a.max[2] >= b.min[2] - kReach;
}

void count_cells() {
    ++g_lawns_version;
    g_lawn_cells.clear();
    for (const auto& [run, lawn] : g_lawns)
        for (const Box& b : lawn.patches)
            surfaces::each_cell(b.min[0], b.min[1], b.max[0], b.max[1], [](uint32_t key) { g_lawn_cells.insert(key); });
}

bool near_lawn(const Box& b) {
    bool found = false;
    surfaces::each_cell(b.min[0], b.min[1], b.max[0], b.max[1], [&](uint32_t key) { found = found || g_lawn_cells.count(key); });
    return found;
}

void change(const Piece& p) {
    Change c;
    c.version = ++g_version;
    std::copy(std::begin(p.min), std::end(p.min), c.box.min);
    std::copy(std::begin(p.max), std::end(p.max), c.box.max);
    if (g_changes.size() >= kChangesMost) g_changes.erase(g_changes.begin(), g_changes.begin() + kChangesMost / 2);
    g_changes.push_back(c);
}

void publish(ULONGLONG now) {
    std::vector<std::shared_ptr<const Piece>> pieces;
    for (const auto& [key, t] : g_things)
        if (t.piece) pieces.push_back(t.piece);
    auto next = std::make_unique<const Cover>(std::move(pieces));
    g_cover.store(next.get(), std::memory_order_release);
    if (g_cover_now) g_cover_old.emplace_back(std::move(g_cover_now), now);
    g_cover_now = std::move(next);
    g_shown = g_version;
}

uintptr_t collision_of(int model, const float matrix[12], Box& box) {
    __try {
        if (model < 0 || model >= kModels) return 0;
        const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
        const uintptr_t collision = info ? mem::field<uintptr_t>(info, off::kModelCollision) : 0;
        if (collision) surfaces::box_of(collision, matrix, box.min, box.max);
        return collision;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool model_and_matrix(uintptr_t object, int& model, float matrix[12]) {
    __try {
        const uintptr_t m = mem::field<uintptr_t>(object, off::kEntityMatrix);
        if (!m) return false;
        model = mem::field<int16_t>(object, off::kEntityModel);
        for (int row = 0; row < 4; ++row)
            for (int i = 0; i < 3; ++i) matrix[row * 3 + i] = mem::field<float>(m, static_cast<uintptr_t>(row) * 0x10 + i * 4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// True: there is a new piece.
bool judge(Thing& t, bool gone) {
    if (t.state == State::done || (t.state == State::far_off && t.lawns == g_lawns_version)) return false;
    Box box;
    const uintptr_t collision = collision_of(t.model, t.matrix, box);
    if (!collision) return false;
    if (!near_lawn(box)) {
        t.state = State::far_off;
        t.lawns = g_lawns_version;
        return false;
    }
    if ((box.max[0] - box.min[0]) * (box.max[1] - box.min[1]) < kSmall) {
        t.state = State::done;
        return false;
    }
    auto piece = std::make_shared<Piece>();
    piece->gone = gone;
    if (!surfaces::read(collision, t.matrix, *piece)) return false;  // not loaded: asked again
    t.state = State::done;
    if (piece->faces.empty()) return false;
    change(*piece);
    t.piece = std::move(piece);
    return true;
}

long long microseconds() {
    static LARGE_INTEGER frequency{};
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart * 1000000 / frequency.QuadPart;
}

// `all`: whatever it takes, for a lawn that is about to grow.
void look(ULONGLONG now, bool all) {
    static bool busy = false;
    if (busy) return;
    busy = true;
    g_looked_at = now;
    g_go_on = false;
    ++g_pass;
    const long long start = microseconds();
    const auto late = [&] { return !all && microseconds() - start > kBusyUs; };
    bool changed = false;

    const std::vector<buildings::Gone>& gone = buildings::gone();
    for (size_t i = 0; i < gone.size(); ++i) {
        Thing& t = g_things[kGoneKey | i];
        if (t.model < 0) {
            t.model = gone[i].model;
            std::copy(std::begin(gone[i].matrix), std::end(gone[i].matrix), t.matrix);
        }
        t.pass = g_pass;
        if (g_go_on) continue;
        changed |= judge(t, true);
        g_go_on = late();
    }
    static std::vector<objects::Standing> standing;
    objects::standing(standing);
    for (const objects::Standing& s : standing) {
        int model = -1;
        float matrix[12];
        if (!model_and_matrix(s.object, model, matrix)) continue;
        Thing& t = g_things[static_cast<uint32_t>(s.id)];
        t.pass = g_pass;
        if (t.model != model || memcmp(t.matrix, matrix, sizeof(matrix)) != 0) {
            if (t.piece) {
                change(*t.piece);
                changed = true;
            }
            t.piece.reset();
            t.model = model;
            memcpy(t.matrix, matrix, sizeof(matrix));
            t.state = State::fresh;
        }
        if (g_go_on) continue;
        changed |= judge(t, false);
        g_go_on = late();
    }
    for (auto it = g_things.begin(); it != g_things.end();) {
        if (it->second.pass == g_pass) {
            ++it;
            continue;
        }
        if (it->second.piece) {
            change(*it->second.piece);
            changed = true;
        }
        it = g_things.erase(it);
    }
    if (changed) publish(now);
    busy = false;
}

// A proxy's lawns, when it is new.
bool learn(uintptr_t run, ULONGLONG now) {
    const Array& patches = mem::field<Array>(run, off::kGrassPatches);
    Lawn& lawn = g_lawns[run];
    lawn.seen = now;
    if (lawn.data == patches.data && lawn.count == patches.count) return false;
    lawn.data = patches.data;
    lawn.count = patches.count;
    lawn.patches.clear();
    for (int i = 0; i < patches.count; ++i)
        lawn.patches.push_back(box_of_patch(patches.data + static_cast<uintptr_t>(i) * off::kGrassPatchSize));
    count_cells();
    return true;
}

// The grown patches a change has come near to since, brought to the front of the list; the others are up to date.
int outdated(uintptr_t run) {
    const Array& grown = mem::field<Array>(run, off::kGrassGrown);
    uintptr_t* const list = reinterpret_cast<uintptr_t*>(grown.data);
    int n = 0;
    for (int i = 0; i < grown.count; ++i) {
        uint32_t& stamp = mem::field<uint32_t>(list[i], off::kGrassPatchFree);
        if (stamp == g_shown) continue;
        const Box box = box_of_patch(list[i]);
        bool near_one = false;
        for (size_t k = g_changes.size(); k-- > 0 && g_changes[k].version > stamp && !near_one;)
            near_one = g_changes[k].version <= g_shown && touch(box, g_changes[k].box);
        if (near_one) std::swap(list[i], list[n++]);
        else stamp = g_shown;
    }
    return n;
}

void stamp_all(uintptr_t run) {
    const Array& grown = mem::field<Array>(run, off::kGrassGrown);
    for (int i = 0; i < grown.count; ++i)
        mem::field<uint32_t>(reinterpret_cast<uintptr_t*>(grown.data)[i], off::kGrassPatchFree) = g_shown;
}

// Those that have come into the list with this update have been planted with what is known now.
void stamp_new(uintptr_t run, std::vector<uintptr_t>& before) {
    const Array& grown = mem::field<Array>(run, off::kGrassGrown);
    const uintptr_t* const list = reinterpret_cast<const uintptr_t*>(grown.data);
    if (static_cast<size_t>(grown.count) == before.size() &&
        (before.empty() || memcmp(list, before.data(), before.size() * sizeof(uintptr_t)) == 0))
        return;
    std::sort(before.begin(), before.end());
    for (int i = 0; i < grown.count; ++i)
        if (!std::binary_search(before.begin(), before.end(), list[i]))
            mem::field<uint32_t>(list[i], off::kGrassPatchFree) = g_shown;
}

bool still_building(uintptr_t run) {
    const uintptr_t task = mem::field<uintptr_t>(run, off::kGrassBuilding);
    return !task || mem::field<volatile int32_t>(task, 0x10) != 0;
}

std::vector<uintptr_t> g_kept;  // of the update at hand: the grown patches before it, or those it is not told of

// How many of the grown patches this update has to drop. They are all it finds in its list then.
int before(uintptr_t run) {
    if (still_building(run) || *mem::at<int32_t*>(off::kGrassEnable) == 0) return -1;
    Array& grown = mem::field<Array>(run, off::kGrassGrown);
    const int32_t patches = mem::field<Array>(run, off::kGrassPatches).count;
    if (grown.count < 0 || grown.count > grown.most || patches < 0 || patches > kPatchesMost) return -1;
    const ULONGLONG now = GetTickCount64();
    if (learn(run, now)) look(now, true);
    Lawn& lawn = g_lawns[run];
    int drop = outdated(run);
    if (drop > 0 && ++lawn.dropping > kDropFramesMost) {
        SLOG("grass: %d patches would not go", drop);
        stamp_all(run);
        drop = 0;
    }
    const uintptr_t* const list = reinterpret_cast<const uintptr_t*>(grown.data);
    g_kept.assign(list + drop, list + grown.count);
    if (drop > 0) grown.count = drop;
    else lawn.dropping = 0;
    return drop;
}

void after(uintptr_t run, int drop) {
    if (drop == 0) {
        stamp_new(run, g_kept);
        return;
    }
    Array& grown = mem::field<Array>(run, off::kGrassGrown);
    g_again += drop - grown.count;
    if (g_kept.empty()) return;
    if (grown.count + static_cast<int32_t>(g_kept.size()) > grown.most) {  // never: the list does not become smaller
        SLOG("grass: no room for %zu patches", g_kept.size());
        return;
    }
    memcpy(reinterpret_cast<uintptr_t*>(grown.data) + grown.count, g_kept.data(), g_kept.size() * sizeof(uintptr_t));
    grown.count += static_cast<int32_t>(g_kept.size());
}

int fault(const char* where, DWORD code) {
    g_off = true;
    SLOG("grass: exception %#lx %s an update, the lawns stay as the map has them", code, where);
    return -1;
}

int guarded_before(uintptr_t run) {
    __try {
        return before(run);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return fault("before", GetExceptionCode());
    }
}

void guarded_after(uintptr_t run, int drop) {
    __try {
        after(run, drop);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault("after", GetExceptionCode());
    }
}

void __fastcall hk_update(uintptr_t run, const float* camera, float seconds, uint8_t now) {
    // Without a server nothing has gone and nothing lies there.
    const int drop = g_online && !g_off ? guarded_before(run) : -1;
    if (drop <= 0) {
        o_update(run, camera, seconds, now);
        if (drop == 0) guarded_after(run, 0);
        return;
    }
    // An update with the grass switched off drops all it knows of: this time only these. They grow again with the next.
    int32_t* const enable = mem::at<int32_t*>(off::kGrassEnable);
    const int32_t was = *enable;
    *enable = 0;
    o_update(run, camera, seconds, now);
    *enable = was;
    guarded_after(run, drop);
}

void tell(ULONGLONG now) {
    if (now - g_told_at < kTellEveryMs) return;
    static size_t told_pieces = 0;
    static int told_again = 0;
    const size_t pieces = g_cover_now ? g_cover_now->size() : 0;
    if (pieces == told_pieces && g_again == told_again) return;
    g_told_at = now;
    told_pieces = pieces;
    told_again = g_again;
    size_t patches = 0;
    for (const auto& [run, lawn] : g_lawns) patches += lawn.patches.size();
    SLOG("grass: %zu things gone from or lying on the lawns of %zu parts of the map (%zu patches), %d patches planted "
         "again, %d tufts left out",
         pieces, g_lawns.size(), patches, g_again, g_left_out.load(std::memory_order_relaxed));
}

}  // namespace

// Any thread. Called by the stub of grass_stub.asm, which keeps the registers the game counts on.
extern "C" bool sampde_grass_ground(const void* quad, const void* patch, float* point, float* weights) {
    if (!o_ground(quad, patch, point, weights)) return false;
    const Cover* const cover = g_cover.load(std::memory_order_acquire);
    if (!cover || !cover->over(point[0] * 0.01f, point[1] * -0.01f, point[2] * 0.01f)) return true;
    g_left_out.fetch_add(1, std::memory_order_relaxed);
    return false;
}
extern "C" void sampde_grass_ground_stub();

void install() {
    const auto at = [](uintptr_t rva) { return reinterpret_cast<void*>(mem::g_base + rva); };
    if (!hooks::attach("grass: ground", at(off::kFnGrassGround), off::kSigGrassGround,
                       reinterpret_cast<void*>(&sampde_grass_ground_stub), reinterpret_cast<void**>(&o_ground)))
        return;
    hooks::attach("grass: update", at(off::kFnGrassUpdate), off::kSigGrassUpdate, reinterpret_cast<void*>(&hk_update),
                  reinterpret_cast<void**>(&o_update));
}

void update() {
    if (g_off || !o_update) return;
    g_online = true;
    const ULONGLONG now = GetTickCount64();
    for (auto it = g_cover_old.begin(); it != g_cover_old.end();)
        it = now - it->second > kKeepMs ? g_cover_old.erase(it) : it + 1;
    bool fewer = false;
    for (auto it = g_lawns.begin(); it != g_lawns.end();) {
        const bool over = now - it->second.seen > kLawnGoneMs;
        fewer |= over;
        it = over ? g_lawns.erase(it) : std::next(it);
    }
    if (fewer) count_cells();
    if (g_go_on || now - g_looked_at >= kLookEveryMs) look(now, false);
    tell(now);
}

}  // namespace sampde::grass
