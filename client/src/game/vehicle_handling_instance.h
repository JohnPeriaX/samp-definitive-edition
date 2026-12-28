#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "net/bitstream.h"

namespace sampde::vehicle_handling_instance {

constexpr uint8_t kAction = 10;
constexpr uint8_t kRetireAction = 11;
constexpr size_t kMaxOverrides = 64;

struct Override {
    uint16_t offset = 0;
    uint8_t kind = 0;
    float value = 0;
    uint32_t raw = 0;
};

struct Message {
    uint16_t vehicle = 0;
    uint32_t generation = 0;
    uint32_t model = 0;
    std::vector<Override> overrides;
};

struct Retirement {
    uint16_t vehicle = 0;
    uint32_t generation = 0;
};

inline bool decode_retirement(net::BitStream input, Retirement& output) {
    uint8_t action = 0;
    Retirement result;
    if (!input.read_u8(action) || action != kRetireAction || !input.read_u16(result.vehicle) || !result.vehicle ||
        !input.read_u32(result.generation) || !result.generation || input.unread_bits()) return false;
    output = result;
    return true;
}

inline bool decode(net::BitStream input, Message& output) {
    uint8_t action = 0, count = 0;
    Message result;
    if (!input.read_u8(action) || action != kAction || !input.read_u16(result.vehicle) || !result.vehicle ||
        !input.read_u32(result.generation) || !result.generation || !input.read_u32(result.model) ||
        result.model < 20000 || result.model > 65535 || !input.read_u8(count) || count > kMaxOverrides) return false;
    for (unsigned i = 0; i < count; ++i) {
        Override item;
        if (!input.read_u16(item.offset) || !input.read_u8(item.kind) ||
            (item.kind != 0 && item.kind != 1 && item.kind != 4)) return false;
        const unsigned width = item.kind == 1 ? 1 : 4;
        if (item.offset >= 224 || width > 224u - item.offset ||
            (item.offset <= 118 && item.offset + width > 118 && (item.kind != 1 || item.offset != 118))) return false;
        if (item.kind == 4) {
            if (!input.read_u32(item.raw)) return false;
        } else {
            if (!input.read_float(item.value) || !std::isfinite(item.value) ||
                (item.kind == 1 && (item.value < 0 || item.value > 255 || std::floor(item.value) != item.value))) return false;
        }
        result.overrides.push_back(item);
    }
    if (input.unread_bits()) return false;
    output = std::move(result);
    return true;
}

struct State {
    explicit State(Message message) : definition(std::move(message)) {}
    Message definition;
    alignas(16) std::array<uint8_t, 224> handling{};
};

class Registry {
public:
    using Owner = std::shared_ptr<State>;

    Owner replace(Message definition) {
        auto found = states_.find(definition.vehicle);
        auto latest = generations_.find(definition.vehicle);
        if (latest != generations_.end() &&
            (definition.generation < latest->second.generation ||
             (found == states_.end() && definition.generation == latest->second.generation && latest->second.retired))) return {};
        auto result = std::make_shared<State>(std::move(definition));
        generations_[result->definition.vehicle] = {result->definition.generation, false};
        states_[result->definition.vehicle] = result;
        return result;
    }

    Owner find(uint16_t vehicle, uint32_t generation) const {
        auto found = states_.find(vehicle);
        if (found == states_.end() || found->second->definition.generation != generation) return {};
        return found->second;
    }

    Owner current(uint16_t vehicle) const {
        auto found = states_.find(vehicle);
        return found == states_.end() ? Owner{} : found->second;
    }

    void erase(uint16_t vehicle, uint32_t generation) {
        auto found = states_.find(vehicle);
        auto latest = generations_.find(vehicle);
        if (latest == generations_.end() || latest->second.generation != generation) return;
        if (found != states_.end() && found->second->definition.generation == generation) states_.erase(found);
        latest->second.retired = true;
    }

    void suspend(uint16_t vehicle, uint32_t generation) {
        auto found = states_.find(vehicle);
        if (found != states_.end() && found->second->definition.generation == generation) states_.erase(found);
    }

    void clear() { states_.clear(); generations_.clear(); }

private:
    struct Generation { uint32_t generation; bool retired; };
    std::map<uint16_t, Owner> states_;
    std::map<uint16_t, Generation> generations_;
};
}
