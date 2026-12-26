#include "game/worn.h"

#include <array>
#include <map>

#include "game/materials.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/rotation.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::worn {
namespace {

namespace msg = net::msg;

constexpr int kSlots = 10;
constexpr int kHand = kSlots, kPlaces = kSlots + 1;  // and the place for what it holds
constexpr int kTriesPerFrame = 4;
constexpr int kNotReadyTries = 40;  // tries while a ped has no skeleton yet, one in kRetryFrames
constexpr int kRetryFrames = 15;

// SA's ped nodes (CPed::m_apBones, as samp.dll takes them) by the bones of this game's skeletons, which are SA's.
constexpr const char* kBones[19] = {nullptr,     "Spine1",   "Head",      "L_UpperArm", "R_UpperArm",       "L_Hand",
                                    "R_Hand",    "L_Thigh",  "R_Thigh",   "L_Foot",     "R_Foot",           "R_Calf",
                                    "L_Calf",    "L_ForeArm", "R_ForeArm", "Bip01_L_Clavicle", "Bip01_R_Clavicle",
                                    "Neck",      "Jaw"};

struct Slot {
    bool on = false, failed = false;
    materials::Wearing what;
    materials::Worn worn;
    int tries = 0, wait = 0;
    msg::AttachedObject told;
};
std::map<int, std::array<Slot, kPlaces>> g_players;  // by the server's id
bool g_reset = false;
int g_me = -1;  // our player's id

rot::Worn place_of(const msg::AttachedObject& m) {
    const float offset[3] = {m.offset.x, m.offset.y, m.offset.z}, degrees[3] = {m.rot.x, m.rot.y, m.rot.z},
                scale[3] = {m.scale.x, m.scale.y, m.scale.z};
    return rot::worn_on_bone(offset, degrees, scale);
}

Slot* own(int slot) {
    const auto it = g_players.find(g_me);
    if (slot < 0 || slot >= kSlots || it == g_players.end()) return nullptr;
    Slot& s = it->second[static_cast<size_t>(slot)];
    return s.on ? &s : nullptr;
}

void take_off_all(std::array<Slot, kPlaces>& slots) {
    for (Slot& s : slots) materials::take_off(s.worn);
}

}  // namespace

bool on_rpc(uint8_t id, const net::BitStream& data) {
    if (id != msg::AttachedObject::kId) return false;
    net::BitStream in = data;
    msg::AttachedObject m;
    if (!m.read(in) || m.index >= kSlots) return true;
    Slot& s = g_players[m.player][m.index];
    materials::take_off(s.worn);
    s = Slot{};
    if (!m.create) return true;
    if (m.bone < 1 || m.bone > 18) {
        SLOG("worn: player %u slot %u: no bone %u", m.player, m.index, m.bone);
        return true;
    }
    s.on = true;
    s.what.model = static_cast<int>(m.model);
    s.what.bone = kBones[m.bone];
    s.what.place = place_of(m);
    s.told = m;
    return true;
}

bool look(int slot, msg::AttachedObject& out) {
    const Slot* s = own(slot);
    if (s) out = s->told;
    return s != nullptr;
}

void edit(int slot, const msg::AttachedObject& changed) {
    Slot* s = own(slot);
    if (!s) return;
    s->told.offset = changed.offset, s->told.rot = changed.rot, s->told.scale = changed.scale;
    s->what.place = place_of(s->told);
    materials::put(s->worn, s->what.place);
}

bool where(int slot, ped::Vec3& at, ped::Vec3 (&bone)[3], ped::Vec3 (&itself)[3]) {
    const Slot* s = own(slot);
    rot::Quat turn;
    float place[3];
    if (!s || !materials::where(s->worn, turn, place)) return false;
    at = {place[0] / 100, -place[1] / 100, place[2] / 100};
    rot::unreal_axes(turn, itself);
    rot::unreal_axes(rot::normalized(rot::product(turn, rot::conjugate(s->what.place.rotation))), bone);
    return true;
}

void hold(int player, const acting::Thing* thing) {
    Slot& s = g_players[player][kHand];
    materials::take_off(s.worn);
    s = Slot{};
    if (!thing) return;
    s.on = true;
    s.what.model = thing->model;
    s.what.bone = "R_Hand";
    const float offset[3] = {thing->x, thing->y, thing->z}, none[3] = {}, whole[3] = {1, 1, 1};
    s.what.place = rot::worn_on_bone(offset, none, whole);
}

void update(int me, PlayerHandle handle_of) {
    g_me = me;
    if (g_reset) {
        g_reset = false;
        for (auto& [id, slots] : g_players) take_off_all(slots);
        g_players.clear();
    }
    int tried = 0;
    for (auto& [player, slots] : g_players) {
        uintptr_t actor = 0;
        bool looked = false;
        for (int i = 0; i < kPlaces; ++i) {
            Slot& s = slots[i];
            if (!s.on || s.failed) continue;
            if (!looked) {
                looked = true;
                const int32_t handle = player == me || player == kOwn ? ped::handle_of(ped::local()) : handle_of ? handle_of(player) : -1;
                const uintptr_t p = handle >= 0 ? ped::from_handle(handle) : 0;
                actor = p ? mem::field<uintptr_t>(p, off::kEntityRwObject) : 0;
            }
            if (!actor) break;  // not here: it goes on when the ped comes
            if (ue::same(s.worn.actor, actor) && ue::there(s.worn.mesh)) continue;
            if (s.wait > 0) {
                --s.wait;
                continue;
            }
            if (tried >= kTriesPerFrame) return;
            ++tried;
            const materials::Result r = materials::wear(actor, s.what, s.worn);
            if (r == materials::Result::done || r == materials::Result::waiting) {
                if (r == materials::Result::done) s.tries = 0;
            } else if (r == materials::Result::not_ready && ++s.tries <= kNotReadyTries) {
                s.wait = kRetryFrames;
            } else {
                s.failed = true;
                SLOG("worn: player %d slot %d: model %d does not go on %s", player, i, s.what.model, s.what.bone.c_str());
            }
        }
    }
}

void gone(int player) {
    auto it = g_players.find(player);
    if (it == g_players.end()) return;
    take_off_all(it->second);
    g_players.erase(it);
}

void reset() { g_reset = true; }

}  // namespace sampde::worn
