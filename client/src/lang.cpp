#include "lang.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <set>

namespace sampde::lang {
namespace {

constexpr size_t kCount = static_cast<size_t>(Id::Count);

constexpr const char* kNames[] = {
#define SAMPDE_TEXT(name) #name,
    SAMPDE_TEXTS(SAMPDE_TEXT)
#undef SAMPDE_TEXT
};
static_assert(std::size(kNames) == kCount);

struct Texts {
    std::string tag, point = ".", thousands = ",";
    std::array<std::string, kCount> at;
    std::u16string letters;
};

std::atomic<const Texts*> g_now{nullptr};
std::atomic<int> g_version{0};
std::mutex g_mutex;                          // guards the next one
std::vector<std::unique_ptr<Texts>> g_kept;  // all that were in use: somebody may still hold a pointer into them

std::wstring widen(std::string_view text, UINT code_page, DWORD flags = 0) {
    const int size = static_cast<int>(text.size());
    const int n = MultiByteToWideChar(code_page, flags, text.data(), size, nullptr, 0);
    std::wstring out(static_cast<size_t>(std::max(n, 0)), L'\0');
    if (n > 0) MultiByteToWideChar(code_page, flags, text.data(), size, out.data(), n);
    return out;
}

std::string_view trim(std::string_view s) {
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string_view::npos ? std::string_view() : s.substr(a, b - a + 1);
}

std::string unescape(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char next = s[i] == '\\' && i + 1 < s.size() ? s[i + 1] : '\0';
        if (next == 'n' || next == '\\') {
            out += next == 'n' ? '\n' : '\\';
            ++i;
        } else {
            out += s[i];
        }
    }
    return out;
}

// Calls fn(name, where its brace opens, behind the one that closes it) for every {name}; {FF8000} is a colour.
template <typename Fn>
void each_place(std::string_view text, Fn&& fn) {
    for (size_t open = 0; (open = text.find('{', open)) != std::string_view::npos;) {
        const size_t close = text.find_first_of("{}", open + 1);
        if (close == std::string_view::npos) return;
        if (text[close] == '{') {
            open = close;
            continue;
        }
        const std::string_view name = text.substr(open + 1, close - open - 1);
        const bool colour = name.size() == 6 && name.find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos;
        if (!colour) fn(name, open, close + 1);
        open = close + 1;
    }
}

std::string mark(const std::wstring& locale, LCTYPE type, const char* otherwise) {
    wchar_t text[8] = {};
    if (locale.empty() || !GetLocaleInfoEx(locale.c_str(), type | LOCALE_NOUSEROVERRIDE, text, 8) || !*text) return otherwise;
    if (text[0] == L' ' || text[0] == 0x2009 || text[0] == 0x202F) return "\xC2\xA0";  // no line breaks at it, every font has it
    return utf8(text);
}

const Texts* now() { return g_now.load(std::memory_order_acquire); }

}  // namespace

std::wstring wide(std::string_view text) { return widen(text, CP_UTF8); }

std::string utf8(std::wstring_view text) {
    const int size = static_cast<int>(text.size());
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), size, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(n, 0)), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, text.data(), size, out.data(), n, nullptr, nullptr);
    return out;
}

const char* name_of(Id id) { return kNames[static_cast<size_t>(id)]; }

const char* tr(Id id) {
    const Texts* texts = now();
    return texts ? texts->at[static_cast<size_t>(id)].c_str() : name_of(id);
}

std::string tr(Id id, std::initializer_list<With> with) {
    const std::string_view text = tr(id);
    std::string out;
    if (!now()) {
        for (const With& w : with) out += (out.empty() ? ": " : ", ") + w.text;
        return std::string(text) + out;
    }
    size_t done = 0;
    each_place(text, [&](std::string_view name, size_t from, size_t to) {
        const auto it = std::find_if(with.begin(), with.end(), [&](const With& w) { return name == w.name; });
        if (it == with.end()) return;
        out.append(text.substr(done, from - done)).append(it->text);
        done = to;
    });
    return out.append(text.substr(done));
}

const char* decimal_point() {
    const Texts* texts = now();
    return texts ? texts->point.c_str() : ".";
}

const char* thousands_mark() {
    const Texts* texts = now();
    return texts ? texts->thousands.c_str() : ",";
}

int version() { return g_version; }

std::string tag() {
    const Texts* texts = now();
    return texts ? texts->tag : std::string();
}

std::u16string letters() {
    const Texts* texts = now();
    return texts ? texts->letters : std::u16string();
}

File parse(std::string_view file) {
    std::string text;
    if (file.substr(0, 2) == "\xFF\xFE") {
        std::wstring units((file.size() - 2) / 2, L'\0');
        memcpy(units.data(), file.data() + 2, units.size() * 2);
        text = utf8(units);
    } else {
        if (file.substr(0, 3) == "\xEF\xBB\xBF") file.remove_prefix(3);
        const bool good = file.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file.data(), static_cast<int>(file.size()), nullptr, 0) > 0;
        text = good ? std::string(file) : utf8(widen(file, CP_ACP));
    }
    File out;
    for (size_t start = 0; start < text.size();) {
        const size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view line = trim(std::string_view(text).substr(start, end - start));
        start = end + 1;
        const size_t equals = line.find('=');
        if (line.empty() || line[0] == ';' || line[0] == '#' || equals == std::string_view::npos) continue;
        out.push_back({std::string(trim(line.substr(0, equals))), unescape(trim(line.substr(equals + 1)))});
    }
    return out;
}

const std::string* find(const File& file, const char* name) {
    for (const Line& line : file) {
        if (line.name == name && !line.text.empty()) return &line.text;
    }
    return nullptr;
}

std::vector<std::string> faults(const File& file, const File& english) {
    std::vector<std::string> out;
    std::set<std::string> seen;
    for (const Line& line : file) {
        if (std::none_of(std::begin(kNames), std::end(kNames), [&](const char* name) { return line.name == name; })) {
            out.push_back(line.name + " is no text of the client");
            continue;
        }
        if (!seen.insert(line.name).second) out.push_back(line.name + " is there twice");
        const std::string* original = find(english, line.name.c_str());
        if (!original) continue;
        const auto places = [](const std::string& text) {
            std::set<std::string> names;
            each_place(text, [&](std::string_view name, size_t, size_t) { names.emplace(name); });
            return names;
        };
        const std::set<std::string> here = places(line.text), there = places(*original);
        for (const std::string& name : here) {
            if (!there.count(name)) out.push_back(line.name + ": nothing is known about {" + name + "}");
        }
        for (const std::string& name : there) {
            if (!line.text.empty() && !here.count(name)) out.push_back(line.name + " has no {" + name + "}");
        }
    }
    return out;
}

std::vector<std::string> missing(const File& file) {
    std::vector<std::string> out;
    for (const char* name : kNames) {
        if (!find(file, name)) out.push_back(name);
    }
    return out;
}

void use(const std::string& tag, const std::vector<const File*>& files, const std::string& more) {
    auto texts = std::make_unique<Texts>();
    texts->tag = tag;
    for (size_t i = 0; i < kCount; ++i) {
        texts->at[i] = kNames[i];
        for (const File* file : files) {
            if (const std::string* text = find(*file, kNames[i])) {
                texts->at[i] = *text;
                break;
            }
        }
    }
    const std::wstring locale = wide(tag);
    texts->point = mark(locale, LOCALE_SDECIMAL, ".");
    texts->thousands = mark(locale, LOCALE_STHOUSAND, ",");
    std::set<char16_t> letters;
    for (const wchar_t c : wide(more)) letters.insert(static_cast<char16_t>(c));
    for (const std::string& text : texts->at) {
        for (const wchar_t c : wide(text)) letters.insert(static_cast<char16_t>(c));
    }
    for (const char16_t c : letters) {
        if (c >= 32 && (c < 0xD800 || c > 0xDFFF)) texts->letters += c;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    g_now.store(texts.get(), std::memory_order_release);
    g_kept.push_back(std::move(texts));
    ++g_version;
}

}  // namespace sampde::lang
