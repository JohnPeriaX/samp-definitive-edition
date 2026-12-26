#include "game/platerules.h"

#include <windows.h>

#include <algorithm>

namespace sampde::plates {
namespace {

constexpr size_t kMost = 32;          // bytes samp.dll keeps of the server's text
constexpr float kPlateWide = 1.0f;    // of the plate's scale: what letters may take of it
constexpr float kLeastSqueeze = 0.6f; // narrower ones cannot be read; the ends of a longer line are cut off then, as SA-MP's are
constexpr char kStandIns[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

bool is_code(const std::string& s, size_t at) {  // {RRGGBB}
    if (at + 8 > s.size() || s[at] != '{' || s[at + 7] != '}') return false;
    return std::all_of(s.begin() + static_cast<std::ptrdiff_t>(at) + 1, s.begin() + static_cast<std::ptrdiff_t>(at) + 7,
                       [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); });
}

std::wstring wide(const std::string& s) {
    std::wstring out(s.size(), L'\0');
    if (!s.empty()) out.resize(static_cast<size_t>(MultiByteToWideChar(1251, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()))));
    return out;
}

wchar_t twin(wchar_t c) {  // the letters that look the same in both alphabets, all a Russian plate has
    static constexpr wchar_t kOurs[] = L"АВЕКМНОРСТУХІЈЅ", kTheirs[] = L"ABEKMHOPCTYXIJS";
    static_assert(sizeof(kOurs) == sizeof(kTheirs));
    for (size_t i = 0; kOurs[i]; ++i)
        if (kOurs[i] == c) return kTheirs[i];
    return c;
}

bool games_letter(wchar_t c) { return c == L' ' || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9'); }

float width_of(const std::wstring& text) {
    float w = 0;
    for (const wchar_t c : text) w += c == L' ' ? kBlankWide : kLetterWide;
    return w;
}

}  // namespace

Line line_of(const std::string& server_text) {
    std::string kept = server_text.substr(0, std::min(server_text.find('\0'), kMost)), plain;
    if (kept.empty()) kept = kNobodys;
    for (size_t i = 0; i < kept.size(); ++i) {
        if (is_code(kept, i)) i += 7;
        else if (static_cast<unsigned char>(kept[i]) >= ' ') plain += kept[i];
    }
    Line out;
    out.text = wide(plain);
    std::wstring latin = out.text;
    std::transform(latin.begin(), latin.end(), latin.begin(), twin);
    out.games = std::all_of(latin.begin(), latin.end(), games_letter);
    if (out.games) out.text = latin;
    for (bool front = false; width_of(out.text) * kLeastSqueeze > kPlateWide; front = !front) {
        if (front) out.text.erase(0, 1);
        else out.text.pop_back();
    }
    const float wide = width_of(out.text);
    if (wide > kPlateWide) out.squeeze = kPlateWide / wide;
    if (out.games) return out;
    for (const wchar_t c : out.text) {
        if (c == L' ') {
            out.stand_ins += c;
            continue;
        }
        size_t cell = out.letters.find(c);
        if (cell == std::wstring::npos) cell = out.letters.size(), out.letters += c;
        out.stand_ins += static_cast<wchar_t>(kStandIns[cell]);
    }
    return out;
}

}  // namespace sampde::plates
