#include "servertext.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cwchar>
#include <mutex>
#include <set>

#include "config.h"

namespace sampde::text {
namespace {

constexpr UINT kCyrillic = 1251, kThai = 874, kWestern = 1252;  // Windows-874 and TIS-620 share the byte mapping for Thai letters
constexpr int kMostLean = 10;

std::atomic<UINT> g_chosen{0};
std::atomic<int> g_lean{0};

// Of the pages whose Windows writes Latin letters: with accents of Central Europe, of the West, Turkish, Baltic, Vietnamese.
bool is_latin(UINT code_page) { return code_page == 1250 || code_page == kWestern || code_page == 1254 || code_page == 1257 || code_page == 1258; }

// Many a Russian player has an English Windows: that one says nothing. The others say something.
int leans_by_itself(UINT windows) { return windows == kWestern ? 1 : -8; }

bool is_letter(unsigned char c) {
    if (c >= 0xC0) return c != 0xD7 && c != 0xF7;
    // between them the pages have letters and signs mixed: these are letters in one of 1250, 1251, 1252, 1254 and 1257 at least
    static const std::string some = "\x80\x81\x83\x8A\x8C\x8D\x8E\x8F\x90\x9A\x9C\x9D\x9E\x9F\xA1\xA2\xA3\xA5\xA8\xAA\xAF\xB2\xB3\xB4\xB8\xB9\xBA\xBC\xBD\xBE\xBF";
    return some.find(static_cast<char>(c)) != std::string::npos;
}

bool is_plain_letter(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

UINT page_of(const std::string& text) {
    if (const UINT chosen = g_chosen) return chosen;
    int lean = g_lean;
    const UINT page = code_page_of(text, code_page_of_windows(), lean);
    g_lean = lean;
    return page;
}

// Of what one writes oneself.
UINT usual_page() {
    int lean = g_lean;
    return g_chosen ? g_chosen.load() : code_page_of({}, code_page_of_windows(), lean);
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

bool has_all_of(UINT code_page, const std::wstring& text) {
    if (code_page == CP_UTF8 || text.empty()) return true;
    BOOL lost = FALSE;
    return WideCharToMultiByte(code_page, WC_NO_BEST_FIT_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, &lost) > 0 && !lost;
}

bool has_many_letters(UINT code_page) {  // more than a font is asked for at once
    CPINFO info = {};
    return GetCPInfo(code_page, &info) && info.MaxCharSize > 1;
}

std::mutex g_mutex;
std::set<char16_t> g_seen;  // of a code page with many letters: those the texts had so far
std::atomic<int> g_letters{0};

std::wstring from_server(const std::string& text) {
    const UINT code_page = page_of(text);
    std::wstring wide = widen(text, code_page);
    if (wide.size() != text.size() && has_many_letters(code_page)) {
        const std::lock_guard lock(g_mutex);
        const size_t before = g_seen.size();
        for (const wchar_t c : wide)
            if (c >= 0x100 && (c < 0xD800 || c > 0xF8FF)) g_seen.insert(static_cast<char16_t>(c));
        if (g_seen.size() != before) ++g_letters;
    }
    return wide;
}

constexpr size_t kCodeLength = 8;

bool is_code(const std::wstring& text, size_t at) {
    if (at + kCodeLength > text.size() || text[at] != L'{' || text[at + 7] != L'}') return false;
    return std::all_of(text.begin() + static_cast<ptrdiff_t>(at) + 1, text.begin() + static_cast<ptrdiff_t>(at) + 7,
                       [](wchar_t c) { return c < 0x80 && std::isxdigit(static_cast<int>(c)); });
}

bool is_space(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r'; }
bool is_hidden(wchar_t c) { return c == 0x00A0 || (c >= 0x200B && c <= 0x200F); }  // nothing to draw, and no space for SA-MP
// D3DX draws them together with the letter before: the marks of Vietnamese and of Thai.
bool is_mark(wchar_t c) {
    return (c >= 0x0300 && c <= 0x036F) || c == 0x0E31 || (c >= 0x0E33 && c <= 0x0E3A) || (c >= 0x0E47 && c <= 0x0E4E);
}

void add_letters(UINT code_page, std::u16string& to) {
    for (int byte = 0x80; byte < 0x100; ++byte) {
        const char one = static_cast<char>(byte);
        wchar_t c = 0;
        if (MultiByteToWideChar(code_page, MB_ERR_INVALID_CHARS, &one, 1, &c, 1) == 1 && c >= 0xA0 && (c < 0xE000 || c > 0xF8FF) &&
            to.find(static_cast<char16_t>(c)) == to.npos)
            to += static_cast<char16_t>(c);
    }
}

}  // namespace

void use_code_page(unsigned code_page) {
    g_chosen = code_page;
    g_lean = 0;
    const std::lock_guard lock(g_mutex);
    if (!g_seen.empty()) ++g_letters;
    g_seen.clear();
}

unsigned code_page_of_windows() {
    static const UINT code_page = []() -> UINT {
        if (const UINT now = GetACP(); now != CP_UTF8) return now;
        // Windows can use UTF-8 in its place: the language of the system still has its own.
        wchar_t name[8] = {};
        const UINT own = GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE, name, 8) ? static_cast<UINT>(std::wcstoul(name, nullptr, 10)) : 0;
        return own && own != CP_UTF8 && IsValidCodePage(own) ? own : kWestern;
    }();
    return code_page;
}

int speaks_for_cyrillic(const std::string& text) {
    int all = 0;
    for (size_t i = 0; i < text.size();) {
        int plain = 0, high = 0;
        for (; i < text.size(); ++i) {
            const auto c = static_cast<unsigned char>(text[i]);
            if (is_plain_letter(c)) ++plain;
            else if (is_letter(c)) ++high;
            else break;
        }
        if (!plain) all += high >= 3 ? 3 : high == 2;
        else if (high) all -= plain >= high ? 2 : high < 3;  // a word with one plain letter among many may be a slip
        ++i;
    }
    return all;
}

unsigned code_page_of(const std::string& text, unsigned windows, int& lean) {
    if (!is_latin(windows)) return windows;
    const int speaks = std::clamp(speaks_for_cyrillic(text), -kMostLean, kMostLean);
    lean = std::clamp(lean + speaks, -kMostLean, kMostLean);
    return speaks * 4 + lean + leans_by_itself(windows) > 0 ? kCyrillic : windows;
}

bool servers_are_thai() { return (g_chosen ? g_chosen.load() : code_page_of_windows()) == kThai; }

std::u16string letters_of_servers() {
    const UINT chosen = g_chosen, windows = code_page_of_windows();
    std::u16string letters;
    add_letters(chosen ? chosen : windows, letters);
    if (!chosen && is_latin(windows)) add_letters(kCyrillic, letters);
    if (chosen == CP_UTF8) {  // any: those of Europe at once
        for (char16_t c = 0x00A0; c <= 0x017F; ++c) letters += c;
        for (char16_t c = 0x0370; c <= 0x045F; ++c) letters += c;
    }
    const std::lock_guard lock(g_mutex);
    for (const char16_t c : g_seen)
        if (letters.find(c) == letters.npos) letters += c;
    return letters;
}

int letters_version() { return g_letters; }

std::string utf8_from_server(const std::string& server_text) { return narrow(from_server(server_text), CP_UTF8); }

std::string as_seen(const std::string& server_text) {
    const std::wstring text = widen_server(server_text);
    if (servers_are_thai() && !config().thai_cec_colors) return utf8(text);
    if (text.find(L'{') == text.npos || std::none_of(text.begin(), text.end(), [](wchar_t c) { return is_mark(c) || is_hidden(c); }))
        return utf8(text);
    std::wstring letters, out;
    for (size_t i = 0; i < text.size();) {
        if (is_code(text, i)) i += kCodeLength;
        else letters += text[i++];
    }
    size_t next = 0;  // the letter of `text` for the next piece
    const auto skip_spaces = [&] {
        while (next < text.size() && is_space(text[next])) ++next;
    };
    for (size_t i = 0; i < letters.size();) {
        if (is_space(letters[i]) || is_hidden(letters[i])) {
            out += letters[i++];
            continue;
        }
        for (skip_spaces(); is_code(text, next); skip_spaces()) {
            out.append(text, next, kCodeLength);
            next += kCodeLength;
        }
        ++next;
        do {
            out += letters[i++];
        } while (i < letters.size() && is_mark(letters[i]));
    }
    return utf8(out);
}

// SA-MP sends what one types in the code page of the keyboard: Russian letters as Russian ones, whatever Windows it is.
std::string to_server(const std::string& utf8_text) {
    const std::wstring text = widen(utf8_text, CP_UTF8);
    const UINT usual = usual_page();
    if (!g_chosen && !has_all_of(usual, text))
        for (const UINT page : {code_page_of_windows(), kCyrillic, 1250u, 1257u, 1254u, kWestern, 1253u})
            if (has_all_of(page, text)) return narrow(text, page);
    return narrow(text, usual);
}

std::wstring widen_server(const std::string& server_text) { return from_server(server_text); }
std::string utf8(const std::wstring& text) { return narrow(text, CP_UTF8); }
std::wstring widen_utf8(const char* utf8_text) { return widen(utf8_text ? utf8_text : "", CP_UTF8); }

}  // namespace sampde::text
