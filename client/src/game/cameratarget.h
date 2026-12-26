#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// What the camera looks at, for servers that want to know (EnablePlayerCameraTarget): the object, the vehicle, the player
// and the actor in its way, by the rules of samp.dll 0.3.7-R1 (0x4260). /ctd writes it on the screen. Game thread only.
namespace sampde::cameratarget {

// Whether the way from a to b leads into the ball. Not from inside of it, as in SA (CCollision::TestLineSphere, gta_sa.exe
// 0x417470).
inline bool meets(const ped::Vec3& a, const ped::Vec3& b, const ped::Vec3& middle, float radius) {
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, ox = a.x - middle.x, oy = a.y - middle.y, oz = a.z - middle.z;
    const float way = dx * dx + dy * dy + dz * dz, along = ox * dx + oy * dy + oz * dz;
    const float outside = ox * ox + oy * oy + oz * oz - radius * radius, root = along * along - way * outside;
    if (way <= 0 || outside <= 0 || along >= 0 || root <= 0) return false;
    // -along - sqrt(root) <= way: it gets there before b.
    const float left = -along - way;
    return left <= 0 || left * left <= root;
}

struct Note {  // for /ctd
    ped::Vec3 position;
    std::string text;
};

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
void reset();                                // the session is over
void update(net::Session& server);           // every frame among the scripts
const std::vector<Note>& notes();

}  // namespace sampde::cameratarget
