#pragma once

#include <string>

// How a material of this game's has to be changed for an object of the server's. SA laid a texture plainly on whatever
// it was put on: it did not shine by itself, its soft parts let through what is behind, and it went with the object's own
// surface. This game's artists made some of them for one place of the map: windows that glow, ground that is laid out
// along the world. No engine here, so that it can be tested.
namespace sampde::matrules {

// A texture of SA's one looks through, whose material in this game is a solid one.
struct Soft {
    const char* pair;     // "texture", or "dictionary:texture" where only that dictionary's is one
    float opacity;        // of the whole, where this game's picture has none of its own
    const char* picture;  // this game's picture of it with its soft parts, or null
};
const Soft* soft(const std::string& dictionary, const std::string& texture);  // lower case; null: not one of them

struct Change {
    const char* parent = nullptr;  // made anew from this one, below /Game/Common/Materials/; null: from itself
    bool own_surface = false;      // no longer laid out along the world: its tiling counts for nothing
    float glow = 0;                // it shines at most this much; 0: it does not
    bool any() const { return parent || glow > 0; }
};
// `base`: the first of this game's bases above the material, in lower case ("mi_env_p_base"). `see_through`: the server's
// colour or the picture lets something through. `both_sides`: what is there is seen from behind too.
Change change(const std::string& base, bool both_sides, bool see_through);

// The base below /Game/Common/Materials/ that is the same as `base`, seen from both sides; null: there is none, or it is
// one already.
const char* from_both_sides(const std::string& base);

// By how much to turn down a glow of this colour.
float turned_down(float r, float g, float b, float most);

}  // namespace sampde::matrules
