#include "game/sakeys.h"

#include <windows.h>

#include <algorithm>
#include <bitset>
#include <iterator>

#include "game/car.h"
#include "game/memory.h"
#include "game/mounted.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"
#include "settings.h"
#include "ui/scoreboard.h"

namespace sampde::sakeys {
namespace {

using mem::at;
using mem::field;

enum Key : uint8_t {
    kFour = 18, kQ = 28, kW = 29, kE = 30, kR = 31, kCapsLock = 41, kA = 42, kEnter = 53, kZ = 55, kX = 56,
    kLeftControl = 66, kLeftAlt = 67, kRightControl = 70, kInsert = 73, kDelete = 74, kHome = 75, kUp = 79, kDown = 80,
    kLeft = 81, kRight = 82, kNumpad1 = 93, kNumpad0 = 96, kNumpadPoint = 97
};

// The game's input actions.
enum Action : uint8_t {
    kFire = 0x1, kJump = 0x3, kEnterExit = 0x5, kHandbrake = 0x7, kCameraCloser = 0x9, kCameraFarther = 0xa, kHorn = 0xb,
    kStationBefore = 0xc, kStationNext = 0xd, kWeaponNext = 0xf, kWeaponBefore = 0x10, kLookBack = 0x12, kWalkAside = 0x1e,
    kWalkAhead = 0x1f, kZoomIn = 0x21, kZoomOut = 0x22, kAim = 0x23, kNitro = 0x2e, kGun = 0x4e, kRocket = 0x4f, kCarFire = 0x5e,
    kSlowly = 0x6d
};

struct Second {
    uint8_t action, key, places;
    int8_t way = 1;
};

constexpr uint8_t kAfoot = kFoot | kJetpack, kDriven = kCar | kAircraft | kHydra, kRidden = kDriven | kBicycle;

// What the original starts with (0x530640, 0x531F20) and this game lacks. Not here: the left Ctrl key, which fires on foot
// there and walks slowly here, and the keys the client has for itself, PageUp, PageDown and F5.
constexpr Second kSeconds[] = {
    {kEnterExit, kEnter, kAfoot | kRidden},
    {kCameraCloser, kHome, kAfoot | kRidden},
    {kCameraFarther, kHome, kAfoot | kRidden},

    {kWalkAside, kLeft, kAfoot, -1},
    {kWalkAside, kRight, kAfoot},
    {kWalkAhead, kUp, kAfoot, -1},
    {kWalkAhead, kDown, kAfoot},
    {kSlowly, kLeftAlt, kAfoot},
    {kJump, kRightControl, kAfoot},
    {kFire, kNumpad0, kAfoot},
    {kAim, kDelete, kAfoot},
    {kAim, kCapsLock, kAfoot},
    {kLookBack, kNumpad1, kAfoot},
    {kZoomIn, kX, kAfoot},
    {kZoomOut, kZ, kAfoot},
    {kZoomOut, kW, kAfoot},  // on a French keyboard, where Z walks
    {kWeaponBefore, kNumpadPoint, kAfoot},
    {kWeaponBefore, kQ, kFoot},  // a jet pack goes down and up by them
    {kWeaponBefore, kA, kFoot},  // on a French keyboard
    {kWeaponNext, kE, kFoot},

    {kHorn, kCapsLock, kRidden},
    {kHandbrake, kRightControl, kCar | kBicycle},
    {kStationNext, kInsert, kDriven},
    {kStationNext, kFour, kDriven},
    {kStationBefore, kDelete, kDriven},
    {kStationBefore, kR, kDriven},
    // The key that fires burns the nitro too, and here it has a key of its own.
    {kFire, kLeftAlt, kCar},
    {kFire, kRightControl, kCar},
    {kCarFire, kLeftAlt, kCar},
    {kCarFire, kRightControl, kCar},
    {kNitro, kMouseLeft, kCar},
    {kNitro, kLeftAlt, kCar},
    {kNitro, kRightControl, kCar},
    // The key that fires has the rockets, the other one the guns; a Hydra has its flares and its rockets on them.
    {kRocket, kLeftAlt, kAircraft},
    {kRocket, kRightControl, kAircraft},
    {kGun, kLeftControl, kAircraft},
    {kGun, kNumpad0, kAircraft},
    {kGun, kLeftAlt, kHydra},
    {kGun, kRightControl, kHydra},
    {kRocket, kLeftControl, kHydra},
    {kRocket, kNumpad0, kHydra},
};

// What this game itself has on these keys (0xc0a610), all three layouts it knows taken together.
struct Usual {
    uint8_t key;
    uint8_t actions[6];
};
constexpr Usual kUsual[] = {
    {kQ, {0x13, 0x4f, 0x6a}},
    {kA, {0x13, 0x4f}},
    {kW, {0x12, 0x15, 0x30, 0x3e, 0x45}},
    {kE, {0x14, 0x20, 0x3d, 0x4e, 0x69}},
    {kR, {0x17, 0x24, 0x3b}},
    {kEnter, {0x27, 0x31, 0x37, 0x7b}},
    {kZ, {0x12, 0x15, 0x30, 0x3e, 0x45}},
    {kX, {0x2e}},
    {kLeftControl, {0x6d, 0x71, 0x75, 0x7c}},
    {kLeftAlt, {0x0e}},
    {kUp, {0x28, 0x34, 0x49, 0x53, 0x7e}},
    {kDown, {0x29, 0x33, 0x4a, 0x52, 0x7f}},
    {kLeft, {0x35, 0x50}},
    {kRight, {0x36, 0x51}},
    {kNumpad0, {0x5a}},
    {kMouseLeft, {0x01, 0x39, 0x4c, 0x5e, 0x76, 0x79}},
};

constexpr int kLetGo = 0, kPressed = 2, kHeld = 3;

using StateOfFn = int32_t(__fastcall*)(uintptr_t device, int32_t action, float* value);
using LetGoFn = uint8_t(__fastcall*)(uintptr_t device, int32_t action);
StateOfFn o_state = nullptr;
LetGoFn o_let_go = nullptr;

uint8_t g_place = kNowhere;
bool g_known = false;  // which keys the player has given to something else
std::bitset<kKeyCount + 1> g_taken;
ULONGLONG g_looked_at = 0;

int state_of(int key) { return key == kMouseLeft ? at<int32_t>(off::kMouseButtons) : at<int32_t>(off::kKeyStates + 4 * static_cast<uintptr_t>(key)); }
bool is_free(int key) { return !g_taken.test(static_cast<size_t>(key)); }

// "Fly with mouse" of San Andreas's mouse settings, which this game does not have any more: it asks for a key instead, the
// left button as delivered, and as long as it takes that for held every movement of the mouse rolls and pitches a plane.
constexpr int kFlyWithMouse = 0x79, kNotPressed = 1;
bool not_wanted(int32_t action) { return action == kFlyWithMouse && !settings::get(settings::Key::MouseFlight); }

int32_t __fastcall hk_state(uintptr_t device, int32_t action, float* value) {
    if (not_wanted(action)) return kNotPressed;
    const int32_t own = o_state(device, action, value);
    if (own == kPressed || own == kHeld || g_place == kNowhere) return own;
    float way = 0;
    const int32_t other = second(action, g_place, &state_of, &is_free, way);
    if (other != kPressed && other != kHeld) return own;
    if (value) *value = way;
    return other;
}

uint8_t __fastcall hk_let_go(uintptr_t device, int32_t action) {
    if (not_wanted(action)) return 0;
    if (const uint8_t own = o_let_go(device, action)) return own;
    if (g_place == kNowhere) return 0;
    // This game changes the weapon when the key is let go, the original when it goes down.
    const bool at_once = action == kWeaponNext || action == kWeaponBefore;
    float way = 0;
    return second(action, g_place, &state_of, &is_free, way) == (at_once ? kPressed : kLetGo) ? 1 : 0;
}

uint8_t place_now() {
    const uintptr_t me = ped::local();
    if (!me || scoreboard::is_open()) return kNowhere;  // the board is turned with the arrow keys
    const uintptr_t vehicle = ped::in_vehicle(me) ? ped::vehicle(me) : 0;
    if (!vehicle) return ped::task_running(me, off::kTaskJetpack) ? kJetpack : kFoot;
    switch (car::kind(vehicle)) {
    case car::Kind::Bmx: return kBicycle;
    case car::Kind::Heli:
    case car::Kind::Plane: return car::model(vehicle) == mounted::kHydra ? kHydra : kAircraft;
    default: return kCar;
    }
}

// The settings of the game: per action a list of keys.
void look_for_taken() {
    const uintptr_t device = at<uintptr_t>(off::kInputDevices + 8 * static_cast<uintptr_t>(at<int32_t>(off::kInputDevice)));
    if (!device || field<uintptr_t>(device, 0) != mem::g_base + off::kVtKeyboard) return;
    const uintptr_t lists = field<uintptr_t>(device, off::kKeyboardBindings);
    if (!lists || field<int32_t>(device, off::kKeyboardBindings + 8) < off::kInputActions) return;
    std::bitset<kKeyCount + 1> taken;
    for (int action = 0; action < off::kInputActions; ++action) {
        const uintptr_t list = lists + 16 * static_cast<uintptr_t>(action), first = field<uintptr_t>(list, 0);
        for (int i = 0; first && i < field<int32_t>(list, 8); ++i) {
            const uintptr_t bound = first + off::kBindingSize * static_cast<uintptr_t>(i);
            const int key = field<int32_t>(bound, 0), whose = field<int32_t>(bound, off::kBindingAction);
            if (whose != action || key < 0 || key > kKeyCount) continue;
            if (key == kKeyCount && field<int32_t>(bound, off::kBindingButton) != 0) continue;  // another button of the mouse
            if (is_ours(key) && !usual(key, action)) taken.set(static_cast<size_t>(key));
        }
    }
    g_taken = taken;
    g_known = true;
}

}  // namespace

int second(int action, uint8_t place, StateFn state, FreeFn free, float& way) {
    int found = 1;
    for (const Second& s : kSeconds) {
        if (s.action != action || !(s.places & place) || !free(s.key)) continue;
        const int now = state(s.key);
        if (now == kPressed || now == kHeld) {
            way = s.way;
            return now;
        }
        if (now == kLetGo) found = kLetGo;
    }
    return found;
}

bool usual(int key, int action) {
    for (const Usual& u : kUsual) {
        if (u.key == key) return action != 0 && std::find(std::begin(u.actions), std::end(u.actions), action) != std::end(u.actions);
    }
    return false;
}

bool is_ours(int key) {
    return std::any_of(std::begin(kSeconds), std::end(kSeconds), [key](const Second& s) { return s.key == key; });
}

bool install() {
    const bool state = hooks::attach("the keyboard: state of an action", &at<uint8_t>(off::kFnKeyboardState), off::kSigKeyboardState,
                                     reinterpret_cast<void*>(&hk_state), reinterpret_cast<void**>(&o_state));
    return hooks::attach("the keyboard: an action let go", &at<uint8_t>(off::kFnKeyboardLetGo), off::kSigKeyboardLetGo,
                         reinterpret_cast<void*>(&hk_let_go), reinterpret_cast<void**>(&o_let_go)) && state;
}

void update() {
    // SA-MP's own script switches the box with the player's statistics off; here it is on the key that walks.
    at<uint8_t>(off::kPads + off::kPadNoStats) = 1;
    const ULONGLONG now = GetTickCount64();
    if (now - g_looked_at >= 1000) {
        g_looked_at = now;
        look_for_taken();
    }
    g_place = g_known ? place_now() : kNowhere;
}

}  // namespace sampde::sakeys
