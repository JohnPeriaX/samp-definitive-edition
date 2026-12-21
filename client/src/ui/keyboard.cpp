#include "ui/keyboard.h"

#include <atomic>
#include <iterator>

#include "ui/text.h"

namespace sampde::keyboard {
namespace {

std::atomic<bool> g_caps{false};

}  // namespace

void note(const MSG& msg) {
    if (msg.message == WM_KEYDOWN || msg.message == WM_KEYUP) g_caps = (GetKeyState(VK_CAPITAL) & 1) != 0;
}

bool caps() { return g_caps; }

std::string layout() {
    const HKL now = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
    const LANGID language = LOWORD(reinterpret_cast<UINT_PTR>(now));
    switch (PRIMARYLANGID(language)) {
    case LANG_ENGLISH: return "ENG";
    case LANG_RUSSIAN: return "РУС";
    case LANG_UKRAINIAN: return "УКР";
    default: break;
    }
    wchar_t name[16] = {};
    GetLocaleInfoW(MAKELCID(language, SORT_DEFAULT), LOCALE_SISO639LANGNAME, name, static_cast<int>(std::size(name)));
    CharUpperW(name);
    return text::utf8(name);
}

}  // namespace sampde::keyboard
