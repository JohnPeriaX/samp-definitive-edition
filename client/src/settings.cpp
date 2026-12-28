#include "settings.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cwchar>

#include "config.h"
#include "log.h"

namespace sampde::settings {
namespace {

constexpr size_t kCount = static_cast<size_t>(Key::Count);

struct Info {
    const wchar_t* name;  // in the file, null = not kept
    int fallback, least, most;
    int base = 10;
};
constexpr Info kInfo[kCount] = {
    {L"accent", 0x3A6FD8, 0, 0xFFFFFF, 16},
    {L"window_opacity", 94, 40, 100},
    {L"font_size", 0, -3, 5},
    {L"chat_lines", 10, 10, 20},
    {L"chat_opacity", 100, 0, 100},
    {L"timestamp", 0, 0, 1},
    {L"fps_limit", 0, 0, 500},
    {L"name_tags", 1, 0, 1},
    {L"paused_sign", 1, 0, 1},
    {nullptr, 0, 0, 1},
    {L"head_moves", 1, 0, 1},
    {nullptr, 0, 0, 1},
    {L"music_messages", 1, 0, 1},
    {L"stream_volume", 100, 0, 100},
    {L"heli_keys", 0, 0, 1},
    {L"mouse_flight", 1, 0, 1},
    {L"list_memory", 1, 0, 1},
};

struct Values {
    std::atomic<int> at[kCount];
    Values() {
        for (size_t i = 0; i < kCount; ++i) at[i] = kInfo[i].fallback;
    }
} g_values;

std::wstring g_ini;

void write(size_t i) {
    if (g_ini.empty() || !kInfo[i].name) return;
    wchar_t text[16];
    swprintf_s(text, kInfo[i].base == 16 ? L"%06X" : L"%d", g_values.at[i].load());
    if (!WritePrivateProfileStringW(L"ui", kInfo[i].name, text, g_ini.c_str()))
        SLOG("settings: samp-de.ini cannot be written (%lu)", GetLastError());
}

}  // namespace

void load(const std::wstring& ini) {
    g_ini = ini;
    for (size_t i = 0; i < kCount; ++i) {
        const Info& info = kInfo[i];
        wchar_t text[32];
        if (!info.name) continue;
        if (!GetPrivateProfileStringW(L"ui", info.name, L"", text, 32, ini.c_str())) {
            if (i == static_cast<size_t>(Key::HeliKeys)) g_values.at[i] = config().classic_heli_controls ? 1 : 0;
            continue;
        }
        wchar_t* end = nullptr;
        const long value = wcstol(text, &end, info.base);
        if (end != text) g_values.at[i] = std::clamp(static_cast<int>(value), info.least, info.most);
    }
    // A chat hidden in the last game would look like a broken one.
    if (get(Key::ChatOpacity) == 0) g_values.at[static_cast<size_t>(Key::ChatOpacity)] = 100;
}

int get(Key key) { return g_values.at[static_cast<size_t>(key)]; }

void set(Key key, int value) {
    const size_t i = static_cast<size_t>(key);
    value = std::clamp(value, kInfo[i].least, kInfo[i].most);
    if (g_values.at[i].exchange(value) != value) write(i);
}

bool toggle(Key key) {
    set(key, get(key) ? 0 : 1);
    return get(key) != 0;
}

void reset() {
    for (size_t i = 0; i < kCount; ++i) set(static_cast<Key>(i), kInfo[i].fallback);
}

}  // namespace sampde::settings
