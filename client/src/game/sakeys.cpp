#include "game/sakeys.h"

#include <windows.h>

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "settings.h"

namespace sampde::sakeys {
namespace {

using mem::at;
using mem::field;

constexpr int kEnter = 53;                  // the game's number of the key
constexpr int32_t kEnterExit = 0x5;         // of its actions
constexpr int kLetGo = 0, kPressed = 2, kHeld = 3;  // the states of both; 1 = up

using StateOfFn = int32_t(__fastcall*)(uintptr_t device, int32_t action, float* value);
using LetGoFn = uint8_t(__fastcall*)(uintptr_t device, int32_t action);
StateOfFn o_state = nullptr;
LetGoFn o_let_go = nullptr;

bool g_enter = false;  // it is ours to ask
ULONGLONG g_looked_at = 0;

int state_of_enter() { return at<int32_t>(off::kKeyStates + 4 * static_cast<uintptr_t>(kEnter)); }

// "Fly with mouse" of San Andreas's mouse settings, which this game does not have any more: it asks for a key instead, the
// left button as delivered, and as long as it takes that for held every movement of the mouse rolls and pitches a plane.
constexpr int kFlyWithMouse = 0x79, kNotPressed = 1;
bool not_wanted(int32_t action) { return action == kFlyWithMouse && !settings::get(settings::Key::MouseFlight); }

int32_t __fastcall hk_state(uintptr_t device, int32_t action, float* value) {
    if (not_wanted(action)) return kNotPressed;
    const int32_t own = o_state(device, action, value);
    if (action != kEnterExit || !g_enter || own == kPressed || own == kHeld) return own;
    const int32_t enter = state_of_enter();
    if (enter != kPressed && enter != kHeld) return own;
    if (value) *value = 1.0f;
    return enter;
}

uint8_t __fastcall hk_let_go(uintptr_t device, int32_t action) {
    if (not_wanted(action)) return 0;
    if (const uint8_t own = o_let_go(device, action)) return own;
    return action == kEnterExit && g_enter && state_of_enter() == kLetGo ? 1 : 0;
}

// The settings of the game: per action a list of keys.
void look_for_enter() {
    const uintptr_t device = at<uintptr_t>(off::kInputDevices + 8 * static_cast<uintptr_t>(at<int32_t>(off::kInputDevice)));
    if (!device || field<uintptr_t>(device, 0) != mem::g_base + off::kVtKeyboard) return;
    const uintptr_t lists = field<uintptr_t>(device, off::kKeyboardBindings);
    if (!lists || field<int32_t>(device, off::kKeyboardBindings + 8) < off::kInputActions) return;
    bool is_free = true;
    for (int action = 0; action < off::kInputActions; ++action) {
        const uintptr_t list = lists + 16 * static_cast<uintptr_t>(action), first = field<uintptr_t>(list, 0);
        for (int i = 0; first && i < field<int32_t>(list, 8); ++i) {
            const uintptr_t bound = first + off::kBindingSize * static_cast<uintptr_t>(i);
            if (field<int32_t>(bound, 0) == kEnter && field<int32_t>(bound, off::kBindingAction) == action && !usual(action))
                is_free = false;
        }
    }
    g_enter = is_free;
}

}  // namespace

bool usual(int action) { return action == 0x27 || action == 0x31 || action == 0x37 || action == 0x7b; }  // 0xc0a610

bool install() {
    const bool state = hooks::attach("the keyboard: state of an action", &at<uint8_t>(off::kFnKeyboardState), off::kSigKeyboardState,
                                     reinterpret_cast<void*>(&hk_state), reinterpret_cast<void**>(&o_state));
    return hooks::attach("the keyboard: an action let go", &at<uint8_t>(off::kFnKeyboardLetGo), off::kSigKeyboardLetGo,
                         reinterpret_cast<void*>(&hk_let_go), reinterpret_cast<void**>(&o_let_go)) && state;
}

void update() {
    // SA-MP's own script switches the box with the player's statistics off.
    at<uint8_t>(off::kPads + off::kPadNoStats) = 1;
    const ULONGLONG now = GetTickCount64();
    if (now - g_looked_at < 1000) return;
    g_looked_at = now;
    look_for_enter();
}

}  // namespace sampde::sakeys
