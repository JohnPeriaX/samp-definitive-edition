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
#include "ui/png.h"
#include "ui/rwmodel.h"
#include "ui/sprites.h"

namespace sampde::pictures {
namespace {

constexpr size_t kMostTexts = 300;  // kept ones; a server may change its texts all the time

template <typename T>
struct Kept {
    bool ready = false;
    std::shared_ptr<const T> what;  // null when ready: there is none
};

std::mutex g_mutex;
std::condition_variable g_wake;
std::deque<std::function<void(rwmodel::Library*)>> g_jobs;  // these four under g_mutex
std::map<int, Kept<runmesh::Mesh>> g_meshes;
std::map<std::string, Kept<Picture>> g_textures;
std::map<std::string, Kept<Picture>> g_texts;
std::atomic<rwmodel::Library*> g_library{nullptr};
std::atomic<bool> g_settled{false};
bool g_started = false;

std::shared_ptr<const Picture> picture_of(txd::Image image) {
    if (image.format != txd::Format::BGRA8 && !txd::to_bgra(image)) return nullptr;
    auto p = std::make_shared<Picture>();
    p->width = image.width;
    p->height = image.height;
    const size_t pitch = image.pitch ? image.pitch : static_cast<size_t>(image.width) * 4;
    for (int y = 0; y < image.height && !p->alpha; ++y)
        for (int x = 0; x < image.width; ++x) {
            const size_t at = static_cast<size_t>(y) * pitch + static_cast<size_t>(x) * 4 + 3;
            if (at < image.data.size() && image.data[at] < 250) {
                p->alpha = true;
                break;
            }
        }
    p->png = png::encode(image);
    if (p->png.empty()) return nullptr;
    return p;
}

void work() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    const std::wstring folder = sprites::original_game();
    auto* library = new rwmodel::Library();  // kept for as long as the game runs
    if (folder.empty() || !library->open(folder)) {
        delete library;
        library = nullptr;
        SLOG("pictures: no original GTA San Andreas with SA-MP: SA-MP's own objects stay away");
    }
    g_library = library;
    g_settled = true;
    for (;;) {
        std::function<void(rwmodel::Library*)> job;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_wake.wait(lock, [] { return !g_jobs.empty(); });
            job = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        job(library);
    }
}

// What is kept under that key, or the job to get it.
template <typename Map, typename T>
State ask(Map& map, const typename Map::key_type& key, std::shared_ptr<const T>& out,
          std::function<std::shared_ptr<const T>(rwmodel::Library*)> make) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = map.find(key);
    if (it != map.end()) {
        out = it->second.what;
        return !it->second.ready ? State::waiting : out ? State::ready : State::none;
    }
    map[key] = {};
    g_jobs.push_back([&map, key, make = std::move(make)](rwmodel::Library* library) {
        std::shared_ptr<const T> made = make(library);
        std::lock_guard<std::mutex> inner(g_mutex);
        map[key] = {true, std::move(made)};
    });
    g_wake.notify_one();
    return State::waiting;
}

}  // namespace

void start() {
    if (g_started) return;
    g_started = true;
    std::thread(work).detach();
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
    return ask<decltype(g_meshes), runmesh::Mesh>(g_meshes, model, out, [model](rwmodel::Library* library) {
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

void forget_mesh(int model) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = g_meshes.find(model);
    if (it != g_meshes.end() && it->second.ready) g_meshes.erase(it);
}

State texture(const std::string& txd, const std::string& name, std::shared_ptr<const Picture>& out) {
    return ask<decltype(g_textures), Picture>(g_textures, txd + ":" + name, out, [txd, name](rwmodel::Library* library) {
        const txd::Image* image = library ? library->picture(txd, name) : nullptr;
        return image ? picture_of(*image) : std::shared_ptr<const Picture>();
    });
}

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
    return ask<decltype(g_texts), Picture>(g_texts, key_of(t), out, [t](rwmodel::Library*) {
        txd::Image image;
        return signtext::draw(t, image) ? picture_of(std::move(image)) : std::shared_ptr<const Picture>();
    });
}

}  // namespace sampde::pictures
