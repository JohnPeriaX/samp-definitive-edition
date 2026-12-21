#pragma once

#include <cstddef>
#include <cstdint>

// Runs commands of the game's script engine from C++: a fake CRunningScript points at a small piece
// of SCM code and the command's own handler reads it. Game thread only, and only while the scripts run
// (boot.cpp calls online::script_tick from CRunningScript::Process).
namespace sampde::native {

class Command {
public:
    explicit Command(uint16_t opcode);

    Command& i(int32_t value);
    Command& f(float value);
    // A text: at most `limit` characters, the buffer of the command's own handler is one longer.
    Command& s(const char* text, size_t limit = 15);
    Command& out();  // a value the command returns, read it with out_int / out_float after run()

    bool run();  // what the command answers, for the ones that are conditions

    int32_t out_int(int n = 0) const;
    float out_float(int n = 0) const;

private:
    void put(const void* data, size_t size);

    uint8_t code_[160] = {};
    size_t size_ = 0;
    uint16_t outs_ = 0;
    int32_t locals_[8] = {};
};

// The command that runs right now, 0 when none: one the game failed in keeps it, until taken.
uint16_t running();
uint16_t take_running();

// Models of things the server creates.
bool is_ped_model(int model);      // false: this game has no such ped
bool is_vehicle_model(int model);
int vehicle_kind(int model);       // car::Kind, -1 = not a vehicle
void request_model(int model);
bool model_loaded(int model);
void release_model(int model);    // the streaming may drop it once nobody uses it
int weapon_model(int weapon);      // -1: a weapon without a model (fist) or no weapon at all

// Animation files (.ifp blocks), by name.
void request_animations(const char* file);
bool animations_loaded(const char* file);  // only for a file that exists
bool animations_exist(const char* file);   // "PED" is always there, loaded with the game
void release_animations(const char* file);

}  // namespace sampde::native
