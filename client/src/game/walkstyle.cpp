#include "game/walkstyle.h"

#include <windows.h>

#include <map>
#include <set>
#include <string>

#include "game/gamefiles.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"
#include "log.h"
#include "skinlist.h"

namespace sampde::walkstyle {
namespace {

constexpr ULONGLONG kAfterSpawnMs = 1500;  // the spawn sets the model again: the walk goes on top of it
constexpr int kMostModels = 20000;

struct Applied {
    int model = -1;
    bool cj = false;
};

bool g_cj_walk = false;
bool g_loaded = false;
std::map<int, std::string> g_groups;  // ped model -> its walk (animation group) in peds.ide
std::map<uintptr_t, Applied> g_applied;
ULONGLONG g_local_again_at = 0;

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// DATA\PEDS.IDE: "id, model, txd, type, stats, walk, ..." between "peds" and "end".
void load() {
    if (g_loaded) return;
    g_loaded = true;
    const std::vector<uint8_t> file = gamefiles::read("DATA\\PEDS.IDE");
    const std::string text(file.begin(), file.end());
    bool inside = false;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = trim(text.substr(start, end - start));
        start = end + 1;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line = trim(line.substr(0, hash));
        if (line.empty()) continue;
        if (_stricmp(line.c_str(), "peds") == 0) {
            inside = true;
            continue;
        }
        if (_stricmp(line.c_str(), "end") == 0) {
            inside = false;
            continue;
        }
        if (!inside) continue;
        std::vector<std::string> fields;
        size_t from = 0;
        while (fields.size() < 7) {
            const size_t comma = line.find(',', from);
            fields.push_back(trim(line.substr(from, comma == std::string::npos ? std::string::npos : comma - from)));
            if (comma == std::string::npos) break;
            from = comma + 1;
        }
        if (fields.size() < 6) continue;
        const int model = atoi(fields[0].c_str());
        if (model >= 0 && model < kMostModels && !fields[5].empty() && fields[5].size() < 16) g_groups[model] = fields[5];
    }
    for (const skinlist::Skin& skin : skinlist::kStory) g_groups[skin.id] = skin.walk;
    SLOG("walkstyle: %zu skins with their own walk", g_groups.size());
}

// The game picks the local player's walk every frame (CPlayerPed::ProcessAnimGroups): CJ's, or one for its weapon.
// Without UsePlayerPedAnims two jumps make it pick the skin's own, as SA-MP does; with it the game's code is back.
void own_walks(bool on) {
    static bool jumps = false;
    if (on == jumps) return;
    uint8_t* rocket = &mem::at<uint8_t>(off::kAnimGroupsRocket);
    uint8_t* weapons = &mem::at<uint8_t>(off::kAnimGroupsWeapons);
    bool ok;
    if (on) {
        ok = hooks::patch("walks: past the rocket launcher", rocket, off::kSigAnimGroupsRocket, off::kAnimGroupsRocketJump, 3) &&
             hooks::patch("walks: the skin's own", weapons, off::kSigAnimGroupsWeapons, off::kAnimGroupsWeaponsJump, 3);
    } else {
        ok = hooks::patch("walks: the rocket launcher", rocket, "EB 3A 90 74 37", "\x48\x85\xC0", 3) &&
             hooks::patch("walks: CJ's", weapons, "EB 5D 90 83 F8 02", "\x8D\x47\xFB", 3);
    }
    SLOG("walkstyle: the local player walks %s: %s", on ? "its skin's way" : "CJ's way", ok ? "done" : "not done");
    if (ok) jumps = on;
}

// The walks out of other files than ped.ifp: the file has to be there first.
const char* file_of(const std::string& group) { return _stricmp(group.c_str(), "skate") == 0 ? "SKATE" : nullptr; }

}  // namespace

void configure(bool cj_walk) {
    if (cj_walk != g_cj_walk) g_applied.clear();
    g_cj_walk = cj_walk;
    SLOG("walkstyle: %s", cj_walk ? "every skin walks like CJ (UsePlayerPedAnims)" : "every skin walks its own way");
    own_walks(!cj_walk);
}

void respawned() { g_local_again_at = GetTickCount64() + kAfterSpawnMs; }

void update(const std::vector<uintptr_t>& peds) {
    load();
    // Let the game select its jetpack animation group while the local player flies.
    // The ordinary skin-walk patches skip that choice and can replace the flying pose with a run.
    const uintptr_t local = ped::local();
    own_walks(!g_cj_walk && !(local && ped::task_running(local, off::kTaskJetpack)));
    if (g_local_again_at && GetTickCount64() >= g_local_again_at) {
        g_local_again_at = 0;
        g_applied.erase(ped::local());
    }
    const std::set<uintptr_t> now(peds.begin(), peds.end());
    for (auto it = g_applied.begin(); it != g_applied.end();) it = now.count(it->first) ? std::next(it) : g_applied.erase(it);
    for (const uintptr_t ped : peds) {
        if (!ped) continue;
        const int model = mem::field<int16_t>(ped, off::kEntityModel);
        Applied& a = g_applied[ped];
        if (a.model == model && a.cj == g_cj_walk) continue;
        std::string group = "player";
        if (!g_cj_walk) {
            const auto it = g_groups.find(model);
            if (it == g_groups.end()) {  // not a ped of peds.ide: it keeps what it has
                a = {model, g_cj_walk};
                continue;
            }
            group = it->second;
        }
        if (const char* file = file_of(group)) {
            if (!native::animations_exist(file)) {
                group = "man";
            } else if (!native::animations_loaded(file)) {
                native::request_animations(file);
                continue;  // again in the next frame
            }
        }
        const int32_t handle = ped::handle_of(ped);
        if (handle < 0) continue;
        native::Command(0x0245).i(handle).s(group.c_str()).run();  // set_anim_group_for_char
        a = {model, g_cj_walk};
        static std::set<int> told;
        if (told.size() < 300 && told.insert(model).second) SLOG("walkstyle: skin %d walks as '%s'", model, group.c_str());
    }
}

bool woman(uintptr_t ped) {
    load();
    const auto it = g_groups.find(mem::field<int16_t>(ped, off::kEntityModel));
    return it != g_groups.end() && it->second.find("woman") != std::string::npos;
}

void reset() {
    g_applied.clear();
    g_local_again_at = 0;
}

}  // namespace sampde::walkstyle
