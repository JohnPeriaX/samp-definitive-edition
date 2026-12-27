#include "game/pictures.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

#include "log.h"
#include "ui/bc.h"
#include "ui/enlarge.h"
#include "ui/rwmodel.h"
#include "ui/sprites.h"

namespace sampde::pictures {
namespace {

constexpr size_t kMostTexts = 300;  // kept ones; a server may change its texts all the time
constexpr int kFine = 512, kMostTimes = 8;  // a finer picture's longer side, and how much larger it is at most

template <typename T>
struct Kept {
    bool ready = false;
    std::shared_ptr<const T> what;  // null when ready: there is none
};

// Jobs for one thread or more, done in the order they come.
struct Line {
    std::deque<std::function<void(rwmodel::Library*)>> jobs;
    std::condition_variable wake;
};

std::mutex g_mutex;
// These seven under g_mutex. For the thread that has the files, for those that draw texts, for those that take their time.
Line g_reading, g_drawing, g_refining;
std::map<int, Kept<runmesh::Mesh>> g_meshes;
std::map<std::string, Kept<Picture>> g_textures;
std::map<std::string, Kept<Picture>> g_texts;
std::map<std::string, Kept<Picture>> g_finer;
std::atomic<rwmodel::Library*> g_library{nullptr};
std::atomic<bool> g_settled{false};
bool g_started = false;

std::shared_ptr<const Picture> picture_of(txd::Image image) {
    auto p = std::make_shared<Picture>();
    txd::Image plain;
    if (image.format != txd::Format::BGRA8) {
        plain = image;
        if (!txd::to_bgra(plain)) return nullptr;
        if (!image.levels.empty()) p->image = std::move(image);  // stays compressed
    } else {
        plain = std::move(image);
    }
    const size_t pitch = plain.pitch ? plain.pitch : static_cast<size_t>(plain.width) * 4;
    if (plain.width > 0 && plain.height > 0 && plain.data.size() >= pitch * static_cast<size_t>(plain.height - 1) + static_cast<size_t>(plain.width) * 4)
        p->through = matrules::through(plain.data.data(), plain.width, plain.height, pitch);
    if (p->image.data.empty()) {
        txd::add_levels(plain);
        p->image = std::move(plain);
    }
    return p->image.data.empty() ? nullptr : p;
}

void work_off(Line& line, rwmodel::Library* library) {
    for (;;) {
        std::function<void(rwmodel::Library*)> job;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            line.wake.wait(lock, [&line] { return !line.jobs.empty(); });
            job = std::move(line.jobs.front());
            line.jobs.pop_front();
        }
        job(library);
    }
}

void work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    auto* library = new rwmodel::Library();  // kept for as long as the game runs
    if (!library->open(sprites::original_game(), sprites::samp_files())) {
        delete library;
        library = nullptr;
        SLOG("pictures: SA-MP's files are nowhere: its own objects stay away");
    }
    g_library = library;
    g_settled = true;
    work_off(g_reading, library);
}

void draw() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    work_off(g_drawing, nullptr);
}

void refine() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    work_off(g_refining, nullptr);
}

std::shared_ptr<const Picture> finer_of(const Picture& plain) {
    txd::Image image = plain.image;
    image.levels.clear();
    if ((image.format != txd::Format::BGRA8 && !txd::to_bgra(image)) || enlarge::plain(image)) return nullptr;
    if (!image.pitch) image.pitch = static_cast<uint32_t>(image.width) * 4;
    auto made = std::make_shared<Picture>();
    made->through = plain.through;
    made->image = enlarge::larger(image, std::min(kFine / std::max(image.width, image.height), kMostTimes));
    txd::add_levels(made->image);
    bc::pack(made->image);
    return made;
}

// What is kept under that key, or the job to get it.
template <typename Map, typename T>
State ask(Line& line, Map& map, const typename Map::key_type& key, std::shared_ptr<const T>& out,
          std::function<std::shared_ptr<const T>(rwmodel::Library*)> make) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = map.find(key);
    if (it != map.end()) {
        out = it->second.what;
        return !it->second.ready ? State::waiting : out ? State::ready : State::none;
    }
    map[key] = {};
    line.jobs.push_back([&map, key, make = std::move(make)](rwmodel::Library* library) {
        std::shared_ptr<const T> made = make(library);
        std::lock_guard<std::mutex> inner(g_mutex);
        map[key] = {true, std::move(made)};
    });
    line.wake.notify_one();
    return State::waiting;
}

template <typename Map>
void forget(Map& map, const typename Map::key_type& key) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = map.find(key);
    if (it != map.end() && it->second.ready) map.erase(it);
}

}  // namespace

void start() {
    if (g_started) return;
    g_started = true;
    std::thread(work).detach();
    const int more = std::clamp(static_cast<int>(std::thread::hardware_concurrency()) / 4, 1, 3);
    for (int i = 0; i < more; ++i) std::thread(draw).detach(), std::thread(refine).detach();
}

bool settled() { return g_settled; }

bool is_samps(const std::string& txd) {
    const rwmodel::Library* library = g_library;  // what this reads does not change once it is open
    return library && library->is_samps(txd);
}

bool known_model(int id) {
    const rwmodel::Library* library = g_library;
    return !g_settled || (library && !library->name_of(id).empty());
}

State mesh(int model, std::shared_ptr<const runmesh::Mesh>& out) {
    return ask<decltype(g_meshes), runmesh::Mesh>(g_reading, g_meshes, model, out, [model](rwmodel::Library* library) {
        auto made = std::make_shared<runmesh::Mesh>();
        rwmodel::Model read;
        std::string why = "no original game";
        const ULONGLONG from = GetTickCount64();
        if (!library || !library->load(model, read, why)) {
            SLOG("pictures: model %d: %s", model, why.c_str());
            return std::shared_ptr<const runmesh::Mesh>();
        }
        runmesh::build(read, (library->flags_of(model) & 0x200000) != 0, *made);
        made->distance = library->distance_of(model);
        std::copy(std::begin(read.centre), std::end(read.centre), made->centre);
        made->radius = read.radius;
        made->collision = library->collision(model);
        size_t vertices = 0;
        for (const runmesh::Section& s : made->sections) vertices += s.vertices.size();
        static std::atomic<int> told{0};
        if (told++ < 400) SLOG("pictures: model %d (%s): %zu vertices, %zu sections, collision %zu bytes, seen from %.0f m, %llu ms", model,
             made->name.c_str(), vertices, made->sections.size(), made->collision.size(), made->distance, GetTickCount64() - from);
        return std::shared_ptr<const runmesh::Mesh>(made->sections.empty() ? nullptr : std::move(made));
    });
}

void forget_mesh(int model) { forget(g_meshes, model); }

State texture(const std::string& txd, const std::string& name, std::shared_ptr<const Picture>& out) {
    return ask<decltype(g_textures), Picture>(g_reading, g_textures, txd + ":" + name, out, [txd, name](rwmodel::Library* library) {
        const txd::Image* image = library ? library->picture(txd, name) : nullptr;
        return image ? picture_of(*image) : std::shared_ptr<const Picture>();
    });
}

void forget_texture(const std::string& txd, const std::string& name) { forget(g_textures, txd + ":" + name); }

void forget_text(const signtext::Text& text) { forget(g_texts, key_of(text)); }

State finer(const std::string& key, const std::shared_ptr<const Picture>& plain, std::shared_ptr<const Picture>& out) {
    if (plain) {
        const int side = std::max(plain->image.width, plain->image.height);
        if (side * 2 > kFine || plain->image.width % 4 || plain->image.height % 4) return State::none;
    }
    return ask<decltype(g_finer), Picture>(g_refining, g_finer, key, out, [plain](rwmodel::Library*) {
        return plain ? finer_of(*plain) : std::shared_ptr<const Picture>();
    });
}

void forget_finer(const std::string& key) { forget(g_finer, key); }

std::string key_of(const signtext::Text& t) {
    char head[96];
    snprintf(head, sizeof(head), "%u|%d|%d|%08X|%08X|%u|", t.size, t.font_size, t.bold ? 1 : 0, t.colour, t.back, t.align);
    return head + t.font + "|" + t.text;
}

State text(const signtext::Text& t, std::shared_ptr<const Picture>& out) {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_texts.size() > kMostTexts)
            for (auto it = g_texts.begin(); it != g_texts.end();) it = it->second.ready ? g_texts.erase(it) : std::next(it);
    }
    return ask<decltype(g_texts), Picture>(g_drawing, g_texts, key_of(t), out, [t](rwmodel::Library*) {
        txd::Image image;
        return signtext::draw(t, image) ? picture_of(std::move(image)) : std::shared_ptr<const Picture>();
    });
}

}  // namespace sampde::pictures
