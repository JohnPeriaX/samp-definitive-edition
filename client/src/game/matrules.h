#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// How a material of this game's has to be changed for an object of the server's. SA laid a texture plainly on whatever
// it was put on: it did not shine by itself, its soft parts let through what is behind, and it went with the object's own
// surface. This game's artists made some of them for one place of the map: windows that glow, ground that is laid out
// along the world. No engine here, so that it can be tested.
namespace sampde::matrules {

// What a picture lets through. cut: holes with hard edges, as leaves have. net: holes so fine that from afar a cut-out
// closes to a wall; this game has a material for its fences that stays half clear there. glass: whole areas one looks
// through.
enum class Through : uint8_t { nothing, cut, net, glass };
Through through(const uint8_t* bgra, int width, int height, size_t pitch);

// A texture of SA's one looks through, whose material in this game is a solid or a cut out one.
struct Soft {
    const char* pair;     // "texture", or "dictionary:texture" where only that dictionary's is one
    float opacity;        // of the whole, where this game's picture has none of its own
    const char* picture;  // this game's picture of it with its soft parts, or null
    Through how = Through::glass;
};
const Soft* soft(const std::string& dictionary, const std::string& texture);  // lower case; null: not one of them

// A texture of SA's or SA-MP's that this game has under another name, or whose stuff it has in its own quality: boards,
// concrete, carpets.
struct Twin {
    const char* pair;      // "dictionary:texture"
    const char* material;  // to draw instead: a path under Content, without "SanAndreas/"
    float red = 0, green = 0, blue = 0;  // its ColorMult, as light; 0: the one it has
    float tiling = 1;      // how often it repeats where SA's picture did once
};
const Twin* twin(const std::string& dictionary, const std::string& texture);  // lower case; null: it has none

// The fine relief this game lays over its wood, concrete, cloth, carpets and metal, for a picture it has not itself.
struct Relief {
    const char* picture;  // a path under Content, without "SanAndreas/Textures/"
    float tiling, depth;
};
const Relief* relief(const std::string& texture);  // by what its name says it is; null: nothing known

struct Change {
    const char* parent = nullptr;  // made anew from this one, below /Game/Common/Materials/; null: from itself
    bool own_surface = false;      // no longer laid out along the world: its tiling counts for nothing
    bool second = false;           // of the two pictures it blends SA's is the second
    float glow = 0;                // it shines at most this much; 0: it does not
    bool any() const { return parent || glow > 0; }
};
// `base`: the first of this game's bases above the material, in lower case ("mi_env_p_base"). `through`: what the
// server's colour or the picture lets through, `nothing` also where the material is right as it is. `both_sides`: what is
// there is seen from behind too. The names are SA's, of the texture.
Change change(const std::string& base, bool both_sides, Through through, const std::string& dictionary = {},
              const std::string& texture = {});

// The base below /Game/Common/Materials/ that is the same as `base`, seen from both sides; null: there is none, or it is
// one already.
const char* from_both_sides(const std::string& base);

// By how much to turn down a glow of this colour.
float turned_down(float r, float g, float b, float most);

}  // namespace sampde::matrules
