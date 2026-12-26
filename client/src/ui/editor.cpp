#include "ui/editor.h"

#include <imgui.h>

#include <atomic>
#include <cfloat>
#include <mutex>

#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/overlay.h"
#include "ui/palette.h"

namespace sampde::editor {
namespace {

// SA-MP's own look: rounded squares with the signs of its icon font, here drawn as lines, and its colours. The dark edge
// of the lines and the darker plates are new: they are seen on bright ground too.
constexpr ImU32 kAxes[3] = {IM_COL32(0x99, 0x99, 0xCC, 255), IM_COL32(0xCC, 0x99, 0x99, 255), IM_COL32(0x99, 0xCC, 0x99, 255)};
constexpr ImU32 kCross = IM_COL32(0xCC, 0x99, 0x99, 255), kText = IM_COL32(0xD4, 0x7B, 0x75, 255), kEdge = IM_COL32(0, 0, 0, 110);
constexpr ImU32 kPlate = IM_COL32(0x22, 0x22, 0x22, 215), kUnder = IM_COL32(0xAA, 0xAA, 0xAA, 255), kChosen = IM_COL32(0x77, 0x44, 0x44, 255);
constexpr ImU32 kIcon = IM_COL32(0xC4, 0xC4, 0xC4, 255), kDark = IM_COL32(0x22, 0x22, 0x22, 255);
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

void dashed(ImDrawList* d, ImVec2 a, ImVec2 b, ImU32 colour, float line, float dash) {
    const float w = b.x - a.x, h = b.y - a.y, length = std::hypot(w, h);
    const int parts = std::max(1, static_cast<int>(std::lround(length / dash)) | 1);  // begins and ends with a dash
    for (int i = 0; i < parts; i += 2) {
        const float from = static_cast<float>(i) / static_cast<float>(parts), to = static_cast<float>(i + 1) / static_cast<float>(parts);
        d->AddLine({a.x + w * from, a.y + h * from}, {a.x + w * to, a.y + h * to}, colour, line);
    }
}

// r: half the side of the plate; back: what shows through the holes of a sign.
void icon(ImDrawList* d, int what, ImVec2 c, float r, ImU32 colour, ImU32 back) {
    const float line = std::max(1.0f, r * 0.13f), head = r * 0.28f;
    switch (what) {
    case kMove:
        for (const ImVec2 way : {ImVec2(1, 0), ImVec2(-1, 0), ImVec2(0, 1), ImVec2(0, -1)}) {
            d->AddLine(c, {c.x + way.x * r * 0.5f, c.y + way.y * r * 0.5f}, colour, line);
            arrow_head(d, {c.x + way.x * r * 0.74f, c.y + way.y * r * 0.74f}, way, head, colour);
        }
        break;
    case kTurn: {
        const float round = r * 0.46f, wide = line * 1.5f, top = c.y - r * 0.14f;
        d->PathLineTo({c.x + round * 0.9f, c.y + r * 0.42f});
        d->PathArcTo({c.x, top}, round, 0, -3.14159f, 20);
        d->PathLineTo({c.x - round * 0.93f, c.y + r * 0.36f});
        d->PathStroke(colour, 0, wide);
        arrow_head(d, {c.x - round * 0.82f, c.y + r * 0.72f}, {0.16f, 0.987f}, head * 1.35f, colour);
        break;
    }
    case kScale: {
        const float w = r * 0.95f, h = r * 0.72f, by = r * 0.24f;
        const ImVec2 a = {std::round(c.x - (w + by) / 2), std::round(c.y - (h + by) / 2)}, b = {a.x + std::round(by), a.y + std::round(by)};
        d->AddRect(a, {a.x + w, a.y + h}, colour, 0, 0, line);
        const ImVec2 e = {b.x + w, b.y + h};
        dashed(d, b, {e.x, b.y}, colour, line, r * 0.16f);
        dashed(d, {e.x, b.y}, e, colour, line, r * 0.16f);
        dashed(d, {b.x, e.y}, e, colour, line, r * 0.16f);
        dashed(d, b, {b.x, e.y}, colour, line, r * 0.16f);
        break;
    }
    case kSave: {  // a diskette
        const float a = r * 0.6f, cut = r * 0.2f;
        const ImVec2 shape[5] = {{c.x - a, c.y - a}, {c.x + a - cut, c.y - a}, {c.x + a, c.y - a + cut}, {c.x + a, c.y + a}, {c.x - a, c.y + a}};
        d->AddConvexPolyFilled(shape, 5, colour);
        d->AddRectFilled({c.x - a * 0.62f, c.y - a * 0.8f}, {c.x + a * 0.5f, c.y - a * 0.22f}, back);
        d->AddRectFilled({c.x + a * 0.08f, c.y - a * 0.72f}, {c.x + a * 0.32f, c.y - a * 0.3f}, colour);
        d->AddCircleFilled({c.x, c.y + a * 0.42f}, a * 0.24f, back, 16);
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
            f.draw->AddLine({a.minus.x, a.minus.y}, {a.plus.x, a.plus.y}, kEdge, line * 2);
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
            if (ours && std::fabs(dx) <= r && std::fabs(dy) <= r) under = spots[i].button;
        }
        if (is_axis(v.dragged)) under = v.dragged;
        for (int i = 0; i < count; ++i) {
            const Spot& s = spots[i];
            const bool axis = is_axis(s.button), chosen = s.button == v.dragged || (!axis && s.button == picture), pointed = !chosen && s.button == under;
            const ImVec2 from = {std::round(s.at.x - r), std::round(s.at.y - r)}, to = {from.x + 2 * r, from.y + 2 * r}, c = {from.x + r, from.y + r};
            const ImU32 colour = pointed ? kDark : axis ? kAxes[s.button] : kIcon;
            f.draw->AddRectFilled(from, to, chosen ? kChosen : pointed ? kUnder : kPlate, r * 0.4f);
            // A handle has the letter of its axis beside the sign.
            const float size = axis ? r * 0.84f : r;
            icon(f.draw, s.picture, axis ? ImVec2(c.x - r * 0.2f, c.y - r * 0.18f) : c, size, colour, chosen ? kChosen : pointed ? kUnder : kDark);
            if (axis && f.font.chat) {
                const char letter[2] = {static_cast<char>('X' + s.button), 0};
                const float high = r * 0.98f;
                const ImVec2 room = f.font.chat->CalcTextSizeA(high, FLT_MAX, 0, letter);
                f.draw->AddText(f.font.chat, high, {to.x - room.x - r * 0.12f, to.y - room.y * 0.94f}, colour, letter);
            }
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
