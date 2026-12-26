#include "game/edit.h"

#include <windows.h>

#include <cmath>
#include <cstdio>

#include "debuglog.h"
#include "game/editrules.h"
#include "game/objects.h"
#include "game/remote.h"
#include "game/world.h"
#include "game/worn.h"
#include "ui/editor.h"
#include "ui/pointer.h"
#include "ui/textdraws.h"

namespace sampde::edit {
namespace {

namespace msg = net::msg;
using namespace editor;
using ped::Vec3;

constexpr uint16_t kLooksAround = 8;  // KEY_SPRINT
constexpr float kPicks = 150.0f;      // metres
constexpr int kNeverPicked = 19300;   // SA-MP's invisible model
constexpr int kSaved = 1, kCancelled = 0, kOnTheWay = 2;

enum class What : uint8_t { Nothing, Object, Worn };
struct State {
    What what = What::Nothing;
    bool player_object = false;
    int id = -1;
    Mode mode = Mode::Move;
    int dragged = kNone;
    Way ways[3];
    Point ends[3];         // of the handles in the last frame
    bool changed = false;  // the server has not heard of it
    uint64_t told_at = 0;
} g;
bool g_picks = false;
int g_under = -1;  // the object under the cursor
std::vector<Answer> g_answers;

float& part(Vec3& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

// Where it is, the axes it is moved along, and those it turns and grows about.
struct Shape {
    Vec3 at, along[3], itself[3];
};
bool shape_of(Shape& s) {
    if (g.what == What::Object) {
        objects::Place p;
        if (!objects::stands(g.id, p)) return false;
        s.at = p.position;
        const Vec3 axes[3] = {p.basis.right, p.basis.forward, p.basis.up};
        for (int i = 0; i < 3; ++i) s.along[i] = s.itself[i] = axes[i];
        return true;
    }
    return worn::where(g.id, s.at, s.along, s.itself);
}

bool answer(int response) {
    Answer a;
    a.response = response;
    a.id = g.id;
    if (g.what == What::Worn) {
        a.kind = Answer::Kind::Worn;
        if (!worn::look(g.id, a.worn)) return false;
    } else {
        a.kind = Answer::Kind::Object;
        a.player_object = g.player_object;
        if (!objects::turned(g.id, a.position, a.degrees)) return false;
    }
    g_answers.push_back(a);
    return true;
}

void let_go() {
    if (!is_axis(g.dragged)) return;
    pointer::let_go(g.ends[g.dragged].x, g.ends[g.dragged].y);
    g.dragged = kNone;
}

void close(int response) {
    if (g.what == What::Nothing) return;
    let_go();
    const bool told = answer(response);
    DLOG("edit: over, the answer is %d%s", response, told ? "" : ", but it is gone: nobody is told");
    g = {};
}

void open(What what, int id, bool player_object) {
    let_go();
    g = {};
    g.what = what;
    g.id = id;
    g.player_object = player_object;
    g_picks = false;
    if (textdraws::selecting()) textdraws::select(false, 0);
    DLOG("edit: %s %d", what == What::Object ? "object" : "worn slot", id);
}

void apply(const Shape& s, float by) {
    const int axis = g.dragged;
    if (g.what == What::Object) {
        Vec3 at, degrees;
        if (!objects::turned(g.id, at, degrees)) return;
        if (g.mode == Mode::Turn) part(degrees, axis) = turned_by(part(degrees, axis), by);
        else at = {at.x + s.along[axis].x * by, at.y + s.along[axis].y * by, at.z + s.along[axis].z * by};
        objects::edit(g.id, at, degrees);
        g.changed = true;
        return;
    }
    msg::AttachedObject w;
    if (!worn::look(g.id, w)) return;
    msg::Vec& v = g.mode == Mode::Move ? w.offset : g.mode == Mode::Turn ? w.rot : w.scale;
    float& f = axis == 0 ? v.x : axis == 1 ? v.y : v.z;
    f = g.mode == Mode::Move ? f + by * kWornShare : g.mode == Mode::Turn ? turned_by(f, by) : scaled_by(f, by);
    worn::edit(g.id, w);
}

Point on_screen(const Vec3& p) {
    world::ScreenPoint s;
    if (!world::to_screen(p, s)) return {};
    return {s.x, s.y, true};
}

void lines(View& v, const Vec3& at, const Vec3 (&along)[3], float size) {
    for (int i = 0; i < 3; ++i) {
        const Vec3& a = along[i];
        v.axes[i].plus = on_screen({at.x + a.x * size, at.y + a.y * size, at.z + a.z * size});
        v.axes[i].minus = on_screen({at.x - a.x * size, at.y - a.y * size, at.z - a.z * size});
    }
}

void editing(View& v, const std::vector<Act>& acts) {
    for (const Act& a : acts) {
        if (a.kind == Act::Kind::Leave) return close(kCancelled);
        if (a.kind == Act::Kind::Down && is_axis(a.button) && !is_axis(g.dragged) && v.mouse) {
            g.dragged = a.button;
            pointer::grab();
        } else if (a.kind == Act::Kind::Up && is_axis(g.dragged)) {
            let_go();
        } else if (a.kind == Act::Kind::Up && a.button == kSave) {
            return close(kSaved);
        } else if (a.kind == Act::Kind::Up && a.button >= kMove && a.button <= kScale) {
            g.mode = a.button == kMove ? Mode::Move : a.button == kTurn ? Mode::Turn : Mode::Scale;
        }
    }
    Shape s;
    if (!shape_of(s)) {
        v.mouse = false;  // it is not here (now)
        return let_go();
    }
    float dx = 0, dy = 0;
    if (!v.mouse) let_go();
    if (is_axis(g.dragged) && pointer::way(dx, dy) && (dx != 0 || dy != 0)) {
        apply(s, change(g.ways[g.dragged], g.mode, dx, dy));
        if (!shape_of(s)) return;
    }
    const uint64_t now = GetTickCount64();
    if (g.changed && now - g.told_at >= kTellEveryMs) {
        g.told_at = now;
        g.changed = false;
        answer(kOnTheWay);
    }
    const Vec3 eye = world::camera();
    const float size = kHandles * std::hypot(s.at.x - eye.x, s.at.y - eye.y, s.at.z - eye.z);
    lines(v, s.at, g.mode == Mode::Move ? s.along : s.itself, size);
    for (int i = 0; i < 3; ++i) {
        g.ends[i] = v.axes[i].plus;
        if (!is_axis(g.dragged) && v.axes[i].plus.seen && v.axes[i].minus.seen) g.ways[i] = way_of(v.axes[i]);
    }
    v.on = v.handles = true;
    v.mode = g.mode;
    v.scales = g.what == What::Worn;
    v.dragged = g.dragged;
}

void picking(View& v, const std::vector<Act>& acts) {
    for (const Act& a : acts) {
        if (a.kind == Act::Kind::Leave) {
            g_picks = false;
            return;
        }
        objects::Place p;
        if (a.kind == Act::Kind::Up && g_under >= 0 && objects::stands(g_under, p)) {
            Answer chosen;
            chosen.kind = Answer::Kind::Chosen;
            chosen.id = g_under;
            chosen.model = objects::model_of(g_under);
            chosen.position = p.position;
            g_answers.push_back(chosen);
        }
    }
    v.on = true;
    g_under = -1;
    float x = 0, y = 0;
    Vec3 way;
    if (!v.mouse || !cursor(x, y) || !world::direction(x, y, way)) return;
    const Vec3 eye = world::camera();
    const int id = objects::id_of(world::object_on(eye, {eye.x + way.x * kPicks, eye.y + way.y * kPicks, eye.z + way.z * kPicks}));
    objects::Place p;
    if (id < 0 || objects::model_of(id) == kNeverPicked || !objects::stands(id, p)) return;
    g_under = id;
    const float away = std::hypot(p.position.x - eye.x, p.position.y - eye.y, p.position.z - eye.z);
    const Vec3 along[3] = {p.basis.right, p.basis.forward, p.basis.up};
    lines(v, p.position, along, 1.0f);
    char text[80];
    snprintf(text, sizeof(text), "[id: %d, type: %d]\nDistance: %.2fm", id, objects::model_of(id), away);
    v.text = text;
    v.at = on_screen(p.position);
}

}  // namespace

bool on_rpc(uint8_t id, net::BitStream in) {
    switch (id) {
    case msg::kObjectSelect:
        close(kCancelled);
        if (textdraws::selecting()) textdraws::select(false, 0);
        g_picks = true;
        DLOG("edit: the player chooses an object");
        return true;
    case msg::kEditCancel:
        leave();
        return true;
    case msg::EditWorn::kId: {
        msg::EditWorn m;
        if (m.read(in)) open(What::Worn, m.slot, false);
        return true;
    }
    case msg::EditObject::kId: {
        msg::EditObject m;
        if (m.read(in)) open(What::Object, m.object, m.player_object);
        return true;
    }
    default: return false;
    }
}

void leave() {
    close(kCancelled);
    g_picks = false;
}

void update(bool in_world, std::vector<Answer>& answers) {
    static std::vector<Act> acts;
    editor::take(acts);
    View v;
    v.mouse = in_world && !(remote::local_input().keys & kLooksAround);
    if (in_world && g.what != What::Nothing) editing(v, acts);
    else if (in_world && g_picks) picking(v, acts);
    // Without a picture it is still open: the escape key leaves it.
    v.on = v.on || g.what != What::Nothing || g_picks;
    publish(v);
    answers.clear();
    answers.swap(g_answers);
}

void reset() {
    let_go();
    g = {};
    g_picks = false;
    g_under = -1;
    g_answers.clear();
    publish({});
}

}  // namespace sampde::edit
