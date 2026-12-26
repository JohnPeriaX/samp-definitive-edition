#include "game/tags.h"

#include <windows.h>

#include <cmath>
#include <map>
#include <memory>
#include <set>

#include "game/camera.h"
#include "game/vehicles.h"
#include "game/world.h"
#include "keynames.h"
#include "log.h"
#include "net/messages.h"
#include "settings.h"
#include "ui/labels.h"

namespace sampde::tags {
namespace {

using labels::Lines;
using ped::Vec3;

constexpr size_t kBubbleWidth = 36;     // characters per line
constexpr ULONGLONG kPausedAfterMs = 250;  // the game clock stands still for so long: its menu is open

struct Label {
    net::msg::LabelShow info;
    std::shared_ptr<const Lines> lines;
};

struct Bubble {
    std::shared_ptr<const Lines> lines;
    float distance = 0;
    ULONGLONG until = 0;
};

struct Name {
    std::string name;
    uint32_t rgb = 0;
    std::shared_ptr<const Lines> lines;
};

net::ServerInfo g_server;
std::map<uint16_t, Label> g_labels;
std::map<uint16_t, Bubble> g_bubbles;  // by player
std::set<uint16_t> g_hidden_tags;
std::map<int, Name> g_names;           // parsed name tags
uint32_t g_last_frame = 0;
uint32_t g_last_clock = 0;
ULONGLONG g_clock_moved_at = 0;
bool g_shown = false;

float distance(const Vec3& a, const Vec3& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

// Breaks a bubble at the spaces. Colour codes take no room.
std::string wrap(const std::string& text) {
    std::string out;
    size_t column = 0;
    for (size_t k = 0; k < text.size(); ++k) {
        if (text[k] == '{' && k + 7 < text.size() && text[k + 7] == '}') {
            out.append(text, k, 8);
            k += 7;
            continue;
        }
        if (text[k] == ' ' && column >= kBubbleWidth) {
            out += '\n';
            column = 0;
            continue;
        }
        column = text[k] == '\n' ? 0 : column + 1;
        out += text[k];
    }
    return out;
}

const PlayerView* find(const std::vector<PlayerView>& players, uint16_t id) {
    for (const PlayerView& p : players) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void add_players(std::vector<labels::Item>& items, const std::vector<PlayerView>& players, const Vec3& eye) {
    for (const PlayerView& p : players) {
        const float d = distance(eye, p.head);
        const uint16_t id = static_cast<uint16_t>(p.id);
        world::ScreenPoint at;
        if (const auto bubble = g_bubbles.find(id); bubble != g_bubbles.end() && d <= bubble->second.distance) {
            const Vec3 over = {p.head.x, p.head.y,
                               p.head.z + bubble_lift(d, static_cast<int>(bubble->second.lines->size()))};
            if (world::to_screen(over, at)) {
                labels::Item item;
                item.x = at.x;
                item.y = at.y;
                item.distance = d;
                item.lines = bubble->second.lines;
                items.push_back(std::move(item));
            }
        }
        if (settings::get(settings::Key::NameTags) && g_server.name_tags && d <= g_server.name_tag_distance &&
            !g_hidden_tags.count(id) && world::to_screen({p.head.x, p.head.y, p.head.z + name_lift(d)}, at) &&
            (g_server.name_tags_through_walls || world::in_sight(eye, p.head))) {
            labels::Item item;
            item.anchor = labels::Anchor::Tag;
            item.x = at.x;
            item.y = at.y;
            item.distance = d;
            Name& n = g_names[p.id];
            if (!n.lines || n.name != p.name || n.rgb != p.rgb) {
                n.name = p.name;
                n.rgb = p.rgb;
                n.lines = labels::prepare(p.name + " (" + std::to_string(p.id) + ")", p.rgb);
            }
            item.lines = n.lines;
            item.health = p.health;
            item.armour = p.armour;
            item.paused = p.paused && settings::get(settings::Key::PausedSign);
            items.push_back(std::move(item));
        }
    }
}

void add_labels(std::vector<labels::Item>& items, const std::vector<PlayerView>& players, const Vec3& eye,
                const Vec3& me) {
    for (const auto& [id, label] : g_labels) {
        const net::msg::LabelShow& l = label.info;
        if (l.text.empty()) continue;
        Vec3 at = {l.pos.x, l.pos.y, l.pos.z};
        Vec3 from = at;  // the distance counts to whom it is on, not to the text
        if (l.player != net::msg::kNobody) {
            const PlayerView* p = find(players, l.player);
            if (!p) continue;  // not streamed in, or it is us
            from = p->head;
            at = {p->head.x + l.pos.x, p->head.y + l.pos.y, p->head.z + l.pos.z + label_lift(distance(eye, p->head))};
        } else if (l.vehicle != net::msg::kNobody) {
            if (!vehicles::place(l.vehicle, from)) continue;
            vehicles::point(l.vehicle, {l.pos.x, l.pos.y, l.pos.z}, at);  // turns with it
        }
        if (distance(me, from) > l.distance) continue;
        world::ScreenPoint point;
        if (!world::to_screen(at, point)) continue;
        if (l.test_los && !world::in_sight(eye, at)) continue;
        labels::Item item;
        item.x = point.x;
        item.y = point.y;
        item.alpha = static_cast<float>(l.colour & 0xFF) / 255.0f;
        item.distance = distance(eye, at);
        item.lines = label.lines;
        items.push_back(std::move(item));
    }
}

}  // namespace

void configure(const net::ServerInfo& server) { g_server = server; }

void reset() {
    g_labels.clear();
    g_bubbles.clear();
    g_hidden_tags.clear();
    g_names.clear();
    clear();
}

bool on_rpc(uint8_t id, net::BitStream in) {
    using namespace net::msg;
    bool ok = true;
    if (id == LabelShow::kId) {
        Label label;
        if ((ok = label.info.read(in))) {
            label.lines = labels::prepare(keynames::insert(label.info.text), label.info.colour >> 8);
            g_labels[label.info.id] = std::move(label);
        }
    } else if (id == LabelHide::kId) {
        LabelHide m;
        if ((ok = m.read(in))) g_labels.erase(m.id);
    } else if (id == ChatBubble::kId) {
        ChatBubble m;
        if ((ok = m.read(in)))
            g_bubbles[m.player] = {labels::prepare(wrap(m.text), m.colour >> 8), m.distance, GetTickCount64() + m.time_ms};
    } else if (id == ShowNameTag::kId) {
        ShowNameTag m;
        if ((ok = m.read(in))) {
            if (m.show) g_hidden_tags.erase(m.player);
            else g_hidden_tags.insert(m.player);
        }
    } else {
        return false;
    }
    if (!ok) SLOG("tags: rpc %u does not parse", id);
    return true;
}

struct Note {
    std::string text;
    uint32_t rgb = 0;
    std::shared_ptr<const labels::Lines> lines;
};
std::map<int, Note> g_notes;  // parsed /dl texts

void add_vehicles(std::vector<labels::Item>& items, const std::vector<VehicleNote>& vehicles, const Vec3& eye) {
    for (const VehicleNote& v : vehicles) {
        world::ScreenPoint at;
        if (!world::to_screen(v.position, at)) continue;
        Note& n = g_notes[v.id];
        if (!n.lines || n.text != v.text || n.rgb != v.rgb) {
            n.text = v.text;
            n.rgb = v.rgb;
            n.lines = labels::prepare(v.text, v.rgb);
        }
        labels::Item item;
        item.x = at.x;
        item.y = at.y;
        item.distance = distance(eye, v.position);
        item.lines = n.lines;
        items.push_back(item);
    }
}

void update(const std::vector<PlayerView>& players, const std::vector<VehicleNote>& vehicles) {
    if (world::frame() == g_last_frame) return;
    g_last_frame = world::frame();
    const ULONGLONG now = GetTickCount64();
    if (world::time_ms() != g_last_clock) {
        g_last_clock = world::time_ms();
        g_clock_moved_at = now;
    }
    const uintptr_t local = ped::local();
    if (!local || now - g_clock_moved_at > kPausedAfterMs) {
        clear();
        return;
    }
    for (auto it = g_bubbles.begin(); it != g_bubbles.end();) it = now >= it->second.until ? g_bubbles.erase(it) : ++it;

    const Vec3 eye = world::camera();
    std::vector<labels::Item> items;
    add_players(items, players, eye);
    add_labels(items, players, eye, camera::spectating() ? eye : ped::position(local));
    add_vehicles(items, vehicles, eye);
    g_shown = !items.empty();
    labels::publish(std::move(items));
}

void clear() {
    if (g_shown) labels::publish({});
    g_shown = false;
}

}  // namespace sampde::tags
