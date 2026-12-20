#include "ui/labels.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <mutex>

#include "ui/overlay.h"

namespace sampde::labels {
namespace {

std::mutex g_mutex;
std::vector<Item> g_items;

// SA-MP's bars, in pixels at 1080p.
constexpr float kBarWidth = 40, kBarHeight = 6;
constexpr ImU32 kBorder = IM_COL32(0, 0, 0, 255);
constexpr ImU32 kHealth = IM_COL32(0xB9, 0x22, 0x28, 255), kHealthBack = IM_COL32(0x4B, 0x0B, 0x14, 255);
constexpr ImU32 kArmour = IM_COL32(0xC8, 0xC8, 0xC8, 255), kArmourBack = IM_COL32(0x28, 0x28, 0x28, 255);

void bar(ImDrawList* list, float x, float y, float w, float h, float part, ImU32 colour, ImU32 back) {
    part = std::clamp(part, 0.0f, 1.0f);
    list->AddRectFilled(ImVec2(x - 1, y - 1), ImVec2(x + w + 1, y + h + 1), kBorder);
    list->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), back);
    const float filled = std::round(w * part);
    if (filled > 0) list->AddRectFilled(ImVec2(x, y), ImVec2(x + filled, y + h), colour);
}

}  // namespace

std::shared_ptr<const Lines> prepare(const std::string& server_text, uint32_t rgb) {
    return std::make_shared<const Lines>(text::parse_lines(server_text, rgb));
}

void publish(std::vector<Item> items) {
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.distance > b.distance; });
    std::lock_guard<std::mutex> lock(g_mutex);
    g_items.swap(items);
}

// SA-MP's sign of a paused player: a small hourglass, centred on x, y.
void hourglass(ImDrawList* list, float x, float y, float h) {
    const float a = h * 0.3f, cap = std::max(1.0f, std::round(h * 0.12f)), top = y - h / 2, bottom = y + h / 2;
    const float o = std::max(1.0f, std::round(h * 0.08f));  // shadow
    for (int pass = 0; pass < 2; ++pass) {
        const float d = pass == 0 ? o : 0;
        const ImU32 c = pass == 0 ? IM_COL32(0, 0, 0, 200) : IM_COL32(255, 255, 255, 235);
        list->AddRectFilled(ImVec2(x - a - cap / 2 + d, top + d), ImVec2(x + a + cap / 2 + d, top + cap + d), c);
        list->AddRectFilled(ImVec2(x - a - cap / 2 + d, bottom - cap + d), ImVec2(x + a + cap / 2 + d, bottom + d), c);
        list->AddTriangleFilled(ImVec2(x - a + d, top + cap + d), ImVec2(x + a + d, top + cap + d), ImVec2(x + d, y + d), c);
        list->AddTriangleFilled(ImVec2(x + d, y + d), ImVec2(x + a + d, bottom - cap + d), ImVec2(x - a + d, bottom - cap + d), c);
    }
}

void draw(const overlay::Frame& f) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const float size = f.font.chat->FontSize;
    const float step = std::round(size * 1.08f);
    // A black edge that grows with the letters: one pixel is lost in the bright light of this game at high resolutions.
    const text::Paint paint{std::max(1.0f, std::round(size / 16.0f))};
    for (const Item& item : g_items) {
        if (!item.lines) continue;
        float y = item.y;
        const float height = step * static_cast<float>(item.lines->size());
        if (item.anchor != Anchor::Top) y -= item.anchor == Anchor::Centre ? height / 2 : height;
        bool first = true;
        for (const text::Rich& line : *item.lines) {
            if (!line.empty()) {
                const float w = text::width(f.font.chat, size, line);
                text::draw(f.draw, f.font.chat, size, ImVec2(item.x - w / 2, y), line, paint);
                if (first && item.paused) hourglass(f.draw, std::round(item.x - w / 2 - size * 0.5f), y + step / 2, size * 0.7f);
            }
            first = false;
            y += step;
        }
        if (item.health < 0) continue;
        const float scale = std::max(f.scale, 0.67f);
        const float w = std::round(kBarWidth * scale), h = std::round(kBarHeight * scale);
        const float x = std::round(item.x - w / 2);
        y = std::round(y + 2 * scale);
        if (item.armour > 0) {
            bar(f.draw, x, y, w, h, item.armour / 100.0f, kArmour, kArmourBack);
            y += h + std::round(3 * scale);
        }
        bar(f.draw, x, y, w, h, item.health / 100.0f, kHealth, kHealthBack);
    }
}

}  // namespace sampde::labels
