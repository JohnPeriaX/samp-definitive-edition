#include "ui/signtext.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "servertext.h"

namespace sampde::signtext {
namespace {

constexpr int kFiner = 2;

struct Run {
    std::wstring text;
    uint32_t colour;  // ARGB
};

bool code_at(const std::string& s, size_t i, uint32_t& rgb) {  // {RRGGBB}
    if (i + 8 > s.size() || s[i] != '{' || s[i + 7] != '}') return false;
    uint32_t v = 0;
    for (size_t k = i + 1; k < i + 7; ++k) {
        const char c = s[k];
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        v = v << 4 | static_cast<uint32_t>(d);
    }
    rgb = v;
    return true;
}

// What comes after a code is solid, however faint or unseen the text's own colour is (samp.dll R3 0x73456): servers give 0
// for that one and put codes into the text.
std::vector<std::vector<Run>> lines_of(const Text& t) {
    std::vector<std::vector<Run>> lines(1);
    uint32_t colour = t.colour;
    std::string run;
    const auto flush = [&] {
        if (!run.empty()) lines.back().push_back({text::widen_server(run), colour});
        run.clear();
    };
    for (size_t i = 0; i < t.text.size(); ++i) {
        uint32_t next = 0;
        if (code_at(t.text, i, next)) {
            flush();
            colour = 0xFF000000 | next;
            i += 7;
        } else if (t.text[i] == '\n') {
            flush();
            lines.emplace_back();
        } else if (t.text[i] != '\r') {
            run.push_back(t.text[i]);
        }
    }
    flush();
    return lines;
}

}  // namespace

bool size_of(uint8_t size, int& width, int& height) {
    static const struct { uint8_t size; int w, h; } kSizes[] = {
        {10, 32, 32},   {20, 64, 32},   {30, 64, 64},   {40, 128, 32},  {50, 128, 64},   {60, 128, 128},  {70, 256, 32},
        {80, 256, 64},  {90, 256, 128}, {100, 256, 256}, {110, 512, 64}, {120, 512, 128}, {130, 512, 256}, {140, 512, 512}};
    for (const auto& s : kSizes) {
        if (s.size != size) continue;
        width = s.w;
        height = s.h;
        return true;
    }
    return false;
}

bool draw(const Text& t, txd::Image& out) {
    int w = 0, h = 0;
    if (!size_of(t.size, w, h)) return false;
    w *= kFiner;
    h *= kFiner;

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    // D3DXCreateFont(height, 0, bold ? 700 : 400, 1 mip, not italic, any charset, defaults, face)
    const HFONT font = CreateFontW(std::clamp(t.font_size, 1, 255) * kFiner, 0, 0, 0, t.bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE,
                                   FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE, text::widen_server(t.font).c_str());
    const bool ok = dc && bitmap && font;
    if (ok) {
        const HGDIOBJ old_bitmap = SelectObject(dc, bitmap), old_font = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        SetTextAlign(dc, TA_LEFT | TA_TOP);
        TEXTMETRICW metrics = {};
        GetTextMetricsW(dc, &metrics);

        const size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
        const uint32_t see_through = t.back == 0 ? 0 : 0xFF;  // with a background samp.dll's picture has no alpha at all
        out = txd::Image{};
        out.format = txd::Format::BGRA8;
        out.width = w;
        out.height = h;
        out.pitch = static_cast<uint32_t>(w) * 4;
        out.alpha = t.back == 0;
        out.data.resize(pixels * 4);
        const uint32_t under = ((t.back ? t.back : t.colour) & 0xFFFFFF) | see_through << 24;  // the letters' soft edges: their own colour
        for (size_t i = 0; i < pixels; ++i) memcpy(&out.data[i * 4], &under, 4);

        // DT_NOCLIP, with DT_CENTER | DT_VCENTER for 1 and DT_RIGHT for 2; lines are not broken.
        const std::vector<std::vector<Run>> lines = lines_of(t);
        const int tall = static_cast<int>(lines.size()) * metrics.tmHeight;
        int y = t.align == 1 ? (h - tall) / 2 : 0;
        const auto* drawn = static_cast<const uint32_t*>(bits);
        for (const std::vector<Run>& line : lines) {
            int wide_line = 0;
            for (const Run& run : line) {
                SIZE s = {};
                GetTextExtentPoint32W(dc, run.text.c_str(), static_cast<int>(run.text.size()), &s);
                wide_line += s.cx;
            }
            int x = t.align == 1 ? (w - wide_line) / 2 : t.align == 2 ? w - wide_line : 0;
            for (const Run& run : line) {
                SIZE s = {};
                GetTextExtentPoint32W(dc, run.text.c_str(), static_cast<int>(run.text.size()), &s);
                // Where it can be: some letters stand out of their cell.
                const int out_of = metrics.tmHeight;
                const int x0 = std::clamp(x - out_of, 0, w), x1 = std::clamp(x + static_cast<int>(s.cx) + out_of, 0, w);
                const int y0 = std::clamp(y - out_of, 0, h), y1 = std::clamp(y + 2 * out_of, 0, h);
                const uint32_t strength = run.colour >> 24;
                PatBlt(dc, x0, y0, x1 - x0, y1 - y0, BLACKNESS);
                TextOutW(dc, x, y, run.text.c_str(), static_cast<int>(run.text.size()));
                GdiFlush();
                for (int row = y0; row < y1; ++row) {
                    const size_t first = static_cast<size_t>(row) * static_cast<size_t>(w);
                    for (int column = x0; column < x1; ++column) {
                        const size_t i = first + static_cast<size_t>(column);
                        const uint32_t cover = (drawn[i] & 0xFF) * strength / 255;
                        uint8_t* p = &out.data[i * 4];
                        // Between its own letters what cannot be seen has their colour too: their edges are soft.
                        if (!cover && (t.back || p[3] || column < x || column >= x + s.cx)) continue;
                        for (int c = 0; c < 3; ++c) {
                            const uint32_t ink = run.colour >> (8 * c) & 0xFF;
                            p[c] = static_cast<uint8_t>(t.back ? (p[c] * (255 - cover) + ink * cover) / 255 : ink);
                        }
                        if (!t.back) p[3] = std::max(p[3], static_cast<uint8_t>(cover));
                    }
                }
                x += s.cx;
            }
            y += metrics.tmHeight;
        }
        SelectObject(dc, old_bitmap);
        SelectObject(dc, old_font);
    }
    if (font) DeleteObject(font);
    if (bitmap) DeleteObject(bitmap);
    if (dc) DeleteDC(dc);
    return ok;
}

}  // namespace sampde::signtext
