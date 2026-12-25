#include "ui/text.h"

#include <windows.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ui/theme.h"

namespace sampde::text {
namespace {

// Windows-874 and TIS-620 share the byte mapping for Thai letters.
UINT server_code_page() {
    static const UINT code_page = []() -> UINT {
        if (GetACP() == 874) return 874;
        // The system locale is still Thai when Windows uses UTF-8 as its ACP.
        wchar_t code_page_name[8] = {};
        if (GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE, code_page_name, 8) &&
            wcscmp(code_page_name, L"874") == 0) return 874;
        return 1251;
    }();
    return code_page;
}

bool is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

bool colour_code(const char* p, uint32_t& rgb) {
    if (p[0] != '{') return false;
    for (int i = 1; i <= 6; ++i) {
        if (!is_hex(p[i])) return false;
    }
    if (p[7] != '}') return false;
    char hex[7] = {p[1], p[2], p[3], p[4], p[5], p[6], 0};
    rgb = static_cast<uint32_t>(strtoul(hex, nullptr, 16));
    return true;
}

std::wstring widen(const std::string& text, UINT code_page) {
    const int len = static_cast<int>(text.size());
    const int n = MultiByteToWideChar(code_page, 0, text.data(), len, nullptr, 0);
    std::wstring out(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(code_page, 0, text.data(), len, out.data(), n);
    return out;
}

std::string narrow(const std::wstring& text, UINT code_page) {
    const int len = static_cast<int>(text.size());
    const int n = WideCharToMultiByte(code_page, 0, text.data(), len, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(code_page, 0, text.data(), len, out.data(), n, nullptr, nullptr);
    return out;
}

ImU32 rgba(uint32_t rgb) { return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255); }

}  // namespace

std::vector<Rich> parse_lines(const std::string& text, uint32_t base_rgb, Coding coding) {
    std::vector<Rich> out(1);
    std::string run;
    uint32_t colour = base_rgb & 0xFFFFFF;
    bool coded = false;
    auto flush = [&] {
        if (!run.empty()) out.back().push_back({colour, coding == Coding::Utf8 ? run : utf8_from_server(run), coded});
        run.clear();
    };
    for (const char* p = text.c_str(); *p; ++p) {
        uint32_t next = 0;
        if (colour_code(p, next)) {
            flush();
            colour = next;
            coded = true;
            p += 7;
        } else if (*p == '\n') {
            flush();
            out.emplace_back();
        } else if (*p != '\r') {
            run += static_cast<unsigned char>(*p) < 32 ? ' ' : *p;
        }
    }
    flush();
    return out;
}

Rich parse(const std::string& text, uint32_t base_rgb, Coding coding) {
    std::string line = text;
    for (char& c : line) {
        if (static_cast<unsigned char>(c) < 32) c = ' ';
    }
    return parse_lines(line, base_rgb, coding).front();
}

std::string strip_codes(const std::string& text) {
    std::string out;
    for (const char* p = text.c_str(); *p; ++p) {
        uint32_t ignored = 0;
        if (colour_code(p, ignored)) {
            p += 7;
            continue;
        }
        out += *p;
    }
    return out;
}

std::string utf8_from_server(const std::string& server_text) { return narrow(widen(server_text, server_code_page()), CP_UTF8); }
std::string to_server(const std::string& utf8_text) { return narrow(widen(utf8_text, CP_UTF8), server_code_page()); }
std::string utf8(const std::wstring& text) { return narrow(text, CP_UTF8); }
std::wstring widen_utf8(const char* utf8_text) { return widen(utf8_text ? utf8_text : "", CP_UTF8); }
std::wstring widen_server(const std::string& server_text) { return widen(server_text, server_code_page()); }

float width(ImFont* font, float size, const Rich& text) {
    float w = 0;
    for (const Segment& s : text) w += font->CalcTextSizeA(size, FLT_MAX, 0.0f, s.text.c_str()).x;
    return std::ceil(w);
}

std::string plain(const Rich& text) {
    std::string all;
    for (const Segment& s : text) all += s.text;
    return all;
}

size_t byte_at(ImFont* font, float size, const std::string& utf8_text, float x) {
    const char* const begin = utf8_text.c_str();
    const char* const end = begin + utf8_text.size();
    const float k = size / font->FontSize;
    float at = 0;
    for (const char* p = begin; p < end;) {
        unsigned int c = 0;
        const char* const next = p + std::max(1, ImTextCharFromUtf8(&c, p, end));
        at += font->GetCharAdvance(static_cast<ImWchar>(c)) * k;
        if (x < at) return static_cast<size_t>(p - begin);
        p = next;
    }
    return std::string::npos;
}

float draw(ImDrawList* list, ImFont* font, float size, const ImVec2& pos, const Rich& text, const Paint& paint) {
    float x = std::round(pos.x);
    const float y = std::round(pos.y);
    const int steps = paint.edge <= 0 ? 0 : paint.edge <= 1.5f ? 8 : 12;
    // The copies of the edge lie over each other: each one fainter, so that together they fade as the letters do.
    const float edge_alpha = paint.alpha >= 1 || steps == 0 ? paint.alpha : 1 - std::pow(1 - paint.alpha, 1.0f / static_cast<float>(steps));
    const ImU32 black = theme::fade(IM_COL32(0, 0, 0, 255), edge_alpha);
    for (const Segment& s : text) {
        const char* begin = s.text.c_str();
        const char* end = begin + s.text.size();
        for (int i = 0; i < steps; ++i) {
            float dx = 0, dy = 0;
            if (steps == 8) {  // whole pixels: the letters stay sharp
                static constexpr float kAround[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
                dx = kAround[i][0];
                dy = kAround[i][1];
            } else {
                const float turn = 6.2831853f * static_cast<float>(i) / static_cast<float>(steps);
                dx = std::cos(turn) * paint.edge;
                dy = std::sin(turn) * paint.edge;
            }
            list->AddText(font, size, ImVec2(x + dx, y + dy), black, begin, end);
        }
        x += font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end).x;
    }
    x = std::round(pos.x);
    for (const Segment& s : text) {  // after the edges of all of them, which reach into their neighbours
        const char* begin = s.text.c_str();
        const char* end = begin + s.text.size();
        const float alpha = s.coded ? paint.alpha : paint.alpha * paint.base_alpha;
        list->AddText(font, size, ImVec2(x, y), theme::fade(rgba(s.rgb), alpha), begin, end);
        x += font->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end).x;
    }
    return x - pos.x;
}

std::vector<Rich> wrap(ImFont* font, float size, const Rich& text, float width) {
    std::vector<Rich> out(1);
    const float k = size / font->FontSize;
    float used = 0;
    // The word in work: it may go over several colours.
    Rich word;
    float word_width = 0;
    auto put = [](Rich& to, uint32_t rgb, const char* begin, const char* end) {
        if (to.empty() || to.back().rgb != rgb) to.push_back({rgb, std::string()});
        to.back().text.append(begin, end);
    };
    auto finish_word = [&] {
        if (word.empty()) return;
        if (used > 0 && used + word_width > width) {
            out.emplace_back();
            used = 0;
        }
        for (const Segment& s : word) put(out.back(), s.rgb, s.text.data(), s.text.data() + s.text.size());
        used += word_width;
        word.clear();
        word_width = 0;
    };
    for (const Segment& s : text) {
        const char* p = s.text.data();
        const char* end = p + s.text.size();
        while (p < end) {
            unsigned int c = 0;
            const char* next = p + std::max(1, ImTextCharFromUtf8(&c, p, end));
            const float advance = font->GetCharAdvance(static_cast<ImWchar>(c)) * k;
            if (c == ' ') {
                finish_word();
                if (used > 0 || out.size() == 1) {  // a new line does not start with a space
                    put(out.back(), s.rgb, p, next);
                    used += advance;
                }
            } else {
                if (word_width + advance > width) {  // longer than a whole line: cut anywhere
                    finish_word();
                }
                put(word, s.rgb, p, next);
                word_width += advance;
            }
            p = next;
        }
    }
    finish_word();
    return out;
}

}  // namespace sampde::text
