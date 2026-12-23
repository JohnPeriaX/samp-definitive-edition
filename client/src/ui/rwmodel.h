#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ui/txd.h"

// The models of the original GTA San Andreas and of SA-MP: its IMG archives (models/gta3.img, gta_int.img,
// SAMP/SAMP.img), its IDE files and its RenderWare clumps (.dff). Model previews (text draw font 5) show this game's own
// models (ui/umodel.h); from here come the shapes of SA-MP's own objects, which it does not have, and the numbers the
// tests compare with.
namespace sampde::rwmodel {

struct Vertex {
    float pos[3];
    float uv[2];
    uint32_t colour;  // prelit, 0xAABBGGRR; white where the model has none
};

// A texture that moves over its material (RpUVAnim): at each of these seconds its coordinates are scaled and moved by
// so much, evenly in between, and after the last one it begins anew.
struct Slide {
    struct Key {
        float time = 0;
        float scale[2] = {1, 1}, move[2] = {0, 0};
        bool looks_like(const Key& other) const {
            return scale[0] == other.scale[0] && scale[1] == other.scale[1] && move[0] == other.move[0] &&
                   move[1] == other.move[1];
        }
    };
    std::vector<Key> keys;  // by their times
    float length = 0;       // seconds
    Key at(double seconds) const;
};

struct Part {
    uint32_t first = 0, count = 0;  // into Model::indices
    int texture = -1;               // into Model::textures; -1: none, plain colour
    uint32_t colour = 0xFFFFFFFF;   // the material's, 0xAABBGGRR
    uint8_t paint = 0;              // 1..4: a vehicle's colour of that number in its place
    bool translucent = false;       // its material, texture or prelit colours have alpha
    bool lit = true;                // false: as bright as its prelit colours say, whatever the light
    int material = 0;               // of the geometry: what SetObjectMaterial counts
    std::string texture_name;       // as the material names it (lower case), also when there is no such texture
    std::shared_ptr<const Slide> slide;  // null: the texture stays where it is
};

struct Model {
    int id = -1;
    std::string name;
    bool vehicle = false;
    int colour1 = 1, colour2 = 1;  // a vehicle's first colours in carcols.dat
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Part> parts;
    std::vector<txd::Image> textures;
    std::vector<std::string> dictionaries;  // where each of them comes from (lower case), from Library::load
    std::string txd;                         // the model's own dictionary, the same
    float centre[3] = {}, radius = 0;  // the sphere around all its vertices
};

// The original game's models. Not thread-safe: one thread uses it.
class Library {
public:
    Library();
    ~Library();
    // Reads the archives' directories and the IDE files. SA-MP's own ("SAMP\\...") come from the folder `spare` where that
    // of the game has none. False: no archive in either.
    bool open(const std::wstring& folder, const std::wstring& spare = {});
    // The model with its textures. False, with the reason, when it cannot be had.
    bool load(int id, Model& out, std::string& why);
    // Only the textures its materials name, per geometry, in their order (lower case; empty: none).
    bool materials(int id, std::vector<std::vector<std::string>>& out, std::string& why);
    std::string name_of(int id) const;  // the model's name (lower case), empty: not in the IDE files
    float distance_of(int id) const;    // its draw distance in metres, 0 = unknown
    uint32_t flags_of(int id) const;    // its flags in the IDE files (0x200000: drawn from both sides)
    bool is_samps(const std::string& txd) const;  // a dictionary (lower case) of SA-MP's own archive
    // The model's entry of SA-MP's collision file (SAMP/SAMPCOL.img), whole, as it is in there ("COL3"); empty: none,
    // or not one the game can read.
    std::vector<uint8_t> collision(int id) const;
    // A texture of a dictionary, both lower case; null: none. Good until the next call of load or picture.
    const txd::Image* picture(const std::string& txd, const std::string& texture);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// What the game makes of a .dff: a clump with its frames (peds, weapons, animated objects), the one atomic of an
// object's model (IDE objs/tobj), or a vehicle.
enum class Shape : uint8_t { clump, atomic, vehicle };

// A clump out of a .dff, with the textures it names looked up by name (lower case). Vehicles leave out their
// damaged and far versions and get their wheel at every wheel dummy. An object's model is its first atomic that is
// not the damaged one, where its frame is or not: SA gives it a frame of its own (CFileLoader::SetRelatedModelInfoCB).
// False: not a clump this reads.
using FindTexture = const txd::Image* (*)(void* context, const std::string& name);
bool parse_clump(const uint8_t* data, size_t size, Shape shape, FindTexture find, void* context, Model& out,
                 std::string& why);

// The entries of a collision file ("COL3" after "COL3") by their names, lower case; the first of a name counts. Only
// whole ones whose counts and offsets stay inside: the game reads them without looking.
std::unordered_map<std::string, std::vector<uint8_t>> parse_collisions(const uint8_t* data, size_t size);
// A "COL2" entry as "COL3", the one kind the game reads: the same with an empty shadow mesh, 12 bytes more in its head.
// Any other entry comes back as it is.
std::vector<uint8_t> as_col3(std::vector<uint8_t> entry);

// The textures of every material of each geometry of a clump (lower case), in the clump's order: the order SA-MP
// numbers them by in SetObjectMaterial. False: not a clump.
bool material_textures(const uint8_t* data, size_t size, std::vector<std::vector<std::string>>& out);

// The first two colours of each vehicle (lower case) in a carcols.dat.
std::unordered_map<std::string, std::pair<int, int>> first_colours(const std::vector<uint8_t>& carcols);

// SA-MP's 256 vehicle colours (samp.dll's table: SA's carcols.dat 0..127 and its own 128..255), 0xFFBBGGRR.
uint32_t vehicle_colour(int index);

}  // namespace sampde::rwmodel
