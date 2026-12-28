#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/bitstream.h"

namespace sampde::vehicleprototype {

void install();
const wchar_t* display_name_for_key(const char* key);

enum class State { waiting, ready, unavailable };

constexpr int kMinExternal = 20000;
constexpr int kMaxExternal = 65535;
constexpr int kFirstSlot = 19000;
constexpr int kLastSlot = 19499;

void load();
void reset();
bool is_custom(int external);
int game_model(int external);  // engine slot for a server model id, 0 when undefined
int external_model(int slot);  // server model id of an engine slot, the slot itself when none
bool on_rpc(net::BitStream in);  // server definition of a custom vehicle model

State prepare(int slot);
bool bind_handling(uintptr_t vehicle);
bool ensure_suspension(uintptr_t vehicle);
void release_if_unused(int slot);

}  // namespace sampde::vehicleprototype
