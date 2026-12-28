#include "input.h"

#include <windows.h>

#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/palette.h"
#include "ui/scoreboard.h"

namespace sampde::input {

bool down(int virtual_key) {
    if ((GetAsyncKeyState(virtual_key) & 0x8000) == 0 || chat::typing() || dialog::is_open() || palette::is_open()) return false;
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

uint16_t extra_keys(bool in_vehicle) {
    struct Binding {
        int key;
        uint16_t bit;
    };
    static constexpr Binding kAlways[] = {
        {VK_NUMPAD8, 0x800}, {VK_NUMPAD2, 0x1000}, {VK_NUMPAD4, 0x2000}, {VK_NUMPAD6, 0x4000}};
    // Left Alt is SA's walk key on foot (KEY_WALK) and its vehicle fire (KEY_FIRE): what SA-MP players press at the
    // servers' pickups and doors, whatever this game binds to it.
    static constexpr Binding kOnFoot[] = {{VK_TAB, 0x1}, {VK_MBUTTON, 0x200}, {VK_NUMPAD1, 0x200}, {VK_LMENU, 0x400}};
    static constexpr Binding kInVehicle[] = {
        {VK_LCONTROL, 0x1}, {VK_RMENU, 0x1}, {VK_NUMPAD0, 0x1}, {'2', 0x200}, {VK_ADD, 0x200}, {VK_LMENU, 0x4}};
    uint16_t bits = 0;
    const auto add = [&bits](const Binding& b) {
        if (down(b.key)) bits = static_cast<uint16_t>(bits | b.bit);
    };
    for (const Binding& b : kAlways) add(b);
    if (in_vehicle) {
        for (const Binding& b : kInVehicle) add(b);
    } else {
        for (const Binding& b : kOnFoot) add(b);
    }
    return bits;
}

Arrows arrows() {
    if (scoreboard::is_open()) return {};  // it scrolls with them
    const auto axis = [](int less, int more) { return static_cast<int16_t>((down(more) ? 128 : 0) - (down(less) ? 128 : 0)); };
    return {axis(VK_LEFT, VK_RIGHT), axis(VK_UP, VK_DOWN)};
}

uint8_t extra_key(bool in_vehicle) {
    if (down('Y')) return 1;
    if (down('N')) return 2;
    return down(in_vehicle ? 'R' : 'H') ? 3 : 0;
}

}  // namespace sampde::input
