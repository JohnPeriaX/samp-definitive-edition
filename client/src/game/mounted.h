#pragma once

#include <cstdint>

// The weapons that are part of a vehicle: the guns and rockets of aircraft, the gun of a tank, the guns of a Predator, the
// water of a fire engine, and nitro. Those of the other players go by the keys in their drivers' packets, as San Andreas
// reads them (CVehicle 0x6e3440, CPad 0x53ff90 and 0x53ffe0), and this game asks its own keyboard for them.
namespace sampde::mounted {

constexpr uint16_t kAction = 0x1, kFire = 0x4, kLookRight = 0x40, kMarks = 0x80, kLookLeft = 0x100;  // of a driver
constexpr int kHunter = 425, kSeaSparrow = 447, kBaron = 464, kRustler = 476, kHydra = 520;

enum class Key : uint8_t { None, Fire, Action };

// The two keys that fire something. The key to fire goes first.
constexpr Key key_of(uint16_t keys) { return keys & kFire ? Key::Fire : keys & kAction ? Key::Action : Key::None; }

// What an aircraft does in this frame.
struct Fires {
    bool gun = false;
    bool rocket = false;  // one
    bool flares = false;  // a Hydra's, against a rocket behind it
    bool marks = false;   // it looks for something its rocket can follow
};

constexpr Fires of_aircraft(int model, uint16_t held, uint16_t pressed) {
    Fires f;
    switch (model) {
        case kHydra:
            f.rocket = key_of(pressed) == Key::Action;
            f.flares = key_of(pressed) == Key::Fire;
            f.marks = (held & kMarks) != 0;
            break;
        case kHunter:
            f.rocket = key_of(pressed) == Key::Fire;
            [[fallthrough]];
        case kSeaSparrow:
        case kBaron:
        case kRustler:
            f.gun = key_of(held) == Key::Action;
            break;
        default:
            break;
    }
    return f;
}

constexpr bool burns_nitro(uint16_t held) { return key_of(held) != Key::None && !(held & (kLookLeft | kLookRight)); }

// Its driver's camera turns a part of it, and goes out with every packet (samp.dll 0xb0f50).
constexpr bool has_turret(int model) { return model == 432 || model == 564 || model == 407 || model == 601; }

// Our own tank and rockets: here they fire on while the key is held, there a press is a shot, and so it is for all who see us.
class Presses {
  public:
    bool next(bool held) {
        const bool pressed = held && !held_;
        held_ = held;
        return pressed;
    }

  private:
    bool held_ = false;
};

// The driver of the vehicle the game's code runs for right now, if that is another player.
struct Driver {
    uint16_t held = 0, pressed = 0;
    uint32_t* fired = nullptr;  // when their tank has, ms of the game
};

// The game has asked a pad whether the driver fires, and goes on at `from`. -1: not for one of these weapons.
int asked(uintptr_t from, uint16_t held, uint16_t pressed);
bool for_tank(uintptr_t from);

void install(const Driver* (*theirs)());

// The bottles of nitro are full (CAutomobile::NitrousControl with their number, as when they are put on). False: they cannot be.
bool fill_nitro(uintptr_t car, int8_t boosts);

}  // namespace sampde::mounted
