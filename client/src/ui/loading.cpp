#include "ui/loading.h"

#include <windows.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cwchar>
#include <string>

#include "../res/resource.h"
#include "config.h"
#include "log.h"
#include "ui/assets.h"
#include "ui/curtain.h"
#include "ui/dialog.h"
#include "ui/theme.h"

namespace sampde::loading {
namespace {

enum Stage : int { kOff, kEngine, kData, kWorld, kScene, kConnect, kJoin, kFadeOut };
constexpr int kSteps = kFadeOut - kEngine;

std::atomic<int> g_stage{kOff};
std::atomic<bool> g_joined{false};

constexpr double kMinWait = 1.0;       // the picture may still be the old one right after the start
constexpr double kStableTime = 0.4;    // the picture has to stay visible this long
constexpr double kBootTimeout = 60.0;  // then get out of the way: the game may be asking something
constexpr double kWorldTimeout = 90.0;
constexpr double kNetTimeout = 12.0;   // a silent server: the rest of the waiting is done in the world
constexpr double kSettleTime = 0.5;    // after the join, for the camera and the first dialogs of the server
constexpr double kPlaceTime = 4.0;     // and at most this for the place it puts the player at, see game/arrival.h
constexpr double kFadeTime = 0.6;

// The loading pictures of the Definitive Edition, 2048 x 1024, shown at 16 : 9. Their characters stand on the right.
constexpr const char* kPictures[] = {"T_SA-LOADING-6_BC", "T_SA-LOADING-7_BC", "T_SA-LOADING-5_BC", "T_SA-LOADING-1_BC",
                                     "T_SA-LOADING-2_BC"};
constexpr int kPictureCount = static_cast<int>(sizeof(kPictures) / sizeof(kPictures[0]));
constexpr double kPictureTime = 7.0, kPictureFade = 1.2;

// The whole logo of the game with its plate "The Definitive Edition", and where it lies in its texture.
constexpr const char* kLogo = "SanAndreas/UI/Materials/T_UI_Logo_SA_TDE_BC";
constexpr float kLogoX0 = 50 / 1024.0f, kLogoY0 = 3 / 1024.0f, kLogoX1 = 975 / 1024.0f;
// Our plate "SA-MP" goes on below that one. It is drawn in the pixels of the same texture.
constexpr float kPlateX0 = 165 / 1024.0f, kPlateY0 = 965 / 1024.0f, kPlateX1 = 883 / 1024.0f, kPlateY1 = 1117 / 1024.0f;
constexpr float kLogoY1 = 1113 / 1024.0f;  // where the plate ends

// Render thread state.
struct Picture {
    overlay::Texture texture;
    double shown_at = 0;
    int number = 0;
};
Picture g_now, g_before;
overlay::Texture g_logo, g_plate;
constexpr int kMakers = 4;
overlay::Texture g_makers[kMakers];  // the row of logos: Unreal Engine, NVIDIA, open.mp, null/code
int g_seen = kOff;                 // the stage of the last frame
double g_started[kSteps] = {};     // when each step began
double g_took[kSteps] = {};        // seconds, for the finished ones
float g_usual[kSteps] = {6.3f, 4.0f, 0.4f, 1.6f, 0.4f, 1.0f};  // what they take, learnt from the last start
double g_first_frame = 0;
double g_visible_since = 0;
double g_joined_at = 0;
double g_fade_at = 0;
float g_progress = 0;
bool g_loaded = false;

void advance(int to) {
    int stage = g_stage;
    while (stage != kOff && stage < to && !g_stage.compare_exchange_weak(stage, to)) {
    }
}

ImTextureID id_of(const overlay::Texture& t) { return reinterpret_cast<ImTextureID>(t.view); }

double process_age() {
    FILETIME created, unused, now;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &unused, &unused, &unused)) return 0;
    GetSystemTimeAsFileTime(&now);
    auto ticks = [](const FILETIME& t) { return static_cast<uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime; };
    return static_cast<double>(ticks(now) - ticks(created)) / 1e7;
}

// How long the steps took the last time, so that the bar moves evenly. Kept next to the client.
std::wstring times_file() { return data_dir().empty() ? std::wstring() : data_dir() + L"\\samp-de.loading.ini"; }

void read_times() {
    const std::wstring path = times_file();
    if (path.empty()) return;
    for (int i = 0; i < kSteps; ++i) {
        wchar_t value[32];
        GetPrivateProfileStringW(L"seconds", (L"step" + std::to_wstring(i + 1)).c_str(), L"", value, 32, path.c_str());
        const double s = wcstod(value, nullptr);
        if (s > 0.05 && s < 120) g_usual[i] = static_cast<float>(s);
    }
}

void write_times() {
    const std::wstring path = times_file();
    if (path.empty()) return;
    for (int i = 0; i < kSteps; ++i) {
        if (g_took[i] <= 0) continue;
        wchar_t value[32];
        swprintf_s(value, L"%.2f", std::max(0.1, g_took[i]));
        WritePrivateProfileStringW(L"seconds", (L"step" + std::to_wstring(i + 1)).c_str(), value, path.c_str());
    }
}

overlay::Texture load_picture(const std::string& path) {
    txd::Image image;
    return assets::picture(path, image) ? overlay::create_texture(image, true) : overlay::Texture();
}

overlay::Texture load_background(int number) {
    return load_picture(std::string("SanAndreas/UI/Textures/Loading/") + kPictures[number]);
}

void load(double now) {
    g_loaded = true;
    g_first_frame = now;
    g_started[0] = now - process_age();
    read_times();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    g_now.number = static_cast<int>(t.QuadPart / 1000 % kPictureCount);
    g_now.texture = load_background(g_now.number);
    g_now.shown_at = now;
    g_logo = load_picture(kLogo);
    g_plate = overlay::load_texture(IDR_PLATE);
    g_makers[0] = overlay::load_texture(IDR_UNREAL);
    g_makers[1] = overlay::load_texture(IDR_NVIDIA);
    g_makers[2] = overlay::load_texture(IDR_OPENMP);
    g_makers[3] = overlay::load_texture(IDR_NULLCODE);
    SLOG("loading: picture %d %s, the game's logo %s", g_now.number + 1, g_now.texture.view ? "ready" : "missing",
         g_logo.view ? "ready" : "missing");
}

void unload() {
    for (overlay::Texture* t : {&g_now.texture, &g_before.texture, &g_logo, &g_plate}) overlay::free_texture(*t);
    for (overlay::Texture& t : g_makers) overlay::free_texture(t);
}

// A picture over the whole screen, moving in slowly. The characters stand on its right side and are kept there, so that
// the middle stays free for the logo.
void draw_picture(const overlay::Frame& f, const Picture& p, float alpha) {
    if (!p.texture.view || alpha <= 0) return;
    const float zoom = 1.14f + 0.006f * static_cast<float>(f.time - p.shown_at);
    const float h = std::max(f.height, f.width * 9.0f / 16.0f) * zoom;
    const float w = h * 16.0f / 9.0f;
    const float x = std::clamp(0.83f * f.width - 0.74f * w, f.width - w, 0.0f), y = (f.height - h) * 0.42f;
    f.draw->AddImage(id_of(p.texture), ImVec2(x, y), ImVec2(x + w, y + h), ImVec2(0, 0), ImVec2(1, 1),
                     theme::fade(theme::kWhite, alpha));
}

void draw_background(const overlay::Frame& f, float alpha) {
    if (f.time - g_now.shown_at > kPictureTime && g_now.texture.view && g_stage != kFadeOut) {
        Picture next;
        next.number = (g_now.number + 1) % kPictureCount;
        next.texture = load_background(next.number);
        next.shown_at = f.time;
        if (next.texture.view) {
            overlay::free_texture(g_before.texture);
            g_before = g_now;
            g_now = next;
        } else {
            g_now.shown_at = f.time - 1;  // asked again a little later
        }
    }
    const float in = g_before.texture.view ? static_cast<float>((f.time - g_now.shown_at) / kPictureFade) : 1.0f;
    if (in < 1.0f) draw_picture(f, g_before, alpha);
    draw_picture(f, g_now, alpha * theme::ease(in));
}

// The places SA-MP gave them: the logo in the middle, a small bar on the left below, the row of logos on the right.
void draw_front(const overlay::Frame& f, float alpha) {
    const float s = f.scale;
    const ImU32 white = theme::fade(theme::kWhite, alpha), none = IM_COL32(0, 0, 0, 0);
    const ImU32 dim = theme::fade(IM_COL32(0, 0, 0, 105), alpha), dark = theme::fade(IM_COL32(0, 0, 0, 190), alpha);
    f.draw->AddRectFilled(ImVec2(0, 0), ImVec2(f.width, f.height), dim);
    f.draw->AddRectFilledMultiColor(ImVec2(0, f.height * 0.6f), ImVec2(f.width, f.height), none, none, dark, dark);

    if (g_logo.view) {
        const float side = std::min(520 * s, f.width * 0.7f);
        const ImVec2 a(std::round(f.width * 0.5f - (kLogoX0 + kLogoX1) / 2 * side),
                       std::round(f.height * 0.455f - (kLogoY0 + kLogoY1) / 2 * side));
        f.draw->AddImage(id_of(g_logo), a, ImVec2(a.x + side, a.y + side), ImVec2(0, 0), ImVec2(1, 1), white);
        if (g_plate.view) f.draw->AddImage(id_of(g_plate), ImVec2(a.x + kPlateX0 * side, a.y + kPlateY0 * side),
                                           ImVec2(a.x + kPlateX1 * side, a.y + kPlateY1 * side), ImVec2(0, 0), ImVec2(1, 1), white);
    }

    const float edge = std::round(std::max(f.width * 0.05f, 24 * s)), middle = std::round(f.height - 84 * s);
    const float bar_w = std::round(std::min(300 * s, f.width * 0.25f)), bar_h = std::max(4.0f, std::round(7 * s));
    const ImVec2 bar(edge, std::round(middle - bar_h / 2));
    f.draw->AddRectFilled(bar, ImVec2(bar.x + bar_w, bar.y + bar_h), theme::fade(IM_COL32(120, 120, 120, 130), alpha));
    // In the gold of the plates.
    const ImU32 gold = theme::fade(IM_COL32(184, 150, 90, 255), alpha), bright = theme::fade(IM_COL32(240, 226, 174, 255), alpha);
    f.draw->AddRectFilledMultiColor(bar, ImVec2(bar.x + std::round(bar_w * g_progress), bar.y + bar_h), gold, bright, bright, gold);

    // Heights that make them look equally heavy; null/code smaller, close beside open.mp.
    constexpr float kHeights[kMakers] = {66, 46, 70, 38}, kGaps[kMakers] = {0, 52, 52, 26};
    float total = 0;
    bool first = true;
    for (int i = 0; i < kMakers; ++i) {
        const overlay::Texture& t = g_makers[i];
        if (!t.view) continue;
        total += (first ? 0 : kGaps[i]) + kHeights[i] * static_cast<float>(t.width) / static_cast<float>(t.height);
        first = false;
    }
    const float k = std::min(s, (f.width - 2 * edge - bar_w - 48 * s) / std::max(total, 1.0f));
    float x = f.width - edge - total * k;
    first = true;
    for (int i = 0; i < kMakers; ++i) {
        const overlay::Texture& t = g_makers[i];
        if (!t.view) continue;
        if (!first) x += kGaps[i] * k;
        first = false;
        const float h = std::round(kHeights[i] * k);
        const float w = std::round(h * static_cast<float>(t.width) / static_cast<float>(t.height));
        const ImVec2 a(std::round(x), std::round(middle - h / 2));
        f.draw->AddImage(id_of(t), a, ImVec2(a.x + w, a.y + h), ImVec2(0, 0), ImVec2(1, 1), white);
        x += w;
    }
}

// 0..1 of a step that usually takes that long: nearly full by then, never full by itself.
float part_of(double elapsed, float usual) {
    const float t = static_cast<float>(elapsed) / std::max(usual, 0.2f);
    return t < 0.8f ? std::max(0.0f, t) : 1.0f - 0.2f * std::exp(-(t - 0.8f) / 0.4f);
}

// What the render thread can tell by itself: is the world on the screen, has it been too long.
int follow(const overlay::Frame& f, int stage) {
    while (g_seen < stage) {  // a step may have come and gone between two frames
        if (g_seen >= kEngine && g_seen < kFadeOut) g_took[g_seen - kEngine] = f.time - g_started[g_seen - kEngine];
        ++g_seen;
        if (g_seen > kEngine && g_seen < kFadeOut) g_started[g_seen - kEngine] = f.time;
    }
    const double in_stage = stage >= kEngine && stage < kFadeOut ? f.time - g_started[stage - kEngine] : 0;
    if (stage == kScene) {
        if (!f.game_visible) g_visible_since = 0;
        else if (g_visible_since == 0) g_visible_since = f.time;
        const bool visible = g_visible_since != 0 && f.time - g_visible_since >= kStableTime && in_stage >= kMinWait;
        if (visible || in_stage >= kWorldTimeout) {
            SLOG("loading: %s %.1f s after the script started, %.1f s in total",
                 visible ? "the world is visible" : "gave up waiting for a picture", in_stage, f.time - g_started[0]);
            advance(kConnect);
        }
    } else if (stage < kScene && f.time - g_first_frame >= kBootTimeout) {
        SLOG("loading: the game did not start in %.0f s, hiding the loading screen", kBootTimeout);
        advance(kFadeOut);
    } else if (stage == kConnect || stage == kJoin) {
        if (g_joined && g_joined_at == 0) g_joined_at = f.time;
        const double joined = g_joined_at != 0 ? f.time - g_joined_at : 0;
        const bool in = joined >= kSettleTime && (!curtain::closed() || dialog::is_open() || joined >= kPlaceTime);
        if (in || f.time - g_started[kConnect - kEngine] >= kNetTimeout) {
            SLOG("loading: %s, %.1f s in total", in ? "on the server" : "the server does not answer yet, into the world",
                 f.time - g_started[0]);
            advance(kFadeOut);
        }
    }
    return g_stage;
}

}  // namespace

void enable() { g_stage = kEngine; }

void engine_ready() { advance(kData); }
void world_started() { advance(kWorld); }
void script_ready() { advance(kScene); }

void network(Net state) {
    if (g_stage < kConnect) return;
    switch (state) {
    case Net::Connecting: break;
    case Net::Joining: advance(kJoin); break;
    case Net::Joined:
        advance(kJoin);
        g_joined = true;
        break;
    case Net::Failed: advance(kFadeOut); break;
    }
}

bool scene_ready() {
    const int stage = g_stage;
    return stage == kOff || stage >= kConnect || !overlay::active();
}

bool finished() {
    const int stage = g_stage;
    return stage == kOff || stage == kFadeOut || !overlay::active();
}

bool covering() {
    const int stage = g_stage;
    return stage != kOff && stage != kFadeOut;
}

bool wants_visibility() { return g_stage == kScene; }

void draw(const overlay::Frame& f) {
    int stage = g_stage;
    if (stage == kOff) return;
    if (!g_loaded) load(f.time);
    stage = follow(f, stage);

    float alpha = theme::ease(static_cast<float>((f.time - g_first_frame) / 0.4));
    float cover = 1.0f;
    if (stage == kFadeOut) {
        if (g_fade_at == 0) {
            g_fade_at = f.time;
            write_times();
        }
        cover = 1.0f - static_cast<float>((f.time - g_fade_at) / kFadeTime);
        if (cover <= 0.0f) {
            unload();
            g_stage = kOff;
            return;
        }
        alpha *= cover;
    }

    float goal = 1.0f;
    if (stage != kFadeOut) {
        float all = 0, done = 0;
        for (int i = 0; i < kSteps; ++i) {
            all += g_usual[i];
            if (i < stage - kEngine) done += g_usual[i];
            if (i == stage - kEngine) done += g_usual[i] * part_of(f.time - g_started[i], g_usual[i]);
        }
        goal = done / all;
    }
    g_progress = std::max(g_progress, goal + (g_progress - goal) * std::exp(-7.0f * f.dt));

    f.draw->AddRectFilled(ImVec2(0, 0), ImVec2(f.width, f.height), theme::fade(IM_COL32(0, 0, 0, 255), cover));
    draw_background(f, alpha);
    draw_front(f, alpha);
}

}  // namespace sampde::loading
