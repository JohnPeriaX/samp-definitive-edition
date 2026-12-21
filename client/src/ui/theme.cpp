#include "ui/theme.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "settings.h"

namespace sampde::theme {
namespace {

std::atomic<int> g_preview{-1};

uint32_t accent_rgb() {
    const int tried = g_preview;
    return static_cast<uint32_t>(tried >= 0 ? tried : settings::get(settings::Key::Accent));
}

float channel(uint32_t rgb, int shift) { return static_cast<float>((rgb >> shift) & 0xFF); }

float luminance(uint32_t rgb) {
    const auto part = [rgb](int shift, float weight) { return weight * std::pow(channel(rgb, shift) / 255, 2.2f); };
    return part(16, 0.2126f) + part(8, 0.7152f) + part(0, 0.0722f);
}

}  // namespace

ImU32 solid(uint32_t rgb) { return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255); }

uint32_t mix(uint32_t rgb, uint32_t with, float part) {
    uint32_t out = 0;
    for (const int shift : {16, 8, 0})
        out |= static_cast<uint32_t>(std::lround(channel(rgb, shift) * (1 - part) + channel(with, shift) * part)) << shift;
    return out;
}

ImU32 accent() { return solid(accent_rgb()); }
// White down to a contrast of 3:1, the least for letters of this size.
ImU32 on_accent() { return luminance(accent_rgb()) <= 0.30f ? kWhite : IM_COL32(16, 17, 19, 255); }
ImU32 accent_light() { return solid(mix(accent_rgb(), 0xFFFFFF, 0.3f)); }
void preview(int rgb) { g_preview = rgb; }

ImU32 fade(ImU32 colour, float alpha) {
    const float a = static_cast<float>(colour >> IM_COL32_A_SHIFT) * std::clamp(alpha, 0.0f, 1.0f);
    return (colour & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a + 0.5f) << IM_COL32_A_SHIFT);
}

float ease(float t) {
    t = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - t * t * t;
}

float glide(float value, float goal, float rate, float dt) {
    const float next = goal + (value - goal) * std::exp(-rate * dt);
    return std::fabs(next - goal) < 0.25f ? goal : next;
}

void panel(ImDrawList* list, const ImVec2& a, const ImVec2& b, float radius, float scale, float alpha) {
    const float down = 6 * scale;
    for (int i = 10; i > 0; --i) {
        const float out = static_cast<float>(i) * 2.4f * scale;
        list->AddRectFilled(ImVec2(a.x - out, a.y - out + down), ImVec2(b.x + out, b.y + out + down),
                            fade(IM_COL32(0, 0, 0, 9), alpha), radius + out);
    }
    const float opacity = static_cast<float>(settings::get(settings::Key::WindowOpacity)) / 100;
    list->AddRectFilled(a, b, fade(IM_COL32(17, 18, 20, 255), alpha * opacity), radius);
    list->AddRect(a, b, fade(IM_COL32(255, 255, 255, 26), alpha), radius, 0, std::max(1.0f, std::round(scale)));
}

bool button(ImDrawList* list, const ImVec2& a, const ImVec2& b, const char* label, const ButtonLook& look) {
    const ImVec2 m = ImGui::GetIO().MousePos;
    const bool over = look.live && m.x >= a.x && m.x < b.x && m.y >= a.y && m.y < b.y;
    const bool down = over && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    list->AddRectFilled(a, b, fade(look.main ? accent() : kWhite, look.main ? look.alpha : look.alpha * 0.10f), look.radius);
    if (over || look.lit)
        list->AddRectFilled(a, b, fade(kWhite, look.alpha * (look.lit ? 0.18f : down ? 0.04f : 0.10f)), look.radius);
    const float size = look.font->FontSize;
    list->AddText(look.font, size, ImVec2(std::round((a.x + b.x - width(look.font, size, label)) / 2),
                                          top_of(look.font, size, (a.y + b.y) / 2)),
                  fade(look.main ? on_accent() : kWhite, look.alpha), label);
    return over && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

float width(ImFont* font, float size, const std::string& text) {
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.data(), text.data() + text.size()).x;
}

float top_of(ImFont* font, float size, float y) {
    const ImFontGlyph* h = font->FindGlyph('H');
    const float k = size / font->FontSize;
    return std::round(y - (h ? (h->Y0 + h->Y1) / 2 * k : size / 2));
}

}  // namespace sampde::theme
