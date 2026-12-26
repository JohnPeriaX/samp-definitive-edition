#include "ui/sprites.h"

#include <windows.h>

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <vector>

#include "config.h"
#include "log.h"
#include "ui/classic.h"
#include "ui/enlarge.h"
#include "ui/overlay.h"
#include "ui/safont.h"
#include "ui/txd.h"

namespace sampde::sprites {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// --- shapes --------------------------------------------------------------------------------------------

enum class Shape : uint8_t {
    None, Chit, Ring, Circle, Cross, Square, Triangle, Up, Down, Left, Right, UpLeft, UpRight, DownLeft, DownRight,
    Ball, Nib, Light, Dark, Health, Power, TvCorner, TvBase, Yes, No,
};

Shape shape_of(const std::string& name) {
    static const std::map<std::string, Shape> shapes = {
        {"chit", Shape::Chit},       {"cring", Shape::Ring},      {"circle", Shape::Circle},   {"cross", Shape::Cross},
        {"square", Shape::Square},   {"triang", Shape::Triangle}, {"up", Shape::Up},           {"down", Shape::Down},
        {"left", Shape::Left},       {"right", Shape::Right},     {"upl", Shape::UpLeft},      {"upr", Shape::UpRight},
        {"downl", Shape::DownLeft},  {"downr", Shape::DownRight}, {"ball", Shape::Ball},       {"nib", Shape::Nib},
        {"light", Shape::Light},     {"dark", Shape::Dark},       {"health", Shape::Health},   {"power", Shape::Power},
        {"tvcorn", Shape::TvCorner}, {"tvbase", Shape::TvBase},   {"thumbup", Shape::Yes},     {"thumbdn", Shape::No},
    };
    const auto it = shapes.find(name);
    return it != shapes.end() ? it->second : Shape::None;
}

struct Colour {
    float r = 0, g = 0, b = 0, a = 1;
    bool operator==(const Colour& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
};

constexpr Colour rgb(uint32_t v, float a = 1.0f) {
    return {static_cast<float>(v >> 16 & 0xFF) / 255, static_cast<float>(v >> 8 & 0xFF) / 255,
            static_cast<float>(v & 0xFF) / 255, a};
}
constexpr Colour grey(float v, float a = 1.0f) { return {v, v, v, a}; }

float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float mix(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }

struct Point {
    float x, y;
};

float to_segment(float x, float y, Point a, Point b) {
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float t = std::clamp(((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(x - a.x - t * dx, y - a.y - t * dy);
}

// A grey arrow with a light edge. x to the side, y from the tip down.
template <size_t N>
Colour arrow(const Point (&outline)[N], float x, float y) {
    bool inside = false;
    float edge = 1;
    for (size_t i = 0, j = N - 1; i < N; j = i++) {
        const Point &p = outline[i], &q = outline[j];
        if ((p.y > y) != (q.y > y) && x < (q.x - p.x) * (y - p.y) / (q.y - p.y) + p.x) inside = !inside;
        edge = std::min(edge, to_segment(x, y, p, q));
    }
    const Colour light = rgb(0xC6C3C6);
    if (!inside) return {light.r, light.g, light.b, 0};
    return edge < 0.07f ? light : rgb(0x6B696B);
}

Colour straight_arrow(float x, float y) {
    static constexpr Point k[] = {{0.485f, 0.03f},  {0.875f, 0.72f},  {0.626f, 0.72f}, {0.626f, 0.935f},
                                  {0.344f, 0.935f}, {0.344f, 0.72f}, {0.095f, 0.72f}};
    return arrow(k, x, y);
}

// dx, dy: where it points, along a diagonal of the square.
Colour slanted_arrow(float u, float v, float dx, float dy) {
    static constexpr Point k[] = {{0.0f, -0.54f}, {0.42f, 0.11f},  {0.17f, 0.11f},  {0.17f, 0.33f},
                                  {-0.17f, 0.33f}, {-0.17f, 0.11f}, {-0.42f, 0.11f}};
    const float x = u - 0.5f, y = v - 0.5f, half = 0.70710678f;
    return arrow(k, (x * -dy + y * dx) * half, -(x * dx + y * dy) * half);
}

// The colour of a shape at u, v of its square: 0..1 from the left and from the top. SA's sizes: the disc of chit is
// two thirds of the square, the ring a little more, the ball and the buttons nearly all of it.
Colour at(Shape shape, float u, float v) {
    const float x = u - 0.5f, y = v - 0.5f, d = std::hypot(x, y);
    switch (shape) {
    case Shape::Chit: return grey(1, d < 1.0f / 3 ? 1.0f : 0.0f);
    case Shape::Ring:
        if (d > 22.0f / 64 || d < 13.0f / 64) return grey(0, 0);
        return d < 20.0f / 64 && d > 15.0f / 64 ? rgb(0xE7C363) : grey(0);
    case Shape::Circle:
    case Shape::Cross:
    case Shape::Square:
    case Shape::Triangle: {
        if (d > 0.465f) return grey(0, 0);
        if (d > 0.41f) return grey(0);
        if (shape == Shape::Circle && std::abs(d - 0.295f) < 0.032f) return rgb(0xFF555A);
        if (shape == Shape::Cross &&
            std::min(to_segment(u, v, {0.28f, 0.25f}, {0.72f, 0.75f}), to_segment(u, v, {0.72f, 0.25f}, {0.28f, 0.75f})) < 0.032f)
            return rgb(0x7BA6E7);
        if (shape == Shape::Square && std::abs(std::max(std::abs(x), std::abs(y)) - 0.24f) < 0.027f) return rgb(0xFFC3FF);
        if (shape == Shape::Triangle) {
            const Point top{0.5f, 0.2f}, left{0.24f, 0.68f}, right{0.76f, 0.68f};
            if (std::min({to_segment(u, v, top, left), to_segment(u, v, left, right), to_segment(u, v, right, top)}) < 0.028f)
                return rgb(0x8CEFBD);
        }
        return rgb(0x424142);
    }
    case Shape::Up: return straight_arrow(u, v);
    case Shape::Down: return straight_arrow(u, 1 - v);
    case Shape::Left: return straight_arrow(v, u);
    case Shape::Right: return straight_arrow(v, 1 - u);
    case Shape::UpLeft: return slanted_arrow(u, v, -1, -1);
    case Shape::UpRight: return slanted_arrow(u, v, 1, -1);
    case Shape::DownLeft: return slanted_arrow(u, v, -1, 1);
    case Shape::DownRight: return slanted_arrow(u, v, 1, 1);
    case Shape::Ball: {  // lit from above
        if (d > 0.492f) return grey(0.35f, 0);
        if (d > 0.484f) return grey(0.35f);
        return grey(1 - 0.32f * smooth(0.33f, 0.58f, std::hypot(x, v - 0.36f)));
    }
    case Shape::Nib: return d > 0.484f ? grey(0.97f, 0) : d > 0.455f ? grey(0.97f) : d > 0.37f ? rgb(0x085A5A) : rgb(0x00868F);
    case Shape::Light: {
        const float t = std::hypot(u - 0.42f, v - 0.42f);
        return grey(mix(1.0f, 0.55f, (t - 0.07f) / 0.26f) - 0.07f * smooth(0.4f, 0.55f, t), d < 0.5f ? 1.0f : 0.0f);
    }
    case Shape::Dark: return grey(0.42f * (1 - smooth(0.0f, 0.24f, std::hypot(u - 0.35f, v - 0.33f))), d < 0.5f ? 1.0f : 0.0f);
    case Shape::Health: return {u < 0.4f ? mix(0.68f, 1.0f, u / 0.33f) : mix(1.0f, 0.42f, (u - 0.45f) / 0.55f), 0, 0, 1};
    case Shape::Power: return {0, u < 0.4f ? mix(0.6f, 1.0f, u / 0.4f) : mix(1.0f, 0.33f, (u - 0.42f) / 0.58f), 0, 1};
    case Shape::TvCorner: {  // the frame of a screen at its top left corner
        const bool screen = std::pow((1 - u) / 0.926f, 7.0f) + std::pow((1 - v) / 0.922f, 7.0f) < 1;
        return grey(mix(0.23f, 0.165f, std::hypot(u, v) * 2), screen ? 0.0f : 1.0f);
    }
    case Shape::TvBase: return rgb(0x2F302F);
    case Shape::Yes:
    case Shape::No: {
        const float mark = shape == Shape::Yes
            ? std::min(to_segment(u, v, {0.1f, 0.45f}, {0.36f, 0.74f}), to_segment(u, v, {0.36f, 0.74f}, {0.93f, 0.14f}))
            : std::min(to_segment(u, v, {0.16f, 0.14f}, {0.86f, 0.86f}), to_segment(u, v, {0.86f, 0.14f}, {0.16f, 0.86f}));
        if (mark < 0.08f) return shape == Shape::Yes ? rgb(0x008ECE) : rgb(0xC61818);
        if (mark < 0.11f) return grey(0);
        return d < 0.36f ? grey(1) : grey(0, d < 0.47f ? 1.0f : 0.0f);
    }
    default: return grey(0, 0);
    }
}

// A shape as a picture with smooth edges.
txd::Image picture(Shape shape, int size) {
    txd::Image image;
    image.name = "shape";
    image.width = image.height = size;
    image.pitch = static_cast<uint32_t>(size) * 4;
    image.data.resize(static_cast<size_t>(size) * size * 4);
    const float step = 1.0f / static_cast<float>(size);
    constexpr int kFine = 4;
    for (int py = 0; py < size; ++py) {
        for (int px = 0; px < size; ++px) {
            const float u = static_cast<float>(px) * step, v = static_cast<float>(py) * step;
            Colour c = at(shape, u + step * 0.02f, v + step * 0.02f);
            const bool plain = c == at(shape, u + step * 0.98f, v + step * 0.02f) && c == at(shape, u + step * 0.02f, v + step * 0.98f) &&
                               c == at(shape, u + step * 0.98f, v + step * 0.98f);
            if (!plain) {
                Colour sum = grey(0, 0), any = grey(0, 0);
                for (int i = 0; i < kFine * kFine; ++i) {
                    const Colour s = at(shape, u + step * (static_cast<float>(i % kFine) + 0.5f) / kFine,
                                        v + step * (static_cast<float>(i / kFine) + 0.5f) / kFine);
                    sum.r += s.r * s.a;
                    sum.g += s.g * s.a;
                    sum.b += s.b * s.a;
                    sum.a += s.a;
                    any = s;
                }
                if (sum.a > 0) c = {sum.r / sum.a, sum.g / sum.a, sum.b / sum.a, sum.a / (kFine * kFine)};
                else c = any;
            }
            uint8_t* out = &image.data[(static_cast<size_t>(py) * size + px) * 4];
            const float bgra[4] = {c.b, c.g, c.r, c.a};
            for (int i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(std::clamp(bgra[i], 0.0f, 1.0f) * 255 + 0.5f);
        }
    }
    return image;
}

// --- dictionaries ----------------------------------------------------------------------------------------

// The ones this game has, in SA's own folders.
const char* own_file(const std::string& dictionary) {
    static const std::map<std::string, const char*> files = {
        {"particle", "MODELS\\PARTICLE.TXD"}, {"effectspc", "MODELS\\EFFECTSPC.TXD"}, {"fronten1", "MODELS\\FRONTEN1.TXD"},
        {"fronten2", "MODELS\\FRONTEN2.TXD"}, {"fronten3", "MODELS\\FRONTEN3.TXD"},   {"fronten_pc", "MODELS\\FRONTEN_PC.TXD"},
        {"pcbtns", "MODELS\\PCBTNS.TXD"},
    };
    const auto it = files.find(dictionary);
    return it != files.end() ? it->second : nullptr;
}

// The original game's dictionary the way it runs it (a Mod Loader mod's file first): for a sprite this game lacks.
std::vector<uint8_t> original_file(const std::string& relative, std::string& from) {
    return classic::file(relative, &from);
}

// SA's sprites this game drew anew as something else under the same name (its LD_* textures share one folder, so
// one picture stands for every dictionary): the dance arrows, LD_RACE's maps (it kept LD_RCE*'s), the betting
// buttons, the roulette chips, the space ships... Found by setting every LD_* sprite next to this game's picture of
// the name; these come from the original game, the rest from this game, larger and sharper.
bool redrawn_here(const std::string& dictionary, const std::string& name) {
    static const std::set<std::string> redrawn = {
        "ld_beat:up",      "ld_beat:down",   "ld_beat:left",    "ld_beat:right",   "ld_beat:upl",     "ld_beat:upr",
        "ld_beat:downl",   "ld_beat:downr",  "ld_beat:cring",   "ld_drv:tvbase",   "ld_plan:tvbase",  "ld_otb:tvcorn",
        "ld_otb2:butna",   "ld_otb2:butnao", "ld_otb2:butnb",   "ld_otb2:backbet", "ld_roul:roulred", "ld_roul:roulgre",
        "ld_roul:roulbla", "ld_dual:shoot",  "ld_spac:shoot",   "ld_none:shoot",   "ld_drv:nawtxt",   "ld_drv:naward",
        "ld_none:ship",    "ld_none:ship2",  "ld_none:ship3",   "ld_none:shpnorm", "ld_none:shpwarp", "ld_none:force",
        "ld_grav:ghost"};
    return dictionary == "ld_race" || redrawn.count(dictionary + ":" + name) != 0;
}

bool plain_name(const std::string& dictionary) {  // it comes from a server: a plain name, no path
    for (const char c : dictionary) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
    }
    return !dictionary.empty();
}

std::mutex g_mutex;
// Dictionary and sprite; no sprite: a dictionary of this game's own files, all of it. Under g_mutex.
std::vector<std::pair<std::string, std::string>> g_wanted;
std::map<std::string, std::vector<txd::Image>> g_read;       // under g_mutex: from the game thread
std::atomic<bool> g_any_wanted{false}, g_any_read{false};

// Game thread: the original game's dictionaries read for sprites this game lacks.
std::map<std::string, std::vector<txd::Image>> g_original;

// --- small pictures shown large --------------------------------------------------------------------------

// The same picture made anew for the pixels it covers (see enlarge.h). That takes a moment, so another thread does it, once
// the sprite has stood still; until then the picture itself is stretched.
constexpr int kLargestSource = 256;  // larger ones are sharp enough
constexpr float kLargestSide = 2048;
constexpr size_t kMostBytes = 64 << 20;
constexpr double kStandsStill = 0.05, kForgotten = 20;  // seconds

using Source = std::shared_ptr<const txd::Image>;
using Size = std::tuple<const txd::Image*, int, int, int>;  // width and height in quarters of a pixel, how it is mirrored

struct Large {  // one of a size, for the part of a pixel it begins at
    overlay::Texture texture;
    bool asked = false;
    double since = 0, last = -1;  // seen without a break, seen last
};
constexpr int kParts = 4;  // of a pixel, each way
struct Sized {
    Source source;  // keeps its address its own
    Large at[kParts * kParts];
};
struct Order {
    Size size;
    int part = 0;
    Source source;
    enlarge::Place place;
};
struct Made {
    Size size;
    int part = 0;
    txd::Image image;
};

std::mutex g_large_mutex;
std::vector<Order> g_orders;  // under g_large_mutex
std::vector<Made> g_made;     // under g_large_mutex
bool g_making = false;        // under g_large_mutex: the thread runs

std::map<Size, Sized> g_large;  // render thread
size_t g_large_bytes = 0;

void make() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        Order order;
        {
            std::lock_guard<std::mutex> lock(g_large_mutex);
            if (g_orders.empty()) {
                g_making = false;
                return;
            }
            order = std::move(g_orders.back());  // the newest is the one on the screen
            g_orders.pop_back();
        }
        Made made{order.size, order.part, enlarge::at_size(*order.source, order.place)};
        std::lock_guard<std::mutex> lock(g_large_mutex);
        g_made.push_back(std::move(made));
    }
}

size_t bytes_of(const overlay::Texture& t) { return static_cast<size_t>(t.width) * t.height * 4; }

void let_go(Large& large) {
    if (!large.texture.view) return;
    g_large_bytes -= bytes_of(large.texture);
    overlay::free_texture(large.texture);
}

void take_made(double now) {
    std::vector<Made> made;
    {
        std::lock_guard<std::mutex> lock(g_large_mutex);
        made.swap(g_made);
    }
    for (Made& m : made) {
        const auto it = g_large.find(m.size);
        if (it == g_large.end()) continue;
        Large& large = it->second.at[m.part];
        let_go(large);
        large.texture = overlay::create_texture(m.image);
        if (large.texture.view) g_large_bytes += bytes_of(large.texture);
    }
    static double looked = 0;  // now and then: those nobody has seen for a while
    if (now - looked < 1 && g_large_bytes <= kMostBytes) return;
    looked = now;
    const double keep = g_large_bytes > kMostBytes ? 2 : kForgotten;
    for (auto it = g_large.begin(); it != g_large.end();) {
        bool any = false;
        for (Large& large : it->second.at) {
            if (large.last >= 0 && now - large.last > keep) {
                let_go(large);
                large = Large();
            }
            any |= large.last >= 0;
        }
        it = any ? std::next(it) : g_large.erase(it);
    }
}

// The picture for a..b, and which part of it lies there. False: there is none yet, or it would gain nothing.
bool large_one(const Source& source, const ImVec2& a, const ImVec2& b, bool flip_x, bool flip_y, void*& view, ImVec2& uv0, ImVec2& uv1) {
    const float width = b.x - a.x, height = b.y - a.y;
    if (!source || !enlarge::worth_it(*source, width, height) || width > kLargestSide || height > kLargestSide) return false;
    const double now = ImGui::GetTime();
    static double taken = -1;
    if (now != taken) take_made(taken = now);
    const auto quarters = [](float v) { return static_cast<int>(std::lround(v * kParts)); };
    const int left = quarters(a.x), top = quarters(a.y);
    const Size size{source.get(), quarters(width), quarters(height), (flip_x ? 1 : 0) | (flip_y ? 2 : 0)};
    Sized& sized = g_large[size];
    sized.source = source;
    const int part_x = left & (kParts - 1), part_y = top & (kParts - 1), part = part_y * kParts + part_x;
    Large& own = sized.at[part];
    if (own.last < 0 || now - own.last > 0.25) own.since = now;
    own.last = now;
    if (!own.texture.view && !own.asked && now - own.since >= kStandsStill) {
        own.asked = true;
        const float x0 = static_cast<float>(part_x) / kParts, y0 = static_cast<float>(part_y) / kParts;
        std::lock_guard<std::mutex> lock(g_large_mutex);
        g_orders.push_back({size, part, source, {x0, y0, x0 + static_cast<float>(std::get<1>(size)) / kParts,
                                                 y0 + static_cast<float>(std::get<2>(size)) / kParts, flip_x, flip_y}});
        if (!g_making) {
            g_making = true;
            std::thread(make).detach();
        }
    }
    int best = -1;
    for (int i = 0; i < kParts * kParts && !own.texture.view; ++i) {  // on the move: one that begins elsewhere in a pixel
        if (sized.at[i].texture.view) best = i;
    }
    if (own.texture.view) best = part;
    if (best < 0) return false;
    Large& used = sized.at[best];
    used.last = now;
    // Where in the picture a and b are: a pixel of it on every pixel of the screen.
    const float w = static_cast<float>(used.texture.width), h = static_cast<float>(used.texture.height);
    const float x = best == part ? a.x - std::floor(static_cast<float>(left) / kParts) : static_cast<float>(best % kParts) / kParts;
    const float y = best == part ? a.y - std::floor(static_cast<float>(top) / kParts) : static_cast<float>(best / kParts) / kParts;
    uv0 = ImVec2(x / w, y / h);
    uv1 = ImVec2((x + width) / w, (y + height) / h);
    view = used.texture.view;
    return true;
}

// Render thread.
struct Sprite {
    overlay::Texture texture;
    Source source;  // null: large already, or of one colour
};
std::set<std::string> g_asked;  // "dictionary:sprite", or a dictionary of this game's own files
std::map<std::string, std::map<std::string, Sprite>> g_dictionaries;
std::map<Shape, Sprite> g_shapes;

void take_read() {
    if (!g_any_read.exchange(false)) return;
    std::map<std::string, std::vector<txd::Image>> read;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        read.swap(g_read);
    }
    for (auto& [dictionary, images] : read) {
        std::map<std::string, Sprite>& to = g_dictionaries[dictionary];
        for (txd::Image& image : images) {
            const overlay::Texture t = overlay::create_texture(image, true);
            const std::string name = lower(image.name);
            if (t.view) to[name] = Sprite{t, small_picture(std::move(image))};
        }
    }
}

const Sprite* find(const std::string& dictionary, const std::string& name) {
    take_read();
    const auto d = g_dictionaries.find(dictionary);
    if (d != g_dictionaries.end()) {
        const auto t = d->second.find(name);
        if (t != d->second.end()) return &t->second;
    }
    const bool whole = own_file(dictionary) != nullptr;
    if (!dictionary.empty() && g_asked.size() < 2048 && g_asked.insert(whole ? dictionary : dictionary + ":" + name).second) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_wanted.emplace_back(dictionary, whole ? std::string() : name);
        g_any_wanted = true;
    }
    if (dictionary.rfind("ld_", 0) != 0) return nullptr;
    const Shape shape = shape_of(name);
    if (shape == Shape::None) return nullptr;
    auto it = g_shapes.find(shape);
    if (it == g_shapes.end()) {
        const bool large = shape == Shape::Chit || shape == Shape::Ring || shape == Shape::Ball || shape == Shape::TvCorner;
        txd::Image image = picture(shape, large ? 256 : 128);
        const overlay::Texture t = overlay::create_texture(image, true);
        it = g_shapes.emplace(shape, Sprite{t, small_picture(std::move(image))}).first;
    }
    return it->second.texture.view ? &it->second : nullptr;
}

void put(ImDrawList* dl, void* view, const Source& source, const ImVec2& a, const ImVec2& b, const ImVec2& uv0, const ImVec2& uv1,
         uint32_t colour) {
    void* large = nullptr;
    ImVec2 from, to;
    if (large_one(source, a, b, uv0.x > uv1.x, uv0.y > uv1.y, large, from, to))
        dl->AddImage(reinterpret_cast<ImTextureID>(large), a, b, from, to, colour);
    else
        dl->AddImage(reinterpret_cast<ImTextureID>(view), a, b, uv0, uv1, colour);
}

}  // namespace

std::shared_ptr<const txd::Image> small_picture(txd::Image image) {
    if (image.width > kLargestSource || image.height > kLargestSource || !txd::to_bgra(image) || enlarge::plain(image)) return nullptr;
    return std::make_shared<const txd::Image>(std::move(image));
}

// The folder of the original GTA San Andreas: the setting, or where SA-MP's own client has been told it is.
std::wstring original_game() {
    const std::string& set = config().original_game;
    if (!set.empty()) {
        std::wstring path(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, set.c_str(), -1, nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, set.c_str(), -1, path.data(), static_cast<int>(path.size()));
        path.resize(wcslen(path.c_str()));
        return path;
    }
    wchar_t exe[MAX_PATH] = {};
    DWORD size = sizeof(exe) - sizeof(wchar_t);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\SAMP", L"gta_sa_exe", RRF_RT_REG_SZ, nullptr, exe, &size) != ERROR_SUCCESS) return {};
    const std::wstring path = exe;
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
}

std::wstring samp_files() {
    wchar_t local[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
    return n && n < MAX_PATH ? std::wstring(local) + L"\\mp.open.launcher\\samp\\shared" : std::wstring();
}

bool draw(ImDrawList* dl, const std::string& dictionary_any_case, const std::string& name_any_case, const ImVec2& a, const ImVec2& b,
          const ImVec2& uv0, const ImVec2& uv1, uint32_t colour) {
    const std::string dictionary = lower(dictionary_any_case), name = lower(name_any_case);
    if (dictionary == "hud") {
        std::shared_ptr<const txd::Image> source;
        void* view = safont::hud_sprite(name, source);
        if (view) put(dl, view, source, a, b, uv0, uv1, colour);
        return view != nullptr;
    }
    if (const Sprite* s = find(dictionary, name)) {
        put(dl, s->texture.view, s->source, a, b, uv0, uv1, colour);
        return true;
    }
    // White and blkdot are plain white squares, which servers stretch into bars and backgrounds.
    if (name == "white" || name == "blkdot" || name == "black") {
        dl->AddRectFilled(a, b, name == "black" ? colour & IM_COL32_A_MASK : colour);
        return true;
    }
    return false;
}

void load_wanted(std::vector<uint8_t> (*game_file)(const char* path), GameSprite game_sprite) {
    if (!g_any_wanted.exchange(false)) return;
    std::vector<std::pair<std::string, std::string>> wanted, later;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        wanted.swap(g_wanted);
    }
    static int told = 0;
    for (const auto& [dictionary, name] : wanted) {
        std::vector<txd::Image> images;
        std::string from;
        if (name.empty()) {  // one of this game's own dictionaries
            const std::vector<uint8_t> file = game_file(own_file(dictionary));
            images = txd::parse(file.data(), file.size());
            from = "this game's " + std::string(own_file(dictionary));
        } else {
            txd::Image image;
            const int found = game_sprite && !redrawn_here(dictionary, name) ? game_sprite(name, image, from) : 0;
            if (found < 0) {  // this game's list of its files is not read yet
                later.emplace_back(dictionary, name);
                continue;
            }
            if (found > 0) {
                image.name = name;
                images.push_back(std::move(image));
            } else if (plain_name(dictionary)) {  // the original game's
                auto it = g_original.find(dictionary);
                if (it == g_original.end()) {
                    std::string where;
                    const std::vector<uint8_t> file = original_file("models\\txd\\" + dictionary + ".txd", where);
                    it = g_original.emplace(dictionary, txd::parse(file.data(), file.size())).first;
                }
                for (const txd::Image& one : it->second) {
                    if (lower(one.name) == name) {
                        images.push_back(one);
                        from = "the original game's " + dictionary + ".txd";
                    }
                }
            }
        }
        if (told < 60) {
            ++told;
            SLOG("sprites: %s%s%s: %s", dictionary.c_str(), name.empty() ? "" : ":", name.c_str(),
                 images.empty() ? "nowhere, a plain shape instead" : from.c_str());
        }
        if (images.empty()) continue;
        for (txd::Image& image : images) {  // BGRA8, so the GPU makes the smaller levels of a shrunk sprite
            if (txd::to_bgra(image)) txd::shrink_to(image, 1024);
        }
        std::lock_guard<std::mutex> lock(g_mutex);
        std::vector<txd::Image>& to = g_read[dictionary];
        for (txd::Image& image : images) to.push_back(std::move(image));
        g_any_read = true;
    }
    if (!later.empty()) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_wanted.insert(g_wanted.end(), later.begin(), later.end());
        g_any_wanted = true;
    }
}

}  // namespace sampde::sprites
