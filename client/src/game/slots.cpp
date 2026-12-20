#include "game/materials.h"

#include <algorithm>
#include <string>
#include <vector>

namespace sampde::materials {

std::vector<int> slots_for(const std::vector<std::vector<std::string>>& textures, int index, const std::vector<std::string>& slots) {
    const auto bare = [&slots](size_t s) { return slots[s].rfind("mi_", 0) == 0 ? slots[s].substr(3) : slots[s]; };
    const auto named = [&bare](const std::string& texture, size_t s) {
        const std::string n = bare(s);
        return !texture.empty() && (n == texture || n.rfind(texture + "_", 0) == 0);
    };
    const auto colour = [&bare](size_t s) { return bare(s).rfind("color_", 0) == 0; };
    std::vector<int> out;
    for (const std::vector<std::string>& geometry : textures) {
        if (index < 0 || static_cast<size_t>(index) >= geometry.size()) continue;
        for (size_t s = 0; s < slots.size(); ++s)
            if (named(geometry[index], s) && std::find(out.begin(), out.end(), static_cast<int>(s)) == out.end())
                out.push_back(static_cast<int>(s));
    }
    if (!out.empty() || index < 0) return out;
    // By place, among what no name ties together.
    std::vector<bool> taken(slots.size(), false);
    std::vector<std::string> first = textures.empty() ? std::vector<std::string>() : textures.front();
    if (first.empty())  // nothing known of the original: as many materials as this game's own slots, all textured
        for (size_t s = 0; s < slots.size(); ++s)
            if (!colour(s)) first.push_back("?");
    if (static_cast<size_t>(index) >= first.size()) return out;
    for (const std::string& texture : first)
        for (size_t s = 0; s < slots.size(); ++s)
            if (named(texture, s)) taken[s] = true;
    const bool plain = first[index].empty();
    int place = 0, materials = 0;  // of the same kind with no slot by name
    for (size_t i = 0; i < first.size(); ++i) {
        if (first[i].empty() != plain) continue;
        bool tied = false;
        for (size_t s = 0; s < slots.size() && !tied; ++s) tied = named(first[i], s);
        if (tied) continue;
        if (static_cast<int>(i) < index) ++place;
        ++materials;
    }
    std::vector<int> free;
    for (size_t s = 0; s < slots.size(); ++s)
        if (!taken[s] && colour(s) == plain) free.push_back(static_cast<int>(s));
    if (free.empty() && !plain)  // this game made a plain colour of a picture (a light's glow), or the other way round
        for (size_t s = 0; s < slots.size(); ++s)
            if (!taken[s]) free.push_back(static_cast<int>(s));
    const int n = static_cast<int>(free.size());
    if (n == 1) out.push_back(free[0]);
    else if (n == materials) out.push_back(free[n - 1 - place]);
    else if (materials == 1) out = free;  // SA's one picture covers what this game made of several (a door, its hinges)
    return out;
}

}  // namespace sampde::materials
