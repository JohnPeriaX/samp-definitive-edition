#include "game/radar.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/radar_icons.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::radar {
namespace {

namespace msg = net::msg;

constexpr int kIcons = 256;           // SetPlayerMapIcon IDs fit in one byte
constexpr size_t kMostMarkers = 90;   // the game has 175 blips for everything; the nearest players get them
constexpr uint32_t kCheckpointRed = 0xAA0000FF;  // colour 1005 of samp.dll's radar table (0x100ad570)
constexpr int kDisplayBlipOnly = 2;   // on the radar and the map, nothing above the head
constexpr ULONGLONG kFarForgetMs = 10000;
constexpr int kLastPicture = 63;

struct Icon {
    bool want = false, dirty = false;
    msg::Vec pos;
    int type = 0, style = 0;
    uint32_t colour = 0;
    int32_t blip = -1;
};

struct Checkpoint {
    bool want = false, dirty = false;
    int type = 0;
    msg::Vec pos, next;
    float size = 0;
    int32_t blip = -1, handle = -1;
};

struct Far {
    float x = 0, y = 0, z = 0;
    ULONGLONG at = 0;
};

struct Marker {
    bool on_ped = false;
    int32_t ped = -1;          // the char it is on
    float x = 0, y = 0, z = 0;  // where it is, for one far away
    uint32_t colour = 0;
    int32_t blip = -1;
};

uint32_t g_mode = 1;  // ShowPlayerMarkers
Icon g_icons[kIcons];
Checkpoint g_check, g_race;
std::map<int, Far> g_far;        // players far away, by id
std::map<int, Marker> g_marks;   // by player id
bool g_clear = false;
ULONGLONG g_icon_retry_at = 0;

void remove_blip(int32_t& blip) {
    if (blip >= 0) native::Command(0x0164).i(blip).run();  // remove_blip
    blip = -1;
}

// A blip at a place: a sprite (0 = the plain square, coloured), seen from anywhere or only nearby.
// 04CE: a blip for a place, without SA's contact point sphere
int32_t coord_blip(const msg::Vec& p, int sprite) {
    native::Command c(0x04CE);
    c.f(p.x).f(p.y).f(p.z).i(sprite).out();
    c.run();
    return c.out_int();
}

void set_colour(int32_t blip, uint32_t colour) {
    if (blip >= 0) native::Command(0x0165).i(blip).i(static_cast<int32_t>(colour)).run();  // change_blip_colour
}

// A coloured square, as samp.dll makes each of its own: scale 3, or 2 for the game's own colours (below 1004). Without
// the scale it is 1, a third of the size here.
void paint_square(int32_t blip, uint32_t colour) {
    set_colour(blip, colour);
    if (blip >= 0) native::Command(0x0168).i(blip).i(colour >= 1004u ? 3 : 2).run();  // change_blip_scale
}

void make_icon(Icon& i) {
    if (i.type > kLastPicture) return;  // the game would look its name up behind the end of the list
    // As samp.dll's CreateRadarMarkerIcon (0x1009c350): MAPICON_LOCAL 0 (and any other) 04CE, GLOBAL 1 02A8,
    // LOCAL_CHECKPOINT 2 0570, GLOBAL_CHECKPOINT 3 02A7. 0570 and 02A7 are SA's contact points, with the red sphere in
    // the world: a local icon made with 0570 put a glowing red cylinder at every house. Type 0 is a plain square.
    static const uint16_t kOps[4] = {0x04CE, 0x02A8, 0x0570, 0x02A7};
    native::Command c(i.style >= 1 && i.style <= 3 ? kOps[i.style] : 0x04CE);
    c.f(i.pos.x).f(i.pos.y).f(i.pos.z).i(i.type).out();
    c.run();
    i.blip = c.out_int();
    if (i.type == 0) paint_square(i.blip, i.colour);
}

void make_checkpoint(Checkpoint& c, bool race) {
    if (race) {
        native::Command make(0x06D5);  // create_checkpoint: type, place, where it points, radius
        make.i(c.type).f(c.pos.x).f(c.pos.y).f(c.pos.z).f(c.next.x).f(c.next.y).f(c.next.z).f(c.size).out();
        make.run();
        c.handle = make.out_int();
    }
    c.blip = coord_blip(c.pos, 0);
    paint_square(c.blip, kCheckpointRed);
}

void drop_checkpoint(Checkpoint& c) {
    if (c.handle >= 0) native::Command(0x06D6).i(c.handle).run();  // delete_checkpoint
    c.handle = -1;
    remove_blip(c.blip);
}

void clear_all() {
    g_icon_retry_at = 0;
    for (Icon& i : g_icons) {
        remove_blip(i.blip);
        i = Icon();
    }
    drop_checkpoint(g_check);
    drop_checkpoint(g_race);
    g_check = Checkpoint();
    g_race = Checkpoint();
    for (auto& [id, m] : g_marks) remove_blip(m.blip);
    g_marks.clear();
    g_far.clear();
}

// In SA-MP the whole map is open from the start.
void open_map() {
    int32_t& revealed = mem::at<int32_t>(off::kZonesRevealed);
    if (revealed >= static_cast<int32_t>(off::kZonesVisitedSize)) return;
    SLOG("radar: the map is open, %d of its %d squares were", revealed, static_cast<int>(off::kZonesVisitedSize));
    memset(&mem::at<uint8_t>(off::kZonesVisited), 1, off::kZonesVisitedSize);
    revealed = static_cast<int32_t>(off::kZonesVisitedSize);
}

float distance2(float x, float y, const ped::Vec3& b) {
    const float dx = x - b.x, dy = y - b.y;
    return dx * dx + dy * dy;
}

}  // namespace

void configure(const net::ServerInfo& server) {
    g_mode = server.player_markers;
    SLOG("radar: player markers %s", g_mode == 0 ? "off" : g_mode == 2 ? "for the players near us" : "for everybody");
}

bool on_rpc(uint8_t id, const net::BitStream& data) {
    net::BitStream in = data;
    switch (id) {
    case msg::MapIconSet::kId: {
        msg::MapIconSet m;
        if (m.read(in)) {
            Icon& i = g_icons[m.id];
            i.want = i.dirty = true;
            i.pos = m.pos;
            i.type = m.type;
            i.style = m.style;
            i.colour = m.colour;
        }
        return true;
    }
    case msg::MapIconRemove::kId: {
        msg::MapIconRemove m;
        if (m.read(in)) {
            g_icons[m.id].want = false;
            g_icons[m.id].dirty = true;
        }
        return true;
    }
    case msg::CheckpointSet::kId: {
        msg::CheckpointSet m;
        if (m.read(in)) {
            g_check.want = g_check.dirty = true;
            g_check.pos = m.pos;
            g_check.size = m.size;
        }
        return true;
    }
    case 37:  // DisableCheckpoint
        g_check.want = false;
        g_check.dirty = true;
        return true;
    case msg::RaceCheckpointSet::kId: {
        msg::RaceCheckpointSet m;
        if (m.read(in)) {
            g_race.want = g_race.dirty = true;
            g_race.type = m.type;
            g_race.pos = m.pos;
            g_race.next = m.next;
            g_race.size = m.size;
        }
        return true;
    }
    case msg::kRaceCheckpointHide:
        g_race.want = false;
        g_race.dirty = true;
        return true;
    default:
        return false;
    }
}

void on_markers(const net::BitStream& data) {
    net::BitStream in = data;
    uint32_t count = 0;
    if (!in.read_u32(count)) return;
    const ULONGLONG now = GetTickCount64();
    for (uint32_t n = 0; n < count && n < 1004; ++n) {
        uint16_t id = 0;
        bool shown = false;
        if (!in.read_u16(id) || !in.read_bit(shown)) return;
        if (!shown) {
            g_far.erase(id);
            continue;
        }
        uint16_t x = 0, y = 0, z = 0;
        if (!in.read_u16(x) || !in.read_u16(y) || !in.read_u16(z)) return;
        Far& f = g_far[id];
        f.x = static_cast<int16_t>(x);
        f.y = static_cast<int16_t>(y);
        f.z = static_cast<int16_t>(z);
        f.at = now;
    }
}

void run(const std::vector<Player>& players, int32_t me, const ped::Vec3& me_at) {
    if (g_clear) {
        g_clear = false;
        clear_all();
    }
    open_map();

    const ULONGLONG now = GetTickCount64();
    detail::update_icons(g_icons, static_cast<std::uint64_t>(now), g_icon_retry_at, remove_blip, make_icon,
                         [](const Icon& icon) { return icon.type <= kLastPicture; });

    // The checkpoint is the game's locate cylinder, drawn while it is asked for each frame.
    if (g_check.dirty) {
        g_check.dirty = false;
        drop_checkpoint(g_check);
        if (g_check.want) make_checkpoint(g_check, false);
    }
    if (g_check.want && me >= 0) {
        const float r = g_check.size;
        native::Command(0x00FE).i(me).f(g_check.pos.x).f(g_check.pos.y).f(g_check.pos.z).f(r).f(r).f(r).i(1).run();
    }
    if (g_race.dirty) {
        g_race.dirty = false;
        drop_checkpoint(g_race);
        if (g_race.want) make_checkpoint(g_race, true);
    }

    // The players' markers: on the ped of one streamed in, at its place of the markers packet for one far away.
    struct Want {
        int id;
        Marker m;
        float d2;
    };
    std::vector<Want> wants;
    if (g_mode != 0) {
        for (const Player& p : players) {
            if ((p.colour & 0xFF) == 0) continue;
            Want w{p.id, {}, 0};
            w.m.colour = p.colour;
            if (p.handle >= 0) {
                w.m.on_ped = true;
                w.m.ped = p.handle;
                const auto last = g_far.find(p.id);
                w.d2 = last != g_far.end() ? distance2(last->second.x, last->second.y, me_at) : 0;
            } else if (g_mode == 1) {
                const auto last = g_far.find(p.id);
                if (last == g_far.end() || now - last->second.at > kFarForgetMs) continue;
                w.m.x = last->second.x;
                w.m.y = last->second.y;
                w.m.z = last->second.z;
                w.d2 = distance2(w.m.x, w.m.y, me_at);
            } else {
                continue;
            }
            wants.push_back(w);
        }
        std::sort(wants.begin(), wants.end(), [](const Want& a, const Want& b) { return a.d2 < b.d2; });
        if (wants.size() > kMostMarkers) wants.resize(kMostMarkers);
    }
    std::map<int, Marker> next;
    for (const Want& w : wants) {
        Marker m = w.m;
        const auto old = g_marks.find(w.id);
        if (old != g_marks.end()) {
            const Marker& o = old->second;
            const bool same_place = o.on_ped ? m.on_ped && o.ped == m.ped
                                             : !m.on_ped && o.x == m.x && o.y == m.y && o.z == m.z;
            if (same_place && o.blip >= 0) {
                m.blip = o.blip;
                if (o.colour != m.colour) set_colour(m.blip, m.colour);
            } else {
                Marker gone = o;
                remove_blip(gone.blip);
            }
            g_marks.erase(old);
        }
        if (m.blip < 0) {
            if (m.on_ped) {
                native::Command make(0x0187);  // add_blip_for_char
                make.i(m.ped).out();
                make.run();
                m.blip = make.out_int();
                if (m.blip >= 0) native::Command(0x018B).i(m.blip).i(kDisplayBlipOnly).run();  // change_blip_display
                set_colour(m.blip, m.colour);
            } else {
                m.blip = coord_blip({m.x, m.y, m.z}, 0);
                paint_square(m.blip, m.colour);
            }
        }
        next[w.id] = m;
    }
    for (auto& [id, m] : g_marks) remove_blip(m.blip);  // players without a marker now
    g_marks.swap(next);
}

const Checkpoint* the_goal() {
    for (const Checkpoint* c : {&g_check, &g_race})
        if (c->want && c->blip >= 0) return c;
    return nullptr;
}

bool goal(ped::Vec3& at) {
    const Checkpoint* c = the_goal();
    if (c) at = {c->pos.x, c->pos.y, c->pos.z};
    return c != nullptr;
}

int32_t goal_blip() {
    const Checkpoint* c = the_goal();
    return c ? c->blip : -1;
}

void reset() {
    g_clear = true;
    g_mode = 1;
}

}  // namespace sampde::radar
