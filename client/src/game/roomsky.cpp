#include "game/roomsky.h"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "game/camera.h"
#include "game/materials.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"
#include "ui/png.h"
#include "ui/txd.h"

namespace sampde::roomsky {
namespace {

using mem::at;
using ped::Vec3;

// CClouds::RenderSkyPolys: height over distance where one colour ends and the next begins.
constexpr float kTop = 0.5f, kHorizon = 0.0f, kSea = -0.1f, kBelow = -0.3f;
// and the rows of the picture where that is
constexpr float kTopRow = 4, kHorizonRow = 196, kSeaRow = 204, kBelowRow = 252;

constexpr float kFromHeight = 25.0f, kOverHeight = 80.0f;  // up there the grey turns into the horizon's colour
constexpr float kRadius = 5000.0f;   // metres
constexpr float kOffCentre = 200.0f;  // so far from its middle the view may be: two degrees
constexpr float kBright = 3.555f;     // 1 over the exposure of rooms (roomlight.cpp)
constexpr int kSides = 64;
constexpr ULONGLONG kLookMs = 250;
constexpr int kTries = 3;
constexpr int kFoggy = 9, kSandstorm = 19;  // eWeatherType

struct {
    ue::Ref actor;
    materials::Backdrop shell;
    Vec3 centre;
    Colours shown;
    bool coloured = false;
    ULONGLONG next = 0;
    int failed = 0;
} g_sky;

uint8_t between(uint8_t a, uint8_t b, float t) {
    return static_cast<uint8_t>(std::lround(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t));
}

Colour between(const Colour& a, const Colour& b, float t) { return {between(a.r, b.r, t), between(a.g, b.g, t), between(a.b, b.b, t)}; }

bool g_unknown = false;  // the game keeps its colours elsewhere

Colours look(const Vec3& eye) {
    const float hour = static_cast<float>(at<uint8_t>(off::kClockHours)) + static_cast<float>(at<uint8_t>(off::kClockMinutes)) / 60.0f;
    const int weather = at<int16_t>(off::kWeatherNew);
    return colours(&at<uint16_t>(off::kSkyColours), hour, eye.z, weather == kFoggy || weather == kSandstorm);
}

bool far_off(const Vec3& a, const Vec3& b) {
    return std::hypot(std::hypot(a.x - b.x, a.y - b.y), a.z - b.z) > kOffCentre;
}

}  // namespace

Colours colours(const uint16_t* now, float hour, float height, bool foggy) {
    // CTimeCycle::CalcColoursForPoint: the grey below the horizon by the hour
    constexpr float kHours[] = {0, 5, 6, 7, 12, 19, 20, 22, 24};
    constexpr float kGrey[] = {30, 30, 30, 50, 60, 60, 50, 35, 30};
    const auto colour = [](const uint16_t* c) {
        return Colour{static_cast<uint8_t>(std::min<uint16_t>(c[0], 255)), static_cast<uint8_t>(std::min<uint16_t>(c[1], 255)),
                      static_cast<uint8_t>(std::min<uint16_t>(c[2], 255))};
    };
    hour = std::clamp(hour, 0.0f, 23.999f);
    int i = 0;
    while (hour >= kHours[i + 1]) ++i;
    const float t = (hour - kHours[i]) / (kHours[i + 1] - kHours[i]);
    const auto grey = static_cast<uint8_t>(kGrey[i] + (kGrey[i + 1] - kGrey[i]) * t);
    Colours c{colour(now), colour(now + 3), {grey, grey, grey}};
    const float up = foggy ? 1.0f : std::clamp((height - kFromHeight) / kOverHeight, 0.0f, 1.0f);
    c.below = between(c.below, c.horizon, up);
    return c;
}

Colour row(const Colours& c, int y) {
    const float v = static_cast<float>(y) + 0.5f;
    if (v <= kTopRow) return c.top;
    if (v < kHorizonRow) return between(c.top, c.horizon, (v - kTopRow) / (kHorizonRow - kTopRow));
    if (v <= kSeaRow) return c.horizon;
    if (v < kBelowRow) return between(c.horizon, c.below, (v - kSeaRow) / (kBelowRow - kSeaRow));
    return c.below;
}

pictures::Picture picture(const Colours& c) {
    txd::Image image;
    image.width = 4;
    image.height = kRows;
    image.pitch = 16;
    for (int y = 0; y < kRows; ++y) {
        const Colour p = row(c, y);
        for (int x = 0; x < image.width; ++x) image.data.insert(image.data.end(), {p.b, p.g, p.r, 255});
    }
    return {png::encode(image), false, image.width, image.height};
}

// Flat above and below, straight walls between: along them the colours change evenly with the slope, as in SA.
runmesh::Mesh shell(float metres) {
    runmesh::Mesh mesh;
    mesh.name = "sky";
    runmesh::Section& s = mesh.sections.emplace_back();
    const float r = metres * 100.0f;
    const auto corner = [&](float x, float y, float slope, float v) {
        s.vertices.push_back({x * r, y * r, slope * r});
        s.uvs.push_back({0.5f, v / kRows});
    };
    constexpr float kSlopes[] = {kTop, kHorizon, kSea, kBelow}, kAt[] = {kTopRow, kHorizonRow, kSeaRow, kBelowRow};
    for (int side = 0; side < kSides; ++side) {
        const float turn = 6.2831853f * static_cast<float>(side) / kSides;
        for (int i = 0; i < 4; ++i) corner(std::cos(turn), std::sin(turn), kSlopes[i], kAt[i]);
    }
    const int32_t top = kSides * 4, bottom = top + 1;
    corner(0, 0, kTop, kTopRow);
    corner(0, 0, kBelow, kBelowRow);
    for (int side = 0; side < kSides; ++side) {
        const int32_t a = side * 4, b = (side + 1) % kSides * 4;
        for (int32_t i = 0; i < 3; ++i) s.triangles.insert(s.triangles.end(), {a + i, b + i, a + i + 1, b + i, b + i + 1, a + i + 1});
        s.triangles.insert(s.triangles.end(), {top, b, a, bottom, a + 3, b + 3});
    }
    return mesh;
}

void install() {
    g_unknown = !hooks::check("the colours of the sky", &at<uint8_t>(off::kSkyColoursRead), off::kSigSkyColoursRead);
}

void hang(uintptr_t actor) {
    if (ue::same(g_sky.actor, actor)) return;
    if (!actor && ue::there(g_sky.actor)) materials::take_off(g_sky.shell);
    g_sky = {};
    g_sky.actor = ue::ref_to(actor);
}

void update() {
    if (g_unknown || !g_sky.actor.object || g_sky.failed >= kTries) return;
    const ULONGLONG now = GetTickCount64();
    const Vec3 eye = camera::position();
    const bool there = g_sky.shell.mesh.object && !far_off(eye, g_sky.centre);
    if (there && now < g_sky.next) return;
    g_sky.next = now + kLookMs;
    if (!ue::there(g_sky.actor)) {
        g_sky = {};
        return;
    }
    const uintptr_t level = ue::outer_of(g_sky.actor.object);
    if (!level || !(mem::field<uint8_t>(level, off::kLevelFlags) & off::kLevelVisible)) return;
    if (!there || !ue::there(g_sky.shell.mesh)) {
        materials::take_off(g_sky.shell);
        g_sky.coloured = false;
        g_sky.centre = eye;
        static const runmesh::Mesh mesh = shell(kRadius);
        const float middle[3] = {eye.x * 100.0f, -eye.y * 100.0f, eye.z * 100.0f};
        if (!materials::hang(g_sky.actor.object, mesh, middle, g_sky.shell)) {
            if (++g_sky.failed == kTries) SLOG("roomsky: no sky behind the server's interiors");
            return;
        }
    }
    const Colours c = look(eye);
    if (g_sky.coloured && c == g_sky.shown) return;
    if (!materials::shine(g_sky.shell, picture(c), kBright)) {
        if (++g_sky.failed == kTries) SLOG("roomsky: the sky behind the server's interiors has no colours");
        return;
    }
    static int told = 0;
    if (!g_sky.coloured && ++told <= 20)
        SLOG("roomsky: the sky behind the interior: %d %d %d down to %d %d %d, below %d %d %d", c.top.r, c.top.g, c.top.b,
             c.horizon.r, c.horizon.g, c.horizon.b, c.below.r, c.below.g, c.below.b);
    g_sky.coloured = true;
    g_sky.shown = c;
}

}  // namespace sampde::roomsky
