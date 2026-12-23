#include "game/route.h"

#include <windows.h>

#include <cstring>

#include "debuglog.h"
#include "game/blip.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/radar.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::route {
namespace {

using RouteFn = void(__fastcall*)();
RouteFn o_route = nullptr;

Choice g_choice;
Pace g_pace;
Choice::Way g_way = Choice::Way::kNone;
ped::Vec3 g_to;

float ms_since(const LARGE_INTEGER& start) {
    static const LARGE_INTEGER frequency = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<float>(static_cast<double>(now.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart));
}

// As the game does it when the player puts the own mark elsewhere. Without it the nodes of the roads near the new goal
// are not asked for, and the line ends at the last road that is loaded.
void start_anew(uintptr_t actor) {
    mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnClearRoute)(actor);
    mem::at<float>(off::kRouteReach) = 350.0f;
    mem::at<ped::Vec3>(off::kRouteDirection) = {};
    mem::at<uint8_t>(off::kRouteWide) = 0;
    g_pace.at_once();
}

bool direction_known() {
    const ped::Vec3& d = mem::at<ped::Vec3>(off::kRouteDirection);
    return d.x != 0.0f || d.y != 0.0f || d.z != 0.0f;
}

void tell(Choice::Way way, int points, float took) {
    static int told = 0;
    const char* to = way == Choice::Way::kOwn ? "the player's mark" : "the server's checkpoint";
    DLOG("route: to %s, %d points, %.1f ms", to, points, took);
    if (told >= 20 || (told >= 5 && took < 8.0f)) return;
    ++told;
    SLOG("route: the way to %s: %d points, searched in %.1f ms", to, points, took);
}

// Every frame, when the blips are drawn. The game sees the one mark the way is to lead to as the player's own.
void __fastcall hk_route() {
    const uintptr_t game = mem::at<uintptr_t>(off::kGameInstance);
    const uintptr_t actor = game ? mem::field<uintptr_t>(game, off::kGameRadar) : 0;
    if (!actor) return o_route();

    uint8_t* const own = blip::own_mark();
    uint8_t* const goal = blip::of(radar::goal_blip());
    const uint64_t now = GetTickCount64();
    const Choice::Way way = g_choice.look(own ? &blip::place(own) : nullptr, goal ? &blip::place(goal) : nullptr, now);
    if (way == Choice::Way::kNone) {
        g_way = way;
        return o_route();  // it takes the line away
    }
    const ped::Vec3 to = blip::place(way == Choice::Way::kOwn ? own : goal);
    if (way != g_way || apart(to, g_to) > (way == Choice::Way::kOwn ? 1.0f : Choice::kOther)) start_anew(actor);
    g_way = way;
    g_to = to;

    const auto& line = mem::field<ue::Array<ped::Vec3>>(actor, off::kRadarRoute);
    const bool stays = line.count > 0 && apart(line.data[0], {to.x * 100.0f, -to.y * 100.0f, to.z * 100.0f}) < 300.0f &&
                       mem::field<float>(actor, off::kRadarRouteOff) < 1000.0f;
    if (!stays && !g_pace.may(now)) return;  // the line there is stays as it is until then

    uint8_t* const both[2] = {own, goal};
    uint8_t kept[2][2] = {};
    for (int i = 0; i < 2; ++i)
        if (both[i]) memcpy(kept[i], both[i] + off::kBlipFlags, 2);
    if (way == Choice::Way::kGoal) {
        if (own) own[off::kBlipKind] &= static_cast<uint8_t>(~off::kBlipOwnMark);
        goal[off::kBlipFlags] &= static_cast<uint8_t>(~off::kBlipShortRange);
        goal[off::kBlipKind] |= off::kBlipOwnMark;
    }
    LARGE_INTEGER start;
    QueryPerformanceCounter(&start);
    o_route();
    const float took = ms_since(start);
    for (int i = 1; i >= 0; --i)
        if (both[i]) memcpy(both[i] + off::kBlipFlags, kept[i], 2);

    // Without a direction it has not searched yet: the nodes are on their way.
    if (stays || !direction_known()) return;
    g_pace.searched(now, took, line.count > 1);
    tell(way, line.count, took);
}

}  // namespace

bool install() {
    static_assert(off::kBlipKind == off::kBlipFlags + 1);
    const bool fits = hooks::check("route: start anew", &mem::at<uint8_t>(off::kFnClearRoute), off::kSigClearRoute);
    const bool to_goal = fits && hooks::attach("route: the way", &mem::at<uint8_t>(off::kFnRoute), off::kSigRoute,
                                               reinterpret_cast<void*>(&hk_route), reinterpret_cast<void**>(&o_route));
    const bool on_foot = to_goal && hooks::patch("route: on foot", &mem::at<uint8_t>(off::kRouteOnFoot),
                                                 off::kSigRouteOnFoot, off::kRouteOnFootOwn, 2);
    SLOG("route: to the server's checkpoint %s, on foot %s", to_goal ? "yes" : "no", on_foot ? "yes" : "no");
    return to_goal && on_foot;
}

}  // namespace sampde::route
