#include "game/poses.h"

#include "game/memory.h"
#include "game/offsets.h"

namespace sampde::poses {
namespace {

// samp.dll 0.3.7-R1, 0x102198 and 0x102300: the turn of a bone against the one it hangs on. The numbers of the bones are
// the places in the skeleton, which is SA's here too: 9..13 the left arm from the clavicle to the fingers, 15..19 the
// right one.
struct Turn {
    int bone;
    float q[4];
};
constexpr Turn kCarrying[] = {
    {7, {0.0479f, -0.0628f, 0.5800f, 0.8108f}},
    {9, {-0.6432f, -0.0740f, -0.7482f, -0.1446f}}, {14, {0, 0, 0.1162f, 0.9932f}},
    {19, {0.0002f, 0, 0.1695f, 0.9855f}},          {10, {-0.1306f, 0.5489f, -0.1104f, 0.8182f}},
    {11, {0, 0, -0.6211f, 0.7837f}},               {12, {-0.9869f, -0.0742f, 0.0269f, -0.1409f}},
    {13, {-0.0002f, 0, 0.1695f, 0.9855f}},         {15, {0.6473f, 0.0884f, -0.7404f, -0.1580f}},
    {16, {0.1783f, -0.5778f, -0.0679f, 0.7936f}},  {17, {0, 0, -0.5709f, 0.8210f}},
    {18, {-0.9629f, -0.0369f, -0.0142f, 0.2669f}},
};
constexpr Turn kCuffed[] = {
    {9, {-0.6683f, 0.1805f, -0.7216f, -0.0125f}},  {10, {0.0419f, 0.5284f, 0.0766f, 0.8445f}},
    {11, {-0.0998f, 0.5562f, 0.2921f, 0.7716f}},   {12, {-0.5221f, -0.3865f, -0.4405f, 0.6197f}},
    {13, {-0.0002f, 0, 0.3028f, 0.9531f}},         {15, {0.6402f, -0.1337f, -0.7548f, -0.0510f}},
    {16, {0.0143f, -0.5073f, 0.1135f, 0.8541f}},   {17, {0.1274f, -0.5505f, 0.3303f, 0.7560f}},
    {18, {0.5798f, 0.4646f, -0.2425f, 0.6238f}},
};
constexpr int kBonesOfAPed = 32;

Pose g_own = Pose::none;

}  // namespace

void bend(uintptr_t ped, Pose pose) {
    if (pose == Pose::none) return;
    const uintptr_t actor = mem::field<uintptr_t>(ped, off::kEntityRwObject);
    const uintptr_t clump = actor ? mem::field<uintptr_t>(actor, off::kActorClump) : 0;
    if (!clump || mem::field<int32_t>(clump, off::kClumpNodes) != kBonesOfAPed) return;
    const auto set = [clump](const Turn& t) {
        const uintptr_t frame = mem::field<uintptr_t>(
            clump, off::kClumpFrames + static_cast<uintptr_t>(t.bone) * off::kClumpFrameSize + off::kClumpFramePose);
        if (!frame) return;
        for (int i = 0; i < 4; ++i) mem::field<float>(frame, static_cast<uintptr_t>(i) * 4) = t.q[i];
    };
    if (pose == Pose::cuffed)
        for (const Turn& t : kCuffed) set(t);
    else
        for (const Turn& t : kCarrying) set(t);
}

void set_own(Pose pose) { g_own = pose; }
Pose own() { return g_own; }

}  // namespace sampde::poses
