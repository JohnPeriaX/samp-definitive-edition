#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "ui/txd.h"
#include "ui/upackage.h"

// This game's own models as pictures need them: the meshes of its paks (peds, vehicles, weapons, objects) with the
// textures of their materials, by SA's model ids. Which mesh a model has says the game's table GTASA_ModelData.
// Coordinates are SA's: metres, x to the right, y to the front, z up.
namespace sampde::umodel {

struct Vertex {
    float pos[3];
    float normal[3];
    float uv[2];
    uint32_t colour;  // 0xAABBGGRR; of this game's meshes red is how open the place is to light, the rest is white
};

struct Texture {
    std::string path;  // "/Game/..."; empty: of one model only, not to be shared
    txd::Image image;
};

struct Part {
    uint32_t first = 0, count = 0;           // into Model::indices
    int base = -1, bumps = -1, packed = -1;  // into Model::textures; packed: red metal, green roughness, blue light
    float tint[4] = {1, 1, 1, 1};            // times the base texture, linear
    uint8_t paint = 0;                       // 1..4: a vehicle's colour of that number is a factor too
    float metal = 0, rough = 0.7f;           // factors of `packed` where there is one
    float cut = 0;                           // what has less alpha is not drawn
    bool blended = false;                    // see-through
    bool coat = false;                       // clear varnish on it
    bool bright = false;                     // gives light itself: not shaded
};

struct Shape {
    bool ped = false, vehicle = false;
    float centre[3] = {}, radius = 0;  // the sphere around all its vertices
    float bounds[4] = {};              // the one of its collision in SA, the radius last; 0: not known
};

struct Model : Shape {
    int id = -1;
    std::string name;
    int colour1 = 1, colour2 = 1;  // a vehicle's first colours in carcols.dat
    bool lit = true;               // false: drawn without light, as the original's models are
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Part> parts;
    std::vector<std::shared_ptr<const Texture>> textures;
};

// Reads (part of) a file of the game, "Gameface/Content/..."; false: it is not there. From any thread.
using ReadFile = std::function<bool(const std::string& name, uint64_t from, uint64_t size, std::vector<uint8_t>& out)>;

struct Mesh;
struct Material;
struct Socket;

// Where to find the models. load() works from several threads at once, once open() is done.
class Library {
public:
    explicit Library(ReadFile read) : read_(std::move(read)) {}
    std::string open();  // the game's tables; empty: open, else what is wrong
    bool knows(int id) const;  // there is a mesh, or a skin close to it, for this model
    bool lists(int id) const;  // the game has such a number, with a mesh or without
    // The sphere around the collision SA has for this model: its middle and radius. SA-MP goes by it.
    bool bounds(int id, float out[4]) const;
    // The model with its textures, none larger than `most` pixels. False, with the reason, when it cannot be had.
    bool load(int id, int most, Model& out, std::string& why);
    // Gives a part of a model from elsewhere the material of that name ("/Game/..."), its textures the same. False:
    // there is none, or it has no picture.
    bool cover(const std::string& material, int most, Model& m, Part& part);

private:
    struct Entry {
        std::string name;             // lower case
        std::string mesh, blueprint;  // "/Game/..."; empty: none
    };
    struct Car {
        uint32_t extras = 0;  // the rules for its extra parts, as vehicles.ide has them
        int colour1 = 1, colour2 = 1;
    };
    struct Making;  // a model being put together

    void read_bounds();
    const Entry* entry(int id) const;
    bool file(const std::string& package, const char* extension, uint64_t from, uint64_t size, std::vector<uint8_t>& out) const;
    bool package(const std::string& path, upackage::Package& p, std::vector<uint8_t>& uexp, uint64_t most = 256u << 20) const;
    std::shared_ptr<const Material> material(const std::string& path, int depth = 0);
    std::shared_ptr<const Texture> texture(const std::string& path, int most);
    bool mesh(const std::string& path, Mesh& out, std::string& why) const;
    bool blueprint(const std::string& path, Making& m, std::string& why);
    std::vector<Socket> sockets(const std::string& skeleton) const;
    void wheels(const Mesh& body, Making& m);
    void clothe(const Mesh& body, Making& m);
    bool dress(const std::string& path, const std::string& slot, Making& m, Part& out);

    ReadFile read_;
    std::vector<Entry> entries_;
    std::unordered_map<std::string, int> stories_;  // the characters of the story, by name
    std::unordered_map<int, Car> cars_;
    std::unordered_map<int, std::array<float, 4>> bounds_;
    std::mutex mutex_;  // of these two
    std::map<std::string, std::shared_ptr<const Material>> materials_;
    std::map<std::string, std::weak_ptr<const Texture>> textures_;
};

// The sphere around all its vertices: the middle of their box, and the farthest one from it.
void surround(Model& m);

// Where samp.dll 0.3.7 puts a model in front of its camera, which looks along -Y with x to the left: found by running
// its three functions for peds, vehicles and all the rest (0x67a60, 0x67ce0, 0x682d0). The model turns (`turn`, by rows)
// about its own origin, which stands at x and z, so far away. SA-MP goes by the bounds of the collision, not by what is
// drawn: a weapon's are 0.25 m for all of them.
struct Stand {
    float x, z, away;
};
Stand stand(const Shape& s, float zoom, const float turn[9]);

}  // namespace sampde::umodel
