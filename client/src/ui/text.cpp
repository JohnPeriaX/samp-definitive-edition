#include "ui/text.h"

#include <windows.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "config.h"
#include "ui/theme.h"

namespace sampde::text {
namespace {

bool is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

bool colour_code(const char* p, const char* end, uint32_t& rgb) {
    if (end - p < 8 || p[0] != '{') return false;
    for (int i = 1; i <= 6; ++i) {
        if (!is_hex(p[i])) return false;
    }
    if (p[7] != '}') return false;
    char hex[7] = {p[1], p[2], p[3], p[4], p[5], p[6], 0};
    rgb = static_cast<uint32_t>(strtoul(hex, nullptr, 16));
    return true;
}

ImU32 rgba(uint32_t rgb) { return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255); }

}  // namespace

bool uses_thai_cec(const std::string& text, Coding coding) {
    if (coding != Coding::Server || !servers_are_thai() || !config().thai_cec_colors) return false;
    return std::any_of(text.begin(), text.end(), [](unsigned char c) {
        return (c >= 0xA1 && c <= 0xDA) || (c >= 0xDF && c <= 0xFB);
    });
}

std::vector<Rich> parse_lines(const std::string& text, uint32_t base_rgb, Coding coding) {
    std::string stripped;
    struct Tag { size_t at; uint32_t rgb; };
    std::vector<Tag> tags;
    stripped.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        uint32_t rgb = 0;
        if (colour_code(text.data() + i, text.data() + text.size(), rgb)) {
            tags.push_back({stripped.size(), rgb});
            i += 8;
            continue;
        }
        stripped.push_back(text[i]);
        ++i;
    }
    if (uses_thai_cec(text, coding)) {
        const auto is_mark = [](unsigned char c) {
            return c == 0xD1 || c == 0xD3 || (c >= 0xD4 && c <= 0xDA) || (c >= 0xE7 && c <= 0xEE);
        };
        const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
        std::vector<Rich> lines(1);
        std::string run;
        uint32_t colour = base_rgb & 0xFFFFFF;
        bool coded = false;
        size_t cursor = 0;
        const auto flush = [&] {
            if (!run.empty()) lines.back().push_back({colour, utf8_from_server(run), coded});
            run.clear();
        };
        for (size_t i = 0; i < stripped.size();) {
            const char ch = stripped[i];
            if (space(ch)) {
                if (ch == '\n') { flush(); lines.emplace_back(); }
                else if (ch != '\r') run += ch == '\t' ? ' ' : ch;
                ++i;
                continue;
            }
            while (cursor < text.size() && space(text[cursor])) ++cursor;
            while (cursor < text.size()) {
                uint32_t next = 0;
                if (!colour_code(text.data() + cursor, text.data() + text.size(), next)) break;
                flush();
                colour = next;
                coded = true;
                cursor += 8;
                while (cursor < text.size() && space(text[cursor])) ++cursor;
            }
            if (cursor < text.size()) ++cursor;
            run += stripped[i++];
            while (i < stripped.size() && is_mark(static_cast<unsigned char>(stripped[i]))) run += stripped[i++];
        }
        flush();
        return lines;
    }
    std::vector<Rich> out(1);
    std::string run;
    uint32_t colour = base_rgb & 0xFFFFFF;
    bool coded = false;
    size_t next_tag = 0;
    auto flush = [&] {
        if (!run.empty()) out.back().push_back({colour, coding == Coding::Utf8 ? run : utf8_from_server(run), coded});
        run.clear();
    };
    for (size_t i = 0; i <= stripped.size(); ++i) {
        while (next_tag < tags.size() && tags[next_tag].at <= i) {
            flush();
            colour = tags[next_tag++].rgb;
            coded = true;
        }
        if (i == stripped.size()) break;
        const char ch = stripped[i];
        if (ch == '\n') {
            flush();
            out.emplace_back();
        } else if (ch != '\r') {
            run += static_cast<unsigned char>(ch) < 32 ? ' ' : ch;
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
    const char* const end = text.c_str() + text.size();
    for (const char* p = text.c_str(); p < end && *p; ++p) {
        uint32_t ignored = 0;
        if (colour_code(p, end, ignored)) {
            p += 7;
            continue;
        }
        out += *p;
    }
    return out;
}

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
    auto put = [](Rich& to, uint32_t rgb, bool coded, const char* begin, const char* end) {
        if (to.empty() || to.back().rgb != rgb || to.back().coded != coded) to.push_back({rgb, std::string(), coded});
        to.back().text.append(begin, end);
    };
    auto finish_word = [&] {
        if (word.empty()) return;
        if (used > 0 && used + word_width > width) {
            out.emplace_back();
            used = 0;
        }
        for (const Segment& s : word) put(out.back(), s.rgb, s.coded, s.text.data(), s.text.data() + s.text.size());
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
                    put(out.back(), s.rgb, s.coded, p, next);
                    used += advance;
                }
            } else {
                if (word_width + advance > width) {  // longer than a whole line: cut anywhere
                    finish_word();
                }
                put(word, s.rgb, s.coded, p, next);
                word_width += advance;
            }
            p = next;
        }
    }
    finish_word();
    return out;
}

}  // namespace sampde::text
