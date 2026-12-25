#include "ui/editor.h"

#include <imgui.h>

#include <atomic>
#include <mutex>

#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/overlay.h"
#include "ui/palette.h"
#include "ui/theme.h"

namespace sampde::editor {
namespace {

// SA-MP's colours of the axes, a little stronger: the picture of this game is brighter.
constexpr ImU32 kAxes[3] = {IM_COL32(126, 140, 240, 255), IM_COL32(236, 118, 112, 255), IM_COL32(118, 212, 124, 255)};
constexpr ImU32 kCross = IM_COL32(236, 118, 112, 255), kText = IM_COL32(230, 150, 144, 255);
constexpr ImU32 kPlate = IM_COL32(18, 20, 24, 205), kUnder = IM_COL32(74, 80, 92, 235), kIcon = IM_COL32(214, 218, 224, 255);
constexpr float kRadius = 17, kGap = 6;  // pixels at 1080 lines

std::mutex g_mutex;
View g_view;               // under g_mutex: game thread -> render thread
std::vector<Act> g_acts;   // under g_mutex: the other way
float g_x = 0, g_y = 0;    // under g_mutex: the cursor
bool g_inside = false;     // under g_mutex
std::atomic<bool> g_on{false}, g_mouse{false};
bool g_escape = false;     // the key is down and was ours, game thread

void act(Act::Kind kind, int button) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_acts.push_back({kind, button});
}

void arrow_head(ImDrawList* d, ImVec2 tip, ImVec2 way, float size, ImU32 colour) {
    const ImVec2 side = {-way.y, way.x}, back = {tip.x - way.x * size, tip.y - way.y * size};
    d->AddTriangleFilled(tip, {back.x + side.x * size * 0.75f, back.y + side.y * size * 0.75f},
                         {back.x - side.x * size * 0.75f, back.y - side.y * size * 0.75f}, colour);
}

// r: of the circle the picture stands in.
void icon(ImDrawList* d, int what, ImVec2 c, float r, ImU32 colour) {
    const float line = r * 0.16f, head = r * 0.3f;
    switch (what) {
    case kMove:
        for (const ImVec2 way : {ImVec2(1, 0), ImVec2(-1, 0), ImVec2(0, 1), ImVec2(0, -1)}) {
            d->AddLine(c, {c.x + way.x * r * 0.45f, c.y + way.y * r * 0.45f}, colour, line);
            arrow_head(d, {c.x + way.x * r * 0.7f, c.y + way.y * r * 0.7f}, way, head, colour);
        }
        break;
    case kTurn: {
        const float round = r * 0.5f;
        d->PathArcTo(c, round, -0.9f, 3.9f, 24);
        d->PathStroke(colour, 0, line);
        const float end = -0.9f;
        const ImVec2 at = {c.x + std::cos(end) * round, c.y + std::sin(end) * round}, way = {std::sin(end), -std::cos(end)};
        arrow_head(d, {at.x + way.x * head * 0.9f, at.y + way.y * head * 0.9f}, way, head * 1.1f, colour);
        break;
    }
    case kScale: {
        const float a = r * 0.55f, b = r * 0.1f;
        d->AddRect({c.x - a, c.y - b}, {c.x + b, c.y + a}, colour, 0, 0, line);
        d->AddLine({c.x - b, c.y + b}, {c.x + a * 0.7f, c.y - a * 0.7f}, colour, line);
        arrow_head(d, {c.x + a, c.y - a}, {0.7071f, -0.7071f}, head, colour);
        break;
    }
    case kSave: {
        const float a = r * 0.52f;
        d->AddLine({c.x - a, c.y + a * 0.05f}, {c.x - a * 0.25f, c.y + a * 0.75f}, colour, line * 1.3f);
        d->AddLine({c.x - a * 0.25f, c.y + a * 0.75f}, {c.x + a, c.y - a * 0.65f}, colour, line * 1.3f);
        break;
    }
    default: break;
    }
}

}  // namespace

void publish(const View& view) {
    g_on = view.on;
    g_mouse = view.on && view.mouse;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_view = view;
    if (!view.on) g_acts.clear();
}

void take(std::vector<Act>& out) {
    out.clear();
    std::lock_guard<std::mutex> lock(g_mutex);
    out.swap(g_acts);
}

bool cursor(float& x, float& y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    x = g_x, y = g_y;
    return g_inside;
}

bool wants_pointer() { return g_mouse; }

bool handle_message(const MSG& msg) {
    if (msg.wParam != VK_ESCAPE) return false;
    if (msg.message == WM_KEYUP && g_escape) {
        g_escape = false;
        return true;
    }
    if (msg.message != WM_KEYDOWN || !g_on || !overlay::hud_visible()) return false;
    if (!g_escape) act(Act::Kind::Leave, kNone);
    g_escape = true;
    return true;
}

void draw(const overlay::Frame& f) {
    View v;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        v = g_view;
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool ours = v.on && v.mouse && mouse.x > -1e6f && !dialog::is_open() && !palette::is_open() && !chat::has_mouse();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_x = mouse.x, g_y = mouse.y, g_inside = ours;
    }
    if (!v.on) return;
    int under = kNone;
    bool all_seen = true;
    for (const Axis& a : v.axes) all_seen = all_seen && a.plus.seen && a.minus.seen;
    if (all_seen) {
        const float line = std::max(1.0f, 2 * f.scale);
        for (int i = 0; i < 3; ++i) {
            const Axis& a = v.axes[i];
            f.draw->AddLine({a.minus.x, a.minus.y}, {a.plus.x, a.plus.y}, v.handles ? kAxes[i] : kCross, line);
        }
    }
    if (all_seen && v.handles) {
        const float r = kRadius * f.scale;
        struct Spot {
            int button, picture;
            ImVec2 at;
        } spots[7];
        int count = 0;
        const int picture = v.mode == Mode::Move ? kMove : v.mode == Mode::Turn ? kTurn : kScale;
        for (int i = 0; i < 3; ++i) spots[count++] = {i, picture, {v.axes[i].plus.x, v.axes[i].plus.y}};
        const int row = v.scales ? 4 : 3;
        const float step = 2 * r + kGap * f.scale;
        float x = v.axes[2].minus.x - step * static_cast<float>(row - 1) / 2;
        const float y = v.axes[2].minus.y + r + kGap * f.scale;
        for (const int b : {kMove, kTurn, kScale, kSave}) {
            if (b == kScale && !v.scales) continue;
            spots[count++] = {b, b, {x, y}};
            x += step;
        }
        for (int i = 0; i < count; ++i) {
            const float dx = mouse.x - spots[i].at.x, dy = mouse.y - spots[i].at.y;
            if (ours && dx * dx + dy * dy <= r * r) under = spots[i].button;
        }
        if (is_axis(v.dragged)) under = v.dragged;
        for (int i = 0; i < count; ++i) {
            const Spot& s = spots[i];
            const bool axis = is_axis(s.button), chosen = s.button == v.dragged || (!axis && s.button == picture);
            f.draw->AddCircleFilled(s.at, r, chosen ? theme::accent() : s.button == under ? kUnder : kPlate, 32);
            f.draw->AddCircle(s.at, r, axis ? kAxes[s.button] : IM_COL32(255, 255, 255, 40), 32, std::max(1.0f, 1.5f * f.scale));
            icon(f.draw, s.picture, s.at, r, chosen ? theme::on_accent() : axis ? kAxes[s.button] : kIcon);
        }
    }
    if (!v.text.empty() && v.at.seen && f.font.chat) {
        const float size = 18 * f.ui;
        const ImVec2 at = {v.at.x, v.at.y};
        f.draw->AddText(f.font.chat, size, {at.x + 1, at.y + 1}, IM_COL32(0, 0, 0, 255), v.text.c_str());
        f.draw->AddText(f.font.chat, size, at, kText, v.text.c_str());
    }
    if (ours && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) act(Act::Kind::Down, under);
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) act(Act::Kind::Up, under);
}

}  // namespace sampde::editor
