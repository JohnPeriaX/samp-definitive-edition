#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ui/rwmodel.h"

// A RenderWare model turned into what Unreal's ProceduralMeshComponent takes: centimetres with y the other way (the
// triangles' corners keep their order, as the Definitive's own meshes do), with normals and tangents worked out
// from the triangles, since half of SA-MP's models have none.
namespace sampde::runmesh {

struct Vector {
    float x = 0, y = 0, z = 0;
};
struct Uv {
    float u = 0, v = 0;
};
struct Colour {  // FLinearColor
    float r = 1, g = 1, b = 1, a = 1;
};
struct Tangent {  // FProcMeshTangent
    Vector x;
    bool flip = false;
    uint8_t pad[3] = {};
};
static_assert(sizeof(Vector) == 12 && sizeof(Uv) == 8 && sizeof(Tangent) == 16 && sizeof(Colour) == 16);

struct Section {  // one material
    std::vector<Vector> vertices, normals;
    std::vector<Uv> uvs;
    std::vector<Tangent> tangents;
    std::vector<int32_t> triangles;
    int material = 0;          // its number for SetObjectMaterial
    size_t part = 0;           // of the model's parts
    std::string txd, texture;  // lower case; texture empty: none
    uint32_t colour = 0;       // ARGB; 0: as the texture is
    std::shared_ptr<const rwmodel::Slide> slide;  // how the texture moves over it, null: it does not
    // How solid each corner is (the alpha of its own colour), where SA lets the model fade out; empty: all of it is solid.
    std::vector<Colour> fades;
    // A beam of light: nothing to see on it but that it fades. Its texture's coordinates are those of this game's own
    // beams then: v from 0 where it is the strongest to 1 where it ends, u across it.
    bool beam = false;
};

struct Mesh {
    std::string name;
    std::vector<Section> sections;
    float distance = 0;  // metres it is drawn from, 0 = unknown
    float centre[3] = {}, radius = 0;  // in metres and SA's axes
    std::vector<uint8_t> collision;    // the model's entry of SA-MP's collision file, empty: none
};

void build(const rwmodel::Model& model, bool both_sides, Mesh& out);

}  // namespace sampde::runmesh
