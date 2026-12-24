#include "ui/platetext.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sampde::platetext {
namespace {

constexpr int kSide = 256, kColumns = 8, kMost = 36;
constexpr float kCellWide = 0.1172f * kSide, kCellHigh = 0.1992f * kSide;
constexpr float kMargin = 2;     // on each side, for the smaller levels
constexpr int kFiner = 4;
constexpr float kNarrow = 0.86f; // the letters of a plate are narrower than those of the font

}  // namespace

bool draw(const std::wstring& letters, txd::Image& out) {
    const int w = static_cast<int>(std::ceil(kCellWide * 3)) * kFiner, h = static_cast<int>(std::ceil(kCellHigh)) * kFiner;
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    // The letters of Germany's road signs, narrow ones: close to the game's own, and Windows has them. Else Arial.
    const float capitals = kCellHigh / kTaller * kFiner;
    LOGFONTW look = {};
    look.lfWeight = FW_BOLD;
    look.lfCharSet = DEFAULT_CHARSET;
    look.lfOutPrecision = OUT_TT_PRECIS;
    look.lfQuality = ANTIALIASED_QUALITY;
    wcscpy_s(look.lfFaceName, L"Bahnschrift SemiBold Condensed");
    HFONT font = nullptr;
    const HGDIOBJ old_bitmap = bitmap ? SelectObject(dc, bitmap) : nullptr, old_font = dc ? GetCurrentObject(dc, OBJ_FONT) : nullptr;
    bool ok = bitmap != nullptr;
    LONG height = -1000;
    for (int turn = 0; ok && turn < 2; ++turn) {  // so high that its capitals are as high as they shall be
        look.lfHeight = height;
        const HFONT made = CreateFontIndirectW(&look);
        ok = made != nullptr;
        if (!ok) break;
        SelectObject(dc, made);
        if (font) DeleteObject(font);
        font = made;
        const MAT2 as_is = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
        GLYPHMETRICS of_h = {};
        if (turn == 0 && GetGlyphOutlineW(dc, L'H', GGO_METRICS, &of_h, 0, nullptr, &as_is) != GDI_ERROR && of_h.gmBlackBoxY > 0)
            height = -std::lround(1000.0f * capitals / static_cast<float>(of_h.gmBlackBoxY));
        else if (turn == 0) height = -std::lround(capitals / 0.7f);
    }
    if (ok) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        SetTextAlign(dc, TA_CENTER | TA_BASELINE);
        out = txd::Image{};
        out.format = txd::Format::BGRA8;
        out.width = out.height = kSide;
        out.pitch = kSide * 4;
        out.alpha = true;
        out.data.assign(static_cast<size_t>(kSide) * kSide * 4, 0);
        for (size_t i = 0; i < out.data.size(); ++i)
            if (i % 4 != 3) out.data[i] = 0xFF;
        const int baseline = std::lround((static_cast<float>(h) + capitals) / 2);
        const auto* drawn = static_cast<const uint32_t*>(bits);
        for (size_t n = 0; n < std::min<size_t>(letters.size(), kMost); ++n) {
            PatBlt(dc, 0, 0, w, h, BLACKNESS);
            TextOutW(dc, w / 2, baseline, &letters[n], 1);
            GdiFlush();
            int left = w, right = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if (drawn[y * w + x] & 0xFF) left = std::min(left, x), right = std::max(right, x + 1);
            if (left >= right) continue;
            // From its own width to the one it gets in the cell, its middle in the middle.
            const float wide = std::min(static_cast<float>(right - left) / kFiner * kNarrow, kCellWide - 2 * kMargin);
            const float step = static_cast<float>(right - left) / wide;
            const float x0 = kCellWide * static_cast<float>(n % kColumns) + (kCellWide - wide) / 2;
            const float y0 = kCellHigh * static_cast<float>(n / kColumns);
            for (int y = static_cast<int>(y0); y < std::min(kSide, static_cast<int>(std::ceil(y0 + kCellHigh))); ++y) {
                for (int x = static_cast<int>(x0); x < std::min(kSide, static_cast<int>(std::ceil(x0 + wide))); ++x) {
                    const float from_x = static_cast<float>(left) + (static_cast<float>(x) - x0) * step, from_y = (static_cast<float>(y) - y0) * kFiner;
                    float sum = 0;
                    int count = 0;
                    for (int sy = 0; sy < kFiner; ++sy)
                        for (int sx = 0; sx < kFiner; ++sx, ++count) {
                            const int px = static_cast<int>(from_x + (static_cast<float>(sx) + 0.5f) / kFiner * step), py = static_cast<int>(from_y) + sy;
                            if (px >= left && px < right && py >= 0 && py < h) sum += static_cast<float>(drawn[py * w + px] & 0xFF);
                        }
                    uint8_t& alpha = out.data[(static_cast<size_t>(y) * kSide + static_cast<size_t>(x)) * 4 + 3];
                    alpha = std::max(alpha, static_cast<uint8_t>(std::lround(sum / static_cast<float>(count))));
                }
            }
        }
        txd::add_levels(out);
    }
    if (dc) {
        SelectObject(dc, old_font);
        if (old_bitmap) SelectObject(dc, old_bitmap);
        DeleteDC(dc);
    }
    if (font) DeleteObject(font);
    if (bitmap) DeleteObject(bitmap);
    return ok;
}

}  // namespace sampde::platetext
