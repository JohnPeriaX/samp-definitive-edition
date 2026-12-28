#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace sampde::vehicleprototype {
struct RawHandlingBaseline {
    float mass = 0, turn_mass = 0, drag = 0;
    float velocity = 0, acceleration = 0, brake = 0, damage = 0;
    int submerged = 0, gears = 0;
    char drive = 0;
};

inline float converted_baseline_velocity(const RawHandlingBaseline& raw, int index, unsigned flags) {
    const float maximum = raw.velocity * 0.00555556f;
    if (index == 38 || (flags & 0x1000000u)) return maximum;
    float speed = maximum;
    const float acceleration = raw.acceleration * 0.0004f * 0.16666666666666663f;
    for (int i = 0; i < 100000 && speed > 0.0f; ++i) {
        speed = static_cast<float>(static_cast<double>(speed) - 0.01);
        const float drag = raw.drag >= 0.01f ? speed * speed * (raw.drag * 0.0005f) :
            speed - speed / (raw.drag * speed * speed + 1.0f);
        if (!(acceleration < drag)) break;
    }
    return speed * 1.2f;
}

inline bool parse_handling_baseline(std::string text, const std::string& name, RawHandlingBaseline& out) {
    std::istringstream lines(text); std::string line;
    while (std::getline(lines, line)) {
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream words(line); std::vector<std::string> fields; std::string field;
        while (words >> field) fields.push_back(field);
        if (fields.empty() || fields[0] != name) continue;
        if (fields.size() < 36 || fields[15].size() != 1) return false;
        auto number = [&](size_t i, float& value) {
            char* end = nullptr; value = std::strtof(fields[i].c_str(), &end);
            return end && *end == 0 && end != fields[i].c_str() && std::isfinite(value);
        };
        float submerged = 0, gears = 0;
        RawHandlingBaseline v;
        if (!number(1, v.mass) || !number(2, v.turn_mass) || !number(3, v.drag) ||
            !number(7, submerged) || !number(11, gears) || !number(12, v.velocity) ||
            !number(13, v.acceleration) || !number(17, v.brake) || !number(29, v.damage) ||
            v.mass <= 0 || v.velocity <= 0 || v.velocity > 1000 || submerged < 1 || submerged > 255 ||
            gears < 1 || gears > 5 || std::floor(submerged) != submerged || std::floor(gears) != gears) return false;
        v.submerged = static_cast<int>(submerged); v.gears = static_cast<int>(gears);
        v.drive = fields[15][0]; v.acceleration *= 0.4f; out = v; return true;
    }
    return false;
}
}
