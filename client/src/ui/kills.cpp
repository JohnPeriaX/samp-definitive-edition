#include "ui/kills.h"

#include <windows.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "log.h"
#include "ui/assets.h"
#include "ui/overlay.h"
#include "ui/text.h"
#include "ui/theme.h"

namespace sampde::kills {
namespace {

constexpr size_t kRows = 5;
constexpr const char* kLongestName = "LONGESTNICKNICK_NICKNICK";  // SA-MP keeps room for 24 letters
constexpr float kLeft = 0.75f, kTop = 0.3f;  // of the screen
// By the size of the letters: from row to row, the plate behind the names, and the sign, which is higher than the plate.
constexpr float kPitch = 2.0f, kPlate = 1.62f, kSign = 2.1f;
constexpr float kDarkness = 0.8f, kTint = 0.2f;  // of a plate: how much it hides, and how much of the players' colours it has
constexpr float kFlat = 1.25f;
constexpr float kOpen = 0.3f, kFlash = 0.5f;  // seconds a new row opens for, and is lighter than the others
constexpr float kScroll = 13;                 // how fast the rows move up, per second
constexpr float kSwitch = 9;                  // the same of the whole list, F9
constexpr ImU32 kDark = IM_COL32(14, 15, 18, 255);

enum Reason { kRunOver = 49, kRotor = 50, kExplosion = 51, kDrowned = 53, kFall = 54, kConnect = 200, kDisconnect = 201 };

struct Kill {
    std::string killer, victim;
    uint32_t killer_rgb = 0, victim_rgb = 0;
    int reason = 0;
    bool own = false;
    uint32_t number = 0;
};

std::mutex g_mutex;
std::deque<Kill> g_shared;  // under g_mutex, the newest at the end
uint32_t g_number = 0;      // under g_mutex
std::atomic<bool> g_on{true};

// --- signs ---------------------------------------------------------------------------------------------

const char* weapon_picture(int weapon) {
    static constexpr const char* kNames[] = {
        "FIST", "BRASS_KNUCKLES", "GOLFCLUB", "NIGHTSTICK", "KNIFE", "BASEBALL_BAT", "SHOVEL", "POOLCUE", "KATANA", "CHAINSAW",
        "DILDO1", "DILDO1", "DILDO3", "DILDO4", "FLOWERS", "CANE", "HAND_GRENADE", "TEARGAS", "MOLOTOV", nullptr,
        nullptr, nullptr, "SEMI_AUTO_COLT_45", "SILENCED_PISTOL", "DESERT_EAGLE", "CHROMEGUN", "SAWN_OFF_SHOTGUN", "PUMPSHOTGUN",
        "UZI", "MP5", "AK47", "COLT_M4_SCOPE", "TEC9", "COUNTRYSIDE_RIFLE", "SNIPER_RIFLE", "RPG", "HEATSEEKER", "FLAMETHROWER",
        "MINIGUN", "SATCHEL", "REMOTE_BOMB", "SPRAYCAN", "FIRE_EXTINGUISHER", "CAMERA", "NIGHTVISION", "IRVISION", "PARACHUTE"};
    return weapon >= 0 && weapon < static_cast<int>(std::size(kNames)) ? kNames[weapon] : nullptr;
}

std::string picture_of(int reason) {
    switch (reason) {
    case kRunOver: return "SanAndreas/UI/Textures/Buttons/VGD/T_icon_vehicle_enter_BC";
    case kRotor: return "SanAndreas/UI/Textures/Buttons/VGD/T_hud_chopper_BC";
    case kDrowned: return "SanAndreas/UI/Textures/Buttons/VGD/T_icon_core_swimming_BC";
    default: break;
    }
    const char* weapon = weapon_picture(reason);
    return weapon ? std::string("SanAndreas/UI/Textures/Weapons/T_") + weapon + "_BC" : std::string();
}

float to_light(uint8_t value) {
    static const std::array<float, 256> table = [] {
        std::array<float, 256> t{};
        for (size_t i = 0; i < t.size(); ++i) t[i] = std::pow(static_cast<float>(i) / 255, 2.2f);
        return t;
    }();
    return table[value];
}

struct Rgb {  // as light
    float r, g, b;
};
constexpr Rgb kBlack{0, 0, 0}, kWhite{1, 1, 1};

// A sign in work, white with black edges as the game draws its weapons.
class Canvas {
public:
    explicit Canvas(int side) : side_(side), light_(static_cast<size_t>(side) * static_cast<size_t>(side)), seen_(light_.size()) {}

    // One colour over what is there already. outside(x, y): how far a point is from the shape, the sign's side being 1.
    template <typename Outside>
    void paint(const Rgb& light, const Outside& outside) {
        const float pixel = 1 / static_cast<float>(side_);
        for (int y = 0; y < side_; ++y)
            for (int x = 0; x < side_; ++x) {
                const float d = outside((static_cast<float>(x) + 0.5f) * pixel, (static_cast<float>(y) + 0.5f) * pixel);
                const float part = std::clamp(0.5f - d / pixel, 0.0f, 1.0f);
                if (part <= 0) continue;
                const size_t i = at(x, y);
                light_[i].r += (light.r - light_[i].r) * part;
                light_[i].g += (light.g - light_[i].g) * part;
                light_[i].b += (light.b - light_[i].b) * part;
                seen_[i] += (1 - seen_[i]) * part;
            }
    }

    // A picture of the game, as large as it fits. It is averaged as light, or its thin lines go grey. The buttons' signs
    // stand in a ring on a grey disc: neither belongs to them.
    bool take(const txd::Image& image) {
        constexpr float kRing = 0.86f, kDisc = 80.0f / 255;
        const bool button = image.name.compare(0, 6, "T_hud_") == 0 || image.name.compare(0, 7, "T_icon_") == 0;
        const size_t width = static_cast<size_t>(image.width);
        std::vector<float> seen(width * static_cast<size_t>(image.height)), light(seen.size());
        int left = image.width, top = image.height, right = -1, bottom = -1;
        float brightest = 0;
        const float middle = static_cast<float>(image.width) / 2;
        for (int y = 0; y < image.height; ++y)
            for (int x = 0; x < image.width; ++x) {
                const uint8_t* p = &image.data[static_cast<size_t>(y) * image.pitch + static_cast<size_t>(x) * 4];
                float a = static_cast<float>(p[3]) / 255;
                if (button && a > 0) {
                    const float r = std::hypot(static_cast<float>(x) + 0.5f - middle, static_cast<float>(y) + 0.5f - middle) / middle;
                    a = r > kRing ? 0 : std::max(0.0f, (a - kDisc) / (1 - kDisc));
                }
                if (a < 0.05f) continue;
                const size_t i = static_cast<size_t>(y) * width + static_cast<size_t>(x);
                seen[i] = a;
                light[i] = a * to_light(p[1]);
                brightest = std::max(brightest, to_light(p[1]));
                left = std::min(left, x), right = std::max(right, x);
                top = std::min(top, y), bottom = std::max(bottom, y);
            }
        if (right < left || brightest <= 0) return false;
        const float whole = static_cast<float>(std::max(right - left, bottom - top) + 1), step = whole / static_cast<float>(side_);
        const float from_x = static_cast<float>(left + right + 1) / 2 - whole / 2, from_y = static_cast<float>(top + bottom + 1) / 2 - whole / 2;
        for (int y = 0; y < side_; ++y)
            for (int x = 0; x < side_; ++x) {
                const float x0 = from_x + static_cast<float>(x) * step, y0 = from_y + static_cast<float>(y) * step;
                float all = 0, lit = 0;
                for (int v = std::max(0, static_cast<int>(y0)); v < image.height && static_cast<float>(v) < y0 + step; ++v)
                    for (int u = std::max(0, static_cast<int>(x0)); u < image.width && static_cast<float>(u) < x0 + step; ++u) {
                        const float w = std::min(static_cast<float>(u + 1), x0 + step) - std::max(static_cast<float>(u), x0);
                        const float h = std::min(static_cast<float>(v + 1), y0 + step) - std::max(static_cast<float>(v), y0);
                        const size_t i = static_cast<size_t>(v) * width + static_cast<size_t>(u);
                        if (w > 0 && h > 0) all += w * h * seen[i], lit += w * h * light[i];
                    }
                seen_[at(x, y)] = std::min(1.0f, all / (step * step));
                const float grey = all > 0 ? std::min(1.0f, lit / all / brightest) : 0;
                light_[at(x, y)] = {grey, grey, grey};
            }
        return true;
    }

    txd::Image image() const {
        txd::Image out;
        out.width = out.height = side_;
        out.pitch = static_cast<uint32_t>(side_) * 4;
        out.data.resize(light_.size() * 4);
        for (size_t i = 0; i < light_.size(); ++i) {
            const float light[] = {light_[i].b, light_[i].g, light_[i].r};
            for (size_t k = 0; k < 3; ++k) out.data[i * 4 + k] = static_cast<uint8_t>(std::lround(255 * std::pow(light[k], 1 / 2.2f)));
            out.data[i * 4 + 3] = static_cast<uint8_t>(std::lround(255 * seen_[i]));
        }
        return out;
    }

private:
    size_t at(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(side_) + static_cast<size_t>(x); }
    int side_;
    std::vector<Rgb> light_;
    std::vector<float> seen_;
};

// Shapes for the signs this game has no picture of: how far a point is outside of them.
struct P {
    float x, y;
};
float disc(P p, P middle, float r) { return std::hypot(p.x - middle.x, p.y - middle.y) - r; }
float line_to(P p, P a, P b) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}
float stroke(P p, P a, P b, float thick) { return line_to(p, a, b) - thick / 2; }
float box(P p, P a, P b, float round) {
    const float dx = std::fabs(p.x - (a.x + b.x) / 2) - (b.x - a.x) / 2 + round, dy = std::fabs(p.y - (a.y + b.y) / 2) - (b.y - a.y) / 2 + round;
    return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - round;
}
template <size_t N>
float polygon(P p, const std::array<P, N>& points) {
    float nearest = FLT_MAX;
    bool in = false;
    for (size_t i = 0, j = N - 1; i < N; j = i++) {
        const P a = points[i], b = points[j];
        nearest = std::min(nearest, line_to(p, a, b));
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
    }
    return in ? -nearest : nearest;
}

constexpr float kEdge = 0.045f;  // the black around the white parts

void paint_blast(Canvas& canvas) {  // the star of an explosion, one within the other
    std::array<P, 16> star;
    static constexpr float kPoints[] = {0.45f, 0.35f, 0.44f, 0.37f, 0.45f, 0.34f, 0.45f, 0.36f};
    for (size_t i = 0; i < star.size(); ++i) {
        const float angle = static_cast<float>(i) * 3.14159265f / 8 + 0.16f, r = i % 2 ? 0.235f : kPoints[i / 2];
        star[i] = {0.5f + r * std::sin(angle), 0.5f - r * std::cos(angle)};
    }
    const auto scaled = [&](float x, float y, float k) { return polygon({0.5f + (x - 0.5f) / k, 0.5f + (y - 0.5f) / k}, star) * k; };
    canvas.paint(kBlack, [&](float x, float y) { return scaled(x, y, 1) - kEdge; });
    canvas.paint(kWhite, [&](float x, float y) { return scaled(x, y, 1); });
    canvas.paint(kBlack, [&](float x, float y) { return scaled(x, y, 0.62f); });
    canvas.paint(kWhite, [&](float x, float y) { return scaled(x, y, 0.36f); });
}

void paint_fall(Canvas& canvas) {  // somebody falls backwards, one arm up, the feet off the ground
    const auto body = [](float x, float y) {
        const P p{x, y};
        return std::min({disc(p, {0.2f, 0.28f}, 0.1f), stroke(p, {0.35f, 0.45f}, {0.5f, 0.61f}, 0.2f),
                         stroke(p, {0.39f, 0.4f}, {0.45f, 0.24f}, 0.09f), stroke(p, {0.45f, 0.24f}, {0.52f, 0.09f}, 0.085f),
                         stroke(p, {0.29f, 0.43f}, {0.14f, 0.52f}, 0.09f), stroke(p, {0.14f, 0.52f}, {0.17f, 0.73f}, 0.085f),
                         stroke(p, {0.52f, 0.58f}, {0.65f, 0.42f}, 0.115f), stroke(p, {0.65f, 0.42f}, {0.81f, 0.61f}, 0.1f),
                         stroke(p, {0.81f, 0.62f}, {0.91f, 0.57f}, 0.08f), stroke(p, {0.51f, 0.63f}, {0.65f, 0.78f}, 0.115f),
                         stroke(p, {0.65f, 0.78f}, {0.79f, 0.9f}, 0.1f), stroke(p, {0.79f, 0.91f}, {0.9f, 0.87f}, 0.08f)});
    };
    canvas.paint(kBlack, [&](float x, float y) { return body(x, y) - kEdge; });
    canvas.paint(kWhite, body);
}

// A computer with its front a little from the left, the side of its case at the right.
void paint_computer(Canvas& canvas, float x0, float y0, const Rgb& screen) {
    constexpr float kWide = 0.41f, kHigh = 0.36f, kDeep = 0.09f, kSkew = 0.035f, kFrame = 0.055f;
    const auto at = [&](float x, float y) { return P{x0 + x, y0 + y}; };
    const auto body = [&](float x, float y) {
        const P p{x, y};
        const std::array<P, 4> front = {{at(0, kSkew), at(kWide, 0), at(kWide, kHigh), at(0, kHigh + kSkew)}};
        const std::array<P, 4> side = {{at(kWide, 0), at(kWide + kDeep, kDeep * 0.9f), at(kWide + kDeep, kHigh - kDeep * 0.7f), at(kWide, kHigh)}};
        const std::array<P, 4> foot = {{at(kWide * 0.34f, kHigh), at(kWide * 0.7f, kHigh - kSkew * 0.3f), at(kWide * 0.74f, kHigh + 0.075f), at(kWide * 0.3f, kHigh + 0.085f)}};
        return std::min({polygon(p, front) - 0.022f, polygon(p, side) - 0.012f, polygon(p, foot),
                         stroke(p, at(kWide * 0.16f, kHigh + 0.115f), at(kWide * 0.92f, kHigh + 0.095f), 0.062f)});
    };
    canvas.paint(kBlack, [&](float x, float y) { return body(x, y) - kEdge; });
    canvas.paint(kWhite, body);
    canvas.paint(kBlack, [&](float x, float y) {
        return std::min(stroke({x, y}, at(kWide + 0.012f, 0.01f), at(kWide + 0.012f, kHigh), 0.022f),
                        stroke({x, y}, at(kWide * 0.3f, kHigh + 0.05f), at(kWide * 0.75f, kHigh + 0.04f), 0.02f));
    });
    const std::array<P, 4> glass = {{at(kFrame, kSkew * 0.9f + kFrame), at(kWide - kFrame, kFrame), at(kWide - kFrame, kHigh - kFrame * 1.1f),
                                     at(kFrame, kHigh + kSkew * 0.85f - kFrame * 1.1f)}};
    canvas.paint(kBlack, [&](float x, float y) { return polygon({x, y}, glass) - 0.012f; });
    canvas.paint(screen, [&](float x, float y) { return polygon({x, y}, glass) + 0.012f; });
    const std::array<P, 4> shine = {{at(0.075f, 0.11f), at(0.215f, 0.093f), at(0.105f, 0.26f), at(0.075f, 0.26f)}};
    canvas.paint(kWhite, [&](float x, float y) { return polygon({x, y}, shine); });
}

// Two of them on one line: who comes and who goes, as SA-MP has it, blue and red. The line of those who go is cut.
void paint_computers(Canvas& canvas, bool comes) {
    const Rgb colour = comes ? Rgb{to_light(120), to_light(160), 1} : Rgb{1, to_light(90), to_light(90)};
    const auto cable = [](float x, float y) {
        const P p{x, y};
        return std::min({stroke(p, {0.8f, 0.6f}, {0.9f, 0.72f}, 0.05f), stroke(p, {0.9f, 0.72f}, {0.84f, 0.88f}, 0.05f),
                         stroke(p, {0.84f, 0.88f}, {0.5f, 0.92f}, 0.05f)});
    };
    canvas.paint(kBlack, [&](float x, float y) { return cable(x, y) - kEdge; });
    canvas.paint(kWhite, cable);
    paint_computer(canvas, 0.435f, 0.07f, colour);
    paint_computer(canvas, 0.068f, 0.4f, colour);
    if (comes) return;
    const auto cross = [](float x, float y) {
        const P p{x, y};
        return std::min(stroke(p, {0.705f, 0.725f}, {0.895f, 0.915f}, 0.075f), stroke(p, {0.895f, 0.725f}, {0.705f, 0.915f}, 0.075f));
    };
    canvas.paint(kBlack, [&](float x, float y) { return cross(x, y) - kEdge; });
    canvas.paint(colour, cross);
}

void paint_skull(Canvas& canvas) {
    const auto bones = [](float x, float y) {
        const P p{x, y};
        float d = std::min(stroke(p, {0.16f, 0.66f}, {0.84f, 0.9f}, 0.085f), stroke(p, {0.16f, 0.9f}, {0.84f, 0.66f}, 0.085f));
        for (const float u : {0.12f, 0.88f})
            for (const float v : {0.62f, 0.7f, 0.86f, 0.94f}) d = std::min(d, disc(p, {u, v}, 0.055f));
        return d;
    };
    const auto skull = [](float x, float y) {
        const P p{x, y};
        return std::min(disc(p, {0.5f, 0.35f}, 0.29f), box(p, {0.35f, 0.45f}, {0.65f, 0.76f}, 0.07f));
    };
    canvas.paint(kBlack, [&](float x, float y) { return bones(x, y) - kEdge; });
    canvas.paint(kWhite, bones);
    canvas.paint(kBlack, [&](float x, float y) { return skull(x, y) - kEdge; });
    canvas.paint(kWhite, skull);
    canvas.paint(kBlack, [](float x, float y) {
        const P p{x, y};
        const std::array<P, 3> nose = {{{0.5f, 0.48f}, {0.555f, 0.58f}, {0.445f, 0.58f}}};
        float d = std::min({disc(p, {0.38f, 0.39f}, 0.088f), disc(p, {0.62f, 0.39f}, 0.088f), polygon(p, nose)});
        for (const float u : {0.45f, 0.55f}) d = std::min(d, stroke(p, {u, 0.67f}, {u, 0.78f}, 0.03f));
        return d;
    });
}

// A thread of its own makes them: the game's pictures are large, and their reading would be seen as a jerk.
struct Order {
    std::string name;  // of the sign: several reasons may have the same
    int reason = 0, side = 0;
};
struct Made {
    std::string name;
    int side = 0;
    txd::Image image;
};
std::mutex g_sign_mutex;
std::deque<Order> g_orders;  // under g_sign_mutex
std::vector<Made> g_made;    // under g_sign_mutex
bool g_making = false;       // under g_sign_mutex: the thread runs

void make_signs() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        Order order;
        {
            std::lock_guard<std::mutex> lock(g_sign_mutex);
            if (g_orders.empty()) {
                g_making = false;
                return;
            }
            order = std::move(g_orders.front());
            g_orders.pop_front();
        }
        Canvas canvas(order.side);
        txd::Image image;
        const std::string path = picture_of(order.reason);
        if (path.empty() || !assets::picture(path, image) || !txd::to_bgra(image) || !canvas.take(image)) {
            if (!path.empty()) SLOG("kills: no picture %s", path.c_str());
            if (order.reason == kExplosion) paint_blast(canvas);
            else if (order.reason == kFall) paint_fall(canvas);
            else if (order.reason == kConnect || order.reason == kDisconnect) paint_computers(canvas, order.reason == kConnect);
            else paint_skull(canvas);
        }
        Made made{std::move(order.name), order.side, canvas.image()};
        std::lock_guard<std::mutex> lock(g_sign_mutex);
        g_made.push_back(std::move(made));
    }
}

// Render thread.
struct Sign {
    overlay::Texture texture;
    int side = 0;  // the one asked for
};
std::map<std::string, Sign> g_signs;

void take_signs() {
    std::vector<Made> made;
    {
        std::lock_guard<std::mutex> lock(g_sign_mutex);
        made.swap(g_made);
    }
    for (const Made& m : made) {
        Sign& sign = g_signs[m.name];
        if (sign.side != m.side) continue;  // the letters have another size by now
        overlay::free_texture(sign.texture);
        sign.texture = overlay::create_texture(m.image);
    }
}

// Without a view for the first moments.
ID3D11ShaderResourceView* sign_of(int reason, int side) {
    std::string name = picture_of(reason);
    if (name.empty())
        name = reason == kExplosion ? "blast" : reason == kFall ? "fall" : reason == kConnect ? "comes" : reason == kDisconnect ? "goes" : "skull";
    Sign& sign = g_signs[name];
    if (sign.side != side) {
        sign.side = side;
        std::lock_guard<std::mutex> lock(g_sign_mutex);
        g_orders.push_back({name, reason, side});
        if (!g_making) {
            g_making = true;
            std::thread(make_signs).detach();
        }
    }
    return sign.texture.view;
}

// --- rows ----------------------------------------------------------------------------------------------

struct Row {  // render thread
    Kill kill;
    float age = 0;   // seconds on the screen
    float place = 0;  // 0: the first of the list; below 0 it is on its way out
};
std::vector<Row> g_rows;
float g_behind = 0;  // rows the list still has to move up by
float g_shown = 1;   // F9

// The list as the server has it now. Those it has pushed out stay until they have left over the top.
void take_news() {
    std::deque<Kill> now;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        now = g_shared;
    }
    if (now.empty()) {
        g_rows.clear();
        g_behind = 0;
        return;
    }
    const uint32_t last = g_rows.empty() ? 0 : g_rows.back().kill.number;
    size_t kept = 0;  // of what we show, still in the list
    for (const Row& r : g_rows) kept += r.kill.number >= now.front().number;
    const size_t listed = static_cast<size_t>(std::count_if(g_rows.begin(), g_rows.end(), [](const Row& r) { return r.place >= 0; }));
    g_behind += static_cast<float>(listed - std::min(listed, kept));
    for (const Kill& k : now)
        if (g_rows.empty() || k.number > last) g_rows.push_back({k});
    for (Row& r : g_rows) r.place = static_cast<float>(static_cast<int>(r.kill.number - now.front().number));
}

// Letters of this colour on the dark plate: nearly black names get lighter until they can be read.
uint32_t readable(uint32_t rgb) {
    const auto light = [](uint32_t c) {
        return 0.2126f * to_light(static_cast<uint8_t>(c >> 16)) + 0.7152f * to_light(static_cast<uint8_t>(c >> 8)) + 0.0722f * to_light(static_cast<uint8_t>(c));
    };
    uint32_t out = rgb;
    for (float part = 0.1f; light(out) < 0.13f && part < 1; part += 0.1f) out = theme::mix(rgb, 0xFFFFFF, part);
    return out;
}

// A breath of a player's colour over their half of the plate, strongest where the name ends.
void tint(ImDrawList* list, const ImVec2& a, const ImVec2& b, bool to_left, uint32_t rgb, float radius, float alpha) {
    if (b.x <= a.x) return;
    const int first = list->VtxBuffer.Size;
    list->AddRectFilled(a, b, theme::fade(theme::solid(rgb), alpha), radius, to_left ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersRight);
    for (int i = first; i < list->VtxBuffer.Size; ++i) {
        ImDrawVert& v = list->VtxBuffer[i];
        v.col = theme::fade(v.col, (to_left ? b.x - v.pos.x : v.pos.x - a.x) / (b.x - a.x));
    }
}

struct Look {
    ImDrawList* list;
    ImFont* font;
    float size, plate, sign, gap, pad, radius, line;
};

void draw_row(const Look& look, const Kill& k, float sign_x, float y, float age, float alpha) {
    const float open = theme::ease(age / kOpen);
    const text::Rich killer = {{readable(k.killer_rgb), text::utf8_from_server(k.killer)}}, victim = {{readable(k.victim_rgb), text::utf8_from_server(k.victim)}};
    // Whom nobody has killed stands where the killer would, before the sign.
    const text::Rich& before = k.killer.empty() ? victim : killer;
    const uint32_t before_rgb = k.killer.empty() ? k.victim_rgb : k.killer_rgb;
    const float before_width = text::width(look.font, look.size, before), after_width = k.killer.empty() ? 0 : text::width(look.font, look.size, victim);
    const float middle = sign_x + look.sign / 2;
    const float left = middle - (look.sign / 2 + look.gap + before_width + look.pad) * open;
    const float right = middle + (look.sign / 2 + (k.killer.empty() ? look.pad / 2 : look.gap + after_width + look.pad)) * open;
    const ImVec2 a(std::round(left), std::round(y - look.plate / 2)), b(std::round(right), std::round(y - look.plate / 2) + look.plate);
    const float split = std::round(middle);
    alpha *= std::min(1.0f, age / kOpen * 2);

    look.list->AddRectFilled(a, b, theme::fade(kDark, alpha * kDarkness), look.radius);
    tint(look.list, a, ImVec2(split, b.y), true, before_rgb, look.radius, alpha * kTint);
    if (!k.killer.empty()) tint(look.list, ImVec2(split, a.y), b, false, k.victim_rgb, look.radius, alpha * kTint);
    if (k.own) look.list->AddRect(a, b, theme::fade(theme::accent_light(), alpha), look.radius, 0, look.line * 1.5f);
    if (age < kFlash) {
        const float left_of_it = 1 - age / kFlash;
        look.list->AddRectFilled(a, b, theme::fade(theme::kWhite, alpha * 0.4f * left_of_it * left_of_it), look.radius);
    }

    text::Paint paint;
    paint.edge = look.line;
    paint.alpha = alpha;
    const float top = theme::top_of(look.font, look.size, (a.y + b.y) / 2);
    look.list->PushClipRect(ImVec2(a.x, a.y - look.plate), ImVec2(b.x, b.y + look.plate), true);
    text::draw(look.list, look.font, look.size, ImVec2(std::round(sign_x - look.gap - before_width), top), before, paint);
    if (!k.killer.empty()) text::draw(look.list, look.font, look.size, ImVec2(std::round(sign_x + look.sign + look.gap), top), victim, paint);
    look.list->PopClipRect();

    // The long and flat ones would look small beside the weapons.
    const bool flat = k.reason == kRunOver || k.reason == kRotor || k.reason == kDrowned;
    const float side = std::round(look.sign * (flat ? kFlat : 1));
    if (ID3D11ShaderResourceView* view = sign_of(k.reason, static_cast<int>(side))) {
        const float half = side / 2 * (1 + 0.45f * (1 - open));  // whole pixels once it stands
        const float x = std::round(middle - side / 2) + side / 2, sign_y = std::round(y - side / 2) + side / 2;
        look.list->AddImage(reinterpret_cast<ImTextureID>(view), ImVec2(x - half, sign_y - half), ImVec2(x + half, sign_y + half),
                            ImVec2(0, 0), ImVec2(1, 1), theme::fade(theme::kWhite, alpha));
    }
}

}  // namespace

void add(const std::string& killer, uint32_t killer_rgb, const std::string& victim, uint32_t victim_rgb, int reason, bool own) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared.push_back({killer, victim, killer_rgb, victim_rgb, reason, own, ++g_number});
    if (g_shared.size() > kRows) g_shared.pop_front();
}

void clear() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared.clear();
}

void toggle() { g_on = !g_on; }

void draw(const overlay::Frame& f) {
    const float dt = std::min(f.dt, 0.05f);
    take_news();
    g_shown = std::clamp(g_shown + (g_on ? kSwitch : -kSwitch) * dt, 0.0f, 1.0f);
    g_behind *= std::exp(-kScroll * dt);
    if (g_behind < 0.004f) g_behind = 0;
    g_rows.erase(std::remove_if(g_rows.begin(), g_rows.end(), [](const Row& r) { return r.place + g_behind <= -1; }), g_rows.end());
    if (g_rows.empty() || g_shown <= 0) return;
    take_signs();

    ImFont* const font = f.font.chat;
    const float size = font->FontSize, pitch = std::round(size * kPitch);
    const float longest = std::ceil(font->CalcTextSizeA(size, FLT_MAX, 0, kLongestName).x);
    const Look look{f.draw, font, size, std::round(size * kPlate), std::round(size * kSign), std::round(8 * f.ui), std::round(10 * f.ui),
                    std::round(6 * f.ui), std::max(1.0f, std::round(f.ui))};
    const float room = look.sign + 2 * (look.gap + longest);
    const float left = std::min(kLeft * f.width, f.width - std::round(4 * f.ui) - look.pad - room);
    const float sign_x = std::round(left + longest + look.gap);
    const float top = std::round(kTop * f.height) + look.plate / 2;

    // SA-MP's rows stand from the top and move up when the list is full.
    for (Row& r : g_rows) {
        r.age += dt;
        const float place = r.place + g_behind;
        const float alpha = std::clamp(1 + place, 0.0f, 1.0f) * g_shown;
        if (alpha <= 0 || r.kill.victim.empty()) continue;  // servers clear the list with players who are not there
        draw_row(look, r.kill, sign_x, top + place * pitch, r.age, alpha);
    }
}

}  // namespace sampde::kills
