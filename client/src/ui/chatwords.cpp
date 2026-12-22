#include "ui/chatwords.h"

#include <cstring>
#include <iterator>

namespace sampde::chatwords {
namespace {

// The keys of a QWERTY keyboard and what they type in the Russian layout; the last four in the Ukrainian and the
// Belarusian one.
constexpr wchar_t kLatin[] = L"`qwertyuiop[]asdfghjkl;'zxcvbnm,.s]'o";
constexpr wchar_t kCyrillic[] = L"ёйцукенгшщзхъфывапролджэячсмитьбюіїєў";
static_assert(std::size(kLatin) == std::size(kCyrillic));

wchar_t on_qwerty(wchar_t c) {
    const bool big = c >= 0x401 && c <= 0x42F;
    if (big) c = static_cast<wchar_t>(c + (c < 0x410 ? 0x50 : 0x20));
    for (size_t i = 0; i + 1 < std::size(kCyrillic); ++i) {
        if (kCyrillic[i] != c) continue;
        const wchar_t latin = kLatin[i];
        return big && latin >= L'a' && latin <= L'z' ? static_cast<wchar_t>(latin - 0x20) : latin;
    }
    return 0;
}

bool of_a_word(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
bool of_a_name(char c) { return of_a_word(c) || (c && std::strchr("[]()$@.=", c)); }  // all that SA-MP allows

}  // namespace

wchar_t command_key(const std::wstring& before, wchar_t c) {
    const wchar_t latin = on_qwerty(c);
    if (!latin || before == L".") return latin;
    if (before.size() < 2 || before[0] != L'/') return 0;
    for (const wchar_t b : before) {
        if (b == L' ' || on_qwerty(b)) return 0;  // behind the command, or in a Cyrillic one
    }
    return latin;
}

Range name_at(const std::string& line, size_t at, const std::vector<std::string>& names) {
    if (at >= line.size() || !of_a_name(line[at])) return {};
    size_t from = at, to = at + 1;
    while (from > 0 && of_a_name(line[from - 1])) --from;
    while (to < line.size() && of_a_name(line[to])) ++to;
    // The longest name there that is no part of a longer word.
    Range best;
    for (const std::string& name : names) {
        if (name.empty() || name.size() <= best.to - best.from) continue;
        for (size_t p = line.find(name, from); p != std::string::npos && p + name.size() <= to; p = line.find(name, p + 1)) {
            const size_t end = p + name.size();
            if (at < p || at >= end) continue;
            if ((p > from && of_a_word(line[p - 1]) && of_a_word(line[p])) ||
                (end < to && of_a_word(line[end]) && of_a_word(line[end - 1])))
                continue;
            best = {p, end};
        }
    }
    if (!best.empty() || !of_a_word(line[at])) return best;

    from = at;
    to = at + 1;
    while (from > 0 && of_a_word(line[from - 1])) --from;
    while (to < line.size() && of_a_word(line[to])) ++to;
    const size_t middle = line.find('_', from + 1);
    const bool letter = line[from] >= 'A' && line[from] != '_';
    if (!letter || to - from < 5 || to - from > 24 || middle == std::string::npos || middle + 1 >= to) return {};
    return {from, to};
}

}  // namespace sampde::chatwords
