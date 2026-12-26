#include "ui/umodel.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "skinlist.h"
#include "ui/rwmodel.h"
#include "ui/sabounds.h"
#include "ui/utexture.h"

namespace sampde::umodel {

using upackage::Bytes;
using upackage::Export;
using upackage::Package;
using upackage::Property;
using upackage::Reader;

namespace {

constexpr char kTable[] = "/Game/SanAndreas/GameData/GTASA_ModelData";
constexpr char kShapes[] = "/Game/SanAndreas/GameData/GTASA_CollisionCache";
constexpr char kData[] = "Gameface/Content/OriginalData/GTASA/data/";
constexpr char kPlayer[] = "/Game/SanAndreas/Characters/Player/";
constexpr int kFirstOfFilms = 18631;  // from here on the table holds the cutscenes' models, and SA-MP has its own
constexpr int kLastPed = 311, kFirstWeapon = 321, kLastWeapon = 372;
constexpr int kCylinder = 1317;  // SA's marker for objects
constexpr uint64_t kMostFile = 256u << 20;

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool begins(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
bool ends(const std::string& s, const char* with) {
    const size_t n = std::strlen(with);
    return s.size() >= n && s.compare(s.size() - n, n, with) == 0;
}

// "/Game/A/B.B" is the object B in the package "/Game/A/B".
std::string package_of(const std::string& object) { return object.substr(0, object.find('.')); }
std::string last_of(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }

// How a thing stands in another, in Unreal's axes and centimetres: where its x, y and z go, and its origin.
struct Place {
    float m[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}};

    void apply(const float in[3], float out[3]) const {
        for (int i = 0; i < 3; ++i) out[i] = in[0] * m[0][i] + in[1] * m[1][i] + in[2] * m[2][i] + m[3][i];
    }
    // For normals: the axes by the squares of their lengths, so that a stretched thing keeps its slopes.
    void turn(const float in[3], float out[3]) const {
        out[0] = out[1] = out[2] = 0;
        for (int a = 0; a < 3; ++a) {
            const float square = m[a][0] * m[a][0] + m[a][1] * m[a][1] + m[a][2] * m[a][2];
            for (int i = 0; i < 3 && square > 0; ++i) out[i] += in[a] * m[a][i] / square;
        }
    }
};

Place within(const Place& inner, const Place& outer) {
    Place r;
    for (int row = 0; row < 4; ++row)
        for (int i = 0; i < 3; ++i) {
            r.m[row][i] = inner.m[row][0] * outer.m[0][i] + inner.m[row][1] * outer.m[1][i] + inner.m[row][2] * outer.m[2][i];
            if (row == 3) r.m[row][i] += outer.m[3][i];
        }
    return r;
}

Place from_quat(const float q[4], const float at[3], const float scale[3]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    Place p;
    const float r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
                           {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
                           {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}};
    for (int a = 0; a < 3; ++a)
        for (int i = 0; i < 3; ++i) p.m[a][i] = r[a][i] * scale[a];
    std::copy(at, at + 3, p.m[3]);
    return p;
}

// FRotator: pitch, yaw, roll in degrees.
Place from_rotator(const float turn[3], const float at[3], const float scale[3]) {
    const float k = 3.14159265f / 180;
    const float sp = std::sin(turn[0] * k), cp = std::cos(turn[0] * k), sy = std::sin(turn[1] * k), cy = std::cos(turn[1] * k),
                sr = std::sin(turn[2] * k), cr = std::cos(turn[2] * k);
    const float r[3][3] = {{cp * cy, cp * sy, sp},
                           {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
                           {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
    Place p;
    for (int a = 0; a < 3; ++a)
        for (int i = 0; i < 3; ++i) p.m[a][i] = r[a][i] * scale[a];
    std::copy(at, at + 3, p.m[3]);
    return p;
}

// The way back of a place that only turns and moves.
Place back(const Place& p) {
    Place b;
    for (int a = 0; a < 3; ++a)
        for (int i = 0; i < 3; ++i) b.m[a][i] = p.m[i][a];
    for (int i = 0; i < 3; ++i) b.m[3][i] = -(p.m[3][0] * b.m[0][i] + p.m[3][1] * b.m[1][i] + p.m[3][2] * b.m[2][i]);
    return b;
}

Place yaw(float degrees) {
    static constexpr float kNowhere[3] = {}, kOne[3] = {1, 1, 1};
    const float turn[3] = {0, degrees, 0};
    return from_rotator(turn, kNowhere, kOne);
}
Place turned_round() { return yaw(180); }

bool floats(const Property& p, float* out, size_t n) {
    if (p.size != n * 4) return false;
    std::memcpy(out, p.data, n * 4);
    return true;
}

}  // namespace

// A mesh as its package has it: Unreal's axes, centimetres.
struct Mesh {
    struct Section {
        int material = 0;
        uint32_t first = 0, count = 0;  // of the indices
    };
    struct Bone {
        std::string name;  // lower case
        int parent = -1;
        Place place;  // in its parent
    };
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Section> sections;
    std::vector<std::pair<std::string, std::string>> materials;  // the package, and the name of the slot
    std::vector<Bone> bones;
    std::vector<uint16_t> hangs;  // by vertex: the bone it hangs on most
    std::string skeleton, wheel;  // packages; the wheel is a vehicle's
    std::vector<std::pair<std::string, float>> wears;  // a ped's hats and glasses, and how often each; empty: none of them

    Place of_bone(const std::string& name) const {
        Place p;
        for (int i = static_cast<int>(bones.size()) - 1; i >= 0; --i) {
            if (bones[static_cast<size_t>(i)].name != name) continue;
            for (int depth = 0; i >= 0 && depth < 64; i = bones[static_cast<size_t>(i)].parent, ++depth)
                p = within(p, bones[static_cast<size_t>(i)].place);
            break;
        }
        return p;
    }
};

// A place on a skeleton for something else.
struct Socket {
    std::string name, bone;  // lower case
    Place place;             // in the bone
    bool moved = false, turned = false;
};

// What a chain of material instances says: each what it sets itself, over what its parent says.
struct Material {
    std::string own, root;                        // the name of the first, and of the material at the end of the chain
    std::map<std::string, std::string> textures;  // packages; empty: none
    std::map<std::string, std::array<float, 4>> vectors;
    std::map<std::string, float> scalars;
    std::string blend, shading;
    float clip = 1.0f / 3;

    std::string texture(const char* name) const {
        const auto it = textures.find(name);
        return it == textures.end() ? std::string() : it->second;
    }
    float scalar(const char* name, float otherwise) const {
        const auto it = scalars.find(name);
        return it == scalars.end() ? otherwise : it->second;
    }
};

struct Library::Making {
    Model& out;
    int most;                          // pixels of a texture
    Place stands;                      // peds look along Unreal's x, everything else along its -y as in SA
    const Car* car = nullptr;
    std::map<std::string, int> known;  // which texture is where in the model

    void add(Library& from, const Mesh& mesh, const Place& at);
};

namespace {

// --- meshes ----------------------------------------------------------------------------------------------------

constexpr uint32_t kMostVertices = 1u << 21;

struct Bulk {
    const uint8_t* p = nullptr;
    uint32_t size = 0, count = 0;  // of an element, and how many
};

Bulk bulk(Reader& r) {
    Bulk b;
    const int32_t size = r.i32(), count = r.i32();
    if (size < 0 || size > 255 || count < 0 || !r.has(static_cast<uint64_t>(size) * static_cast<uint64_t>(count))) {
        r.ok = false;
        return b;
    }
    b = {r.p, static_cast<uint32_t>(size), static_cast<uint32_t>(count)};
    r.p += static_cast<size_t>(size) * static_cast<size_t>(count);
    return b;
}

struct Strip {
    uint8_t global = 0, cls = 0;
};
Strip strip(Reader& r) {
    Strip s;
    s.global = r.get<uint8_t>();
    s.cls = r.get<uint8_t>();
    return s;
}

float half(uint16_t h) {
    const uint32_t sign = static_cast<uint32_t>(h & 0x8000) << 16, e = h >> 10 & 31, m = h & 1023;
    if (e == 0) {
        const float f = static_cast<float>(m) / 16777216.0f;  // 2^-24
        return sign ? -f : f;
    }
    const uint32_t bits = sign | (e == 31 ? 0x7F800000 : (e + 112) << 23) | m << 13;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// The positions, then normals and texture coordinates.
bool vertex_buffers(Reader& r, std::vector<Vertex>& out) {
    const int32_t stride = r.i32(), n = r.i32();
    const Bulk places = bulk(r);
    if (!r.ok || stride != 12 || places.size != 12 || n < 0 || places.count != static_cast<uint32_t>(n) || places.count > kMostVertices)
        return false;
    strip(r);
    const int32_t sets = r.i32(), again = r.i32();
    const bool full = r.flag(), fine = r.flag();
    const Bulk tangents = bulk(r), uvs = bulk(r);
    const size_t each = fine ? 16 : 8, uv_each = full ? 8 : 4;
    if (!r.ok || again != n || sets < 1 || sets > 8) return false;
    if (static_cast<size_t>(tangents.size) * tangents.count != each * places.count) return false;
    if (static_cast<size_t>(uvs.size) * uvs.count != uv_each * static_cast<size_t>(sets) * places.count) return false;
    out.resize(places.count);
    for (size_t i = 0; i < out.size(); ++i) {
        Vertex& v = out[i];
        std::memcpy(v.pos, places.p + i * 12, 12);
        for (int a = 0; a < 3; ++a) {  // the second of the two is the normal
            if (fine) {
                int16_t t;
                std::memcpy(&t, tangents.p + i * 16 + 8 + a * 2, 2);
                v.normal[a] = static_cast<float>(t) / 32767.0f;
            } else {
                v.normal[a] = static_cast<float>(static_cast<int8_t>(tangents.p[i * 8 + 4 + static_cast<size_t>(a)])) / 127.0f;
            }
        }
        const uint8_t* uv = uvs.p + i * uv_each * static_cast<size_t>(sets);
        if (full) {
            std::memcpy(v.uv, uv, 8);
        } else {
            uint16_t h[2];
            std::memcpy(h, uv, 4);
            v.uv[0] = half(h[0]);
            v.uv[1] = half(h[1]);
        }
        v.colour = 0xFFFFFFFF;
    }
    return true;
}

bool colour_buffer(Reader& r, std::vector<Vertex>& vertices) {
    strip(r);
    r.i32();  // its stride
    const int32_t n = r.i32();
    if (n <= 0) return r.ok;
    const Bulk b = bulk(r);
    if (!r.ok || b.size != 4 || b.count != vertices.size()) return false;
    for (size_t i = 0; i < vertices.size(); ++i) vertices[i].colour = 0xFFFFFF00u | b.p[i * 4 + 2];  // blue, green, red
    return true;
}

bool indices_of(const Bulk& b, bool wide, size_t vertices, std::vector<uint32_t>& out) {
    const size_t each = wide ? 4 : 2, n = static_cast<size_t>(b.size) * b.count / each;
    out.resize(n);
    for (size_t i = 0; i < n; ++i) {
        if (wide) {
            std::memcpy(&out[i], b.p + i * 4, 4);
        } else {
            uint16_t v;
            std::memcpy(&v, b.p + i * 2, 2);
            out[i] = v;
        }
        if (out[i] >= vertices) return false;
    }
    return true;
}

Bulk raw_indices(Reader& r, bool& wide) {  // FRawStaticIndexBuffer
    wide = r.flag();
    const Bulk b = bulk(r);
    r.flag();  // whether to widen it
    return b;
}

// One level of detail; only the first is kept.
bool static_level(Reader& r, bool keep, Mesh& out) {
    strip(r);
    const uint32_t sections = r.count(5 * 4 + 4 * 4);
    std::vector<Mesh::Section> found;
    for (uint32_t i = 0; i < sections; ++i) {
        Mesh::Section s;
        s.material = r.i32();
        s.first = r.get<uint32_t>();
        s.count = r.get<uint32_t>() * 3;
        r.skip(2 * 4 + 4 * 4);  // its first and last vertex; collision, shadow, always opaque, ray tracing
        found.push_back(s);
    }
    r.f32();  // how far it is from the finest
    const bool gone = r.flag(), here = r.flag();
    if (!r.ok) return false;
    if (gone) return !keep;
    if (!here) return false;  // streamed: none of this game's is
    const Strip s = strip(r);
    std::vector<Vertex> vertices;
    if (!vertex_buffers(r, vertices) || !colour_buffer(r, vertices)) return false;
    bool wide = false, other = false;
    const Bulk indices = raw_indices(r, wide);
    if (!(s.cls & 4)) raw_indices(r, other);  // turned round
    raw_indices(r, other);                    // of the depth pass
    if (!(s.cls & 4)) raw_indices(r, other);
    if (!(s.global & 1)) raw_indices(r, other);  // lines, for the editor
    if (!(s.cls & 8)) bulk(r);                   // for ray tracing
    for (uint32_t i = 0; i < sections + 1; ++i) {  // how to pick a random place on it
        r.skip(uint64_t{r.count(4)} * 4);
        r.skip(uint64_t{r.count(4)} * 4);
        r.f32();
    }
    r.skip(3 * 4);  // the sizes of its buffers
    if (!r.ok) return false;
    if (!keep) return true;
    out.vertices = std::move(vertices);
    out.sections = std::move(found);
    return indices_of(indices, wide, out.vertices.size(), out.indices);
}

bool static_mesh(Reader& r, Mesh& out) {
    strip(r);
    r.flag();           // cooked
    r.skip(4 + 4 + 16);  // what it collides with, what walks on it, its guid
    r.skip(uint64_t{r.count(4)} * 4);  // sockets
    const int32_t levels = r.i32();
    if (!r.ok || levels < 1 || levels > 8) return false;
    for (int32_t i = 0; i < levels; ++i)
        if (!static_level(r, i == 0, out)) return false;
    r.get<uint8_t>();
    const Strip s = strip(r);
    if (!(s.global & 2) && !(s.cls & 1))
        for (int32_t i = 0; i < levels; ++i)
            if (r.flag()) return false;  // a distance field: none of this game's has one
    r.skip(7 * 4);  // its bounds
    r.flag();
    r.skip(8 * 8);  // from which size on each level is used
    if (r.flag()) {  // what it hides behind it
        r.skip(uint64_t{r.count(12)} * 12);
        r.skip(uint64_t{r.count(2)} * 2);
    }
    if (r.flag()) return false;  // SpeedTree: none here
    const uint32_t materials = r.count(4 + 8 + 24);
    for (uint32_t i = 0; i < materials; ++i) {
        std::string path = r.package->package_of(r.i32());
        out.materials.emplace_back(std::move(path), r.name());
        r.skip(24);  // the density of its texture coordinates
    }
    return r.ok;
}

bool skeletal_mesh(Reader& r, Mesh& out) {
    strip(r);
    r.skip(7 * 4);  // its bounds
    const uint32_t materials = r.count(4 + 8 + 4 + 24);
    for (uint32_t i = 0; i < materials; ++i) {
        std::string path = r.package->package_of(r.i32());
        out.materials.emplace_back(std::move(path), r.name());
        if (r.flag()) r.name();
        r.skip(24);
    }
    const uint32_t bones = r.count(12);
    for (uint32_t i = 0; i < bones; ++i) {
        Mesh::Bone b;
        b.name = lower(r.name());
        b.parent = r.i32();
        if (b.parent >= static_cast<int>(i)) return false;
        out.bones.push_back(std::move(b));
    }
    const uint32_t poses = r.count(40);
    if (poses != bones) return false;
    for (Mesh::Bone& b : out.bones) {
        const auto v = r.get<std::array<float, 10>>();  // turned, at, stretched
        b.place = from_quat(&v[0], &v[4], &v[7]);
    }
    r.skip(uint64_t{r.count(12)} * 12);  // the bones by name
    r.flag();                            // cooked
    if (r.i32() < 1) return false;

    strip(r);
    const bool gone = r.flag(), here = r.flag();
    r.skip(uint64_t{r.count(2)} * 2);  // the bones it needs
    if (!r.ok || gone || !here) return false;
    struct Hangs {
        uint32_t first = 0, count = 0;
        std::vector<uint16_t> bones;
    };
    std::vector<Hangs> hangs;
    const uint32_t sections = r.count(40);
    for (uint32_t i = 0; i < sections; ++i) {
        const Strip s = strip(r);
        Mesh::Section m;
        Hangs h;
        m.material = r.get<uint16_t>();
        m.first = r.get<uint32_t>();
        m.count = r.get<uint32_t>() * 3;
        r.flag();
        r.get<uint8_t>();
        r.flag();
        h.first = r.get<uint32_t>();
        if (r.i32() != 0) return false;  // cloth: none here
        const uint32_t own = r.count(2);
        for (uint32_t b = 0; b < own; ++b) h.bones.push_back(r.get<uint16_t>());
        h.count = r.get<uint32_t>();
        r.skip(4 + 2 + 16 + 4);  // most bones of a vertex, the cloth's names
        if (!(s.cls & 1)) {      // vertices at one place
            r.skip(uint64_t{r.count(4)} * 4);
            r.skip(uint64_t{r.count(8)} * 8);
        }
        const bool off = r.flag();
        if (!off) out.sections.push_back(m);
        hangs.push_back(std::move(h));
    }
    r.skip(uint64_t{r.count(2)} * 2);  // the bones it moves with
    r.skip(4);
    strip(r);
    const uint8_t width = r.get<uint8_t>();
    const Bulk indices = bulk(r);
    if (!r.ok || (width != 2 && width != 4) || indices.size != width) return false;
    if (!vertex_buffers(r, out.vertices)) return false;
    if (!indices_of(indices, width == 4, out.vertices.size(), out.indices)) return false;

    strip(r);
    r.flag();
    const uint32_t most = r.get<uint32_t>();
    r.skip(4);
    const uint32_t n = r.get<uint32_t>();
    const bool wide = r.flag();
    const Bulk weights = bulk(r);
    if (!r.ok || n != out.vertices.size() || most < 1 || most > 12) return false;
    const size_t each = static_cast<size_t>(weights.size) * weights.count / std::max<size_t>(n, 1);
    if (each < most * (wide ? 3 : 2)) return false;
    out.hangs.assign(n, 0);
    for (const Hangs& h : hangs)
        for (uint64_t v = h.first; v < uint64_t{h.first} + h.count && v < n; ++v) {
            const uint8_t* p = weights.p + v * each;  // the bone with the greatest weight comes first
            const size_t b = wide ? p[0] | p[1] << 8 : p[0];
            if (b < h.bones.size() && h.bones[b] < out.bones.size()) out.hangs[static_cast<size_t>(v)] = h.bones[b];
        }
    strip(r);
    r.i32();
    bulk(r);  // where each vertex's weights are, when their number varies
    return r.ok;
}

// --- vehicles --------------------------------------------------------------------------------------------------

// Which extra parts a vehicle shows, by the rules in vehicles.ide (CVehicleModelInfo::ChooseComponent): two times a
// rule and three numbers of four bits. SA rolls dice where there is a choice; here always the first one counts, so
// that a picture stays the same. Without a rule SA adds a part now and then: here none.
bool shows_extra(uint32_t rules, int number) {
    for (int half_of = 0; half_of < 2; ++half_of, rules >>= 16) {
        const uint32_t rule = rules >> 12 & 15;
        if (rule == 1 || rule == 3) {  // always one of them; one of them or none
            for (int i = 2; i >= 0; --i) {
                const int one = static_cast<int>(rules >> (4 * i) & 15);
                if (one == 15) continue;
                if (one == number) return true;
                break;
            }
        } else if (rule == 4 && number == 0) {  // any of the six
            return true;
        }
    }
    return false;
}

bool shown(const std::string& bone, uint32_t extras) {
    if (ends(bone, "_dam") || ends(bone, "_vlo")) return false;
    if (!begins(bone, "extra")) return true;
    const int number = bone.size() > 5 && bone[5] >= '1' && bone[5] <= '6' ? bone[5] - '1' : -1;
    return number >= 0 && shows_extra(extras, number);
}

// A vehicle's colour a material takes: MI_VehicleColor1, MI_VehicleGrunge2, or SA's own marks for them in the name.
uint8_t paint_of(const std::string& name) {
    for (const char* kind : {"mi_vehiclecolor", "mi_vehiclegrunge", "mi_vehiclesolid", "vehiclecolor", "vehiclegrunge", "vehiclesolid"}) {
        const size_t n = std::strlen(kind);
        if (begins(name, kind) && name.size() > n && name[n] >= '1' && name[n] <= '4' && (name.size() == n + 1 || !std::isdigit(static_cast<unsigned char>(name[n + 1]))))
            return static_cast<uint8_t>(name[n] - '0');
    }
    static constexpr const char* kMarks[] = {"_3cff00ff", "_ff00afff", "_00ffffff", "_ff00ffff"};
    for (uint8_t i = 0; i < 4; ++i)
        if (ends(name, kMarks[i])) return static_cast<uint8_t>(i + 1);
    return 0;
}

}  // namespace

// --- the library -----------------------------------------------------------------------------------------------

bool Library::file(const std::string& package, const char* extension, uint64_t from, uint64_t size, Bytes& out) const {
    if (begins(package, "/Game/")) return read_("Gameface/Content/" + package.substr(6) + extension, from, size, out);
    if (begins(package, "/Engine/")) return read_("Engine/Content/" + package.substr(8) + extension, from, size, out);
    return false;
}

bool Library::package(const std::string& path, Package& p, Bytes& uexp, uint64_t most) const {
    Bytes uasset;
    return file(path, ".uasset", 0, kMostFile, uasset) && p.read(uasset) && file(path, ".uexp", 0, most, uexp);
}

std::string Library::open() {
    Package p;
    Bytes uexp;
    if (!package(kTable, p, uexp) || p.exports.empty()) return "the game's table of models is not readable";
    Reader r(p, uexp, p.exports[0]);
    Property table;
    while (upackage::next(r, table) && table.name != "ModelData") {}
    if (table.name != "ModelData" || !r.ok) return "the game's table of models is another one";
    r = table.read(p);
    const uint32_t count = r.count(40);
    r.skip(49);  // what an entry is
    entries_.reserve(count);
    for (uint32_t i = 0; i < count && r.ok; ++i) {
        Entry e;
        r.get<uint8_t>();
        e.name = lower(r.text());
        const int32_t id = r.i32();
        const std::string mesh = r.name();
        r.text();
        if (r.i32()) {  // SA's effects of the model
            r.text();
            r.skip(uint64_t{r.count(1)});
        }
        const uint32_t shape = r.count(1);  // its collision, in the file's own format; only vehicles have it here
        if (r.ok && shape >= 72 && id < kFirstOfFilms) {
            const bool headed = std::memcmp(r.p, "COL", 3) == 0, first = !headed || r.p[3] == 'L';  // of its first kind the
            const uint8_t* at = r.p + (headed ? 32 : 0);                                              // radius comes first
            std::array<float, 4>& b = bounds_[id];
            std::memcpy(b.data(), first ? at + 4 : at + 24, 12);
            std::memcpy(&b[3], first ? at : at + 36, 4);
        }
        r.skip(shape);
        r.skip(uint64_t{r.count(28)} * 28);  // its frames
        const std::string cls = r.name();
        r.text();
        if (!r.ok || id != static_cast<int32_t>(i)) break;
        if (begins(mesh, "/Game/")) e.mesh = package_of(mesh);
        else if (begins(cls, "/Game/")) e.blueprint = package_of(cls);
        entries_.push_back(std::move(e));
    }
    if (entries_.size() != count || count == 0) return "the game's table of models is broken";
    for (size_t i = kFirstOfFilms; i < entries_.size(); ++i)
        if (entries_[i].mesh.find("/Characters/") != std::string::npos) stories_.emplace(entries_[i].name, static_cast<int>(i));

    read_bounds();

    Bytes text;
    std::unordered_map<std::string, std::pair<int, int>> colours;
    if (read_(std::string(kData) + "carcols.dat", 0, kMostFile, text)) colours = rwmodel::first_colours(text);
    if (read_(std::string(kData) + "vehicles.ide", 0, kMostFile, text)) {
        const std::string all(text.begin(), text.end());
        for (size_t at = 0; at < all.size();) {
            const size_t end = std::min(all.find('\n', at), all.size());
            const std::string line = all.substr(at, end - at);
            at = end + 1;
            char name[32] = {}, rules[32] = {};
            int id = 0;
            // id, model, dictionary, kind, handling, name in the game, animations, class, frequency, flags, rules
            if (sscanf_s(line.c_str(), " %d , %31[^, \t] , %*[^,] , %*[^,] , %*[^,] , %*[^,] , %*[^,] , %*[^,] , %*[^,] , %*[^,] , %31[0-9a-fA-F]", &id,
                         name, static_cast<unsigned>(sizeof(name)), rules, static_cast<unsigned>(sizeof(rules))) < 2)
                continue;
            Car& car = cars_[id];
            car.extras = static_cast<uint32_t>(std::strtoul(rules, nullptr, 16));
            const auto c = colours.find(lower(name));
            if (c != colours.end()) car.colour1 = c->second.first, car.colour2 = c->second.second;
        }
    }
    return {};
}

// Of everything but vehicles, peds and weapons the bounds of the collisions are in a table of their own.
void Library::read_bounds() {
    for (int id = kFirstWeapon; id <= kLastWeapon; ++id) bounds_[id] = {0, 0, 0, 0.25f};  // SA has one box for them all
    Package p;
    Bytes uexp;
    if (!package(kShapes, p, uexp) || p.exports.empty()) return;
    Property items;
    Reader r(p, uexp, p.exports[0]);
    while (upackage::next(r, items) && items.name != "ColItems") {}
    if (items.name != "ColItems" || !r.ok) return;
    r = items.read(p);
    const uint32_t count = r.count(40);
    r.skip(49);  // what an entry is
    for (uint32_t i = 0; i < count && r.ok; ++i) {
        std::array<float, 4> b{};
        int32_t id = -1;
        for (Property q; upackage::next(r, q);) {
            if (q.name == "ModelIndex") id = q.read(p).i32();
            if (q.name != "Bounds") continue;
            Reader in = q.read(p);
            for (Property x; upackage::next(in, x);) {
                if (x.name == "SphereCentre") floats(x, b.data(), 3);
                else if (x.name == "SphereRadius") b[3] = x.read(p).f32();
            }
        }
        if (r.ok && id >= 0 && id < kFirstOfFilms) bounds_.emplace(id, b);
    }
    for (const SaBounds& b : kSaBounds)
        bounds_[b.model] = {static_cast<float>(b.x) / 1000, 0, static_cast<float>(b.z) / 1000, static_cast<float>(b.radius) / 1000};
}

bool Library::bounds(int id, float out[4]) const {
    const auto it = bounds_.find(id);
    if (it == bounds_.end() || !(it->second[3] > 0)) return false;
    std::copy(it->second.begin(), it->second.end(), out);
    return true;
}

const Library::Entry* Library::entry(int id) const {
    if (id < 0 || id >= kFirstOfFilms || static_cast<size_t>(id) >= entries_.size()) return nullptr;
    const auto use = [](const Entry& e) { return !e.mesh.empty() || !e.blueprint.empty(); };
    if (id <= kLastPed) {
        if (const int like = skinlist::like(id); like >= 0) return entry(like);  // also where the table names a mesh: the game has none
        for (const skinlist::Skin& s : skinlist::kStory) {
            if (s.id != id) continue;
            const auto it = stories_.find(s.name);
            return it == stories_.end() ? nullptr : &entries_[static_cast<size_t>(it->second)];
        }
    }
    const Entry& e = entries_[static_cast<size_t>(id)];
    return use(e) ? &e : nullptr;
}

bool Library::knows(int id) const { return id == 0 || skinlist::like(id) == 0 || entry(id) != nullptr; }

bool Library::lists(int id) const {
    return knows(id) || (id > 0 && id < kFirstOfFilms && static_cast<size_t>(id) < entries_.size() && !entries_[id].name.empty());
}

std::shared_ptr<const Material> Library::material(const std::string& path, int depth) {
    if (path.empty() || depth > 12) return nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = materials_.find(path);
        if (it != materials_.end()) return it->second;
    }
    auto m = std::make_shared<Material>();
    Package p;
    Bytes uexp;
    // What a material says of itself comes first in its file, its shaders behind that are of no use here.
    if (package(path, p, uexp, 1u << 20)) {
        const Export* e = nullptr;
        for (const Export& x : p.exports)
            if (!e && (begins(x.cls, "MaterialInstance") || x.cls == "Material")) e = &x;
        if (e && e->at < uexp.size()) {
            std::vector<Property> own;
            Property q;
            std::string parent;
            for (Reader r(p, uexp.data() + e->at, uexp.data() + uexp.size()); upackage::next(r, q);) {
                if (q.name == "Parent") parent = p.package_of(q.read(p).i32());
                own.push_back(q);
            }
            if (const auto above = material(parent, depth + 1)) *m = *above;
            if (e->cls == "Material") m->root = last_of(path);
            const auto say = [&](const Property& s) {
                Reader v = s.read(p);
                if (s.name == "BlendMode") m->blend = v.name();
                else if (s.name == "ShadingModel") m->shading = v.name();
                else if (s.name == "OpacityMaskClipValue") m->clip = v.f32();
            };
            for (const Property& s : own) {
                Reader v = s.read(p);
                if (s.name == "BasePropertyOverrides") {
                    for (Property x; upackage::next(v, x);) say(x);
                } else if (s.name == "TextureParameterValues" || s.name == "VectorParameterValues" || s.name == "ScalarParameterValues") {
                    const uint32_t n = v.count(1);
                    if (!v.ok || !n) continue;
                    v.name(), v.name(), v.skip(8), v.name(), v.skip(17);  // what an entry is
                    for (uint32_t i = 0; i < n && v.ok; ++i) {
                        const std::string name = v.name();
                        v.skip(1 + 4);  // of the material itself, not of one of its layers
                        if (s.name[0] == 'T') m->textures[name] = p.package_of(v.i32());
                        else if (s.name[0] == 'V') m->vectors[name] = v.get<std::array<float, 4>>();
                        else m->scalars[name] = v.f32();
                        v.skip(16);
                    }
                } else {
                    say(s);
                }
            }
        }
    }
    m->own = last_of(path);
    std::lock_guard<std::mutex> lock(mutex_);
    return materials_.emplace(path, std::move(m)).first->second;
}

std::shared_ptr<const Texture> Library::texture(const std::string& path, int most) {
    const std::string key = path + "@" + std::to_string(most);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = textures_.find(key);
        if (it != textures_.end())
            if (auto t = it->second.lock()) return t;
    }
    Bytes uasset, uexp;
    if (!file(path, ".uasset", 0, kMostFile, uasset) || !file(path, ".uexp", 0, kMostFile, uexp)) return nullptr;
    auto t = std::make_shared<Texture>();
    t->path = path;
    std::string why;
    const auto bulk = [&](uint64_t from, uint64_t size, Bytes& out) {
        return file(path, ".ubulk", from, size, out) && out.size() == size;
    };
    if (!utexture::levels(uasset, uexp, most, bulk, t->image, why)) return nullptr;
    std::lock_guard<std::mutex> lock(mutex_);
    textures_[key] = t;
    return t;
}

bool Library::mesh(const std::string& path, Mesh& out, std::string& why) const {
    Package p;
    Bytes uexp;
    if (!package(path, p, uexp)) {
        why = "the game has no " + path;
        return false;
    }
    const Export* fixed = p.find("StaticMesh");
    const Export* e = fixed ? fixed : p.find("SkeletalMesh");
    if (!e) {
        why = path + " is no mesh";
        return false;
    }
    Reader r(p, uexp, *e);
    bool colours = false;
    for (Property q; upackage::next(r, q);)
        if (q.name == "bHasVertexColors") colours = q.on;
    if (!r.ok || r.i32() != 0 || !(fixed ? static_mesh(r, out) : skeletal_mesh(r, out)) ||
        (!fixed && colours && !colour_buffer(r, out.vertices))) {
        why = path + " is not readable";
        return false;
    }
    if (fixed) return true;
    for (size_t i = 0; i < p.imports.size(); ++i)
        if (p.imports[i].cls == "Skeleton") out.skeleton = p.package_of(-static_cast<int32_t>(i) - 1);
    if (const Export* ped = p.find("GTASkeletalUserData")) {
        Reader d(p, uexp, *ped);
        for (Property q; upackage::next(d, q);) {
            if (q.name != "NextGenVariationData") continue;
            Reader v = q.read(p);
            for (Property x; upackage::next(v, x);) {
                if (x.name != "Attachments") continue;
                Reader a = x.read(p);
                const uint32_t n = a.count(1);
                a.name(), a.name(), a.skip(8), a.name(), a.skip(17);  // what an entry is
                for (uint32_t i = 0; i < n && a.ok; ++i) {
                    std::pair<std::string, float> one;
                    for (Property y; upackage::next(a, y);) {
                        if (y.name == "Mesh") one.first = p.package_of(y.read(p).i32());
                        else if (y.name == "Weight") one.second = y.read(p).f32();
                    }
                    out.wears.push_back(std::move(one));
                }
            }
        }
    }
    if (const Export* car = p.find("GTAVehicleUserData")) {
        Reader d(p, uexp, *car);
        for (Property q; upackage::next(d, q);)
            if (q.name == "WheelMesh") out.wheel = p.package_of(q.read(p).i32());
    }
    return true;
}

// A model that is a blueprint only (trees, telegraph poles): its meshes, each where it stands in it.
bool Library::blueprint(const std::string& path, Making& m, std::string& why) {
    Package p;
    Bytes uexp;
    if (!package(path, p, uexp)) {
        why = "the game has no " + path;
        return false;
    }
    for (const Export& e : p.exports) {
        if (!ends(e.cls, "StaticMeshComponent")) continue;
        std::string of;
        float at[3] = {}, turn[3] = {}, scale[3] = {1, 1, 1};
        Reader r(p, uexp, e);
        for (Property q; upackage::next(r, q);) {
            if (q.name == "StaticMesh") of = p.package_of(q.read(p).i32());
            else if (q.name == "RelativeLocation") floats(q, at, 3);
            else if (q.name == "RelativeRotation") floats(q, turn, 3);
            else if (q.name == "RelativeScale3D") floats(q, scale, 3);
        }
        Mesh one;
        if (!of.empty() && mesh(of, one, why)) m.add(*this, one, from_rotator(turn, at, scale));
    }
    if (m.out.indices.empty() && why.empty()) why = path + " has no mesh";
    return !m.out.indices.empty();
}

// What a ped wears. The game rolls dice between a few hats and glasses and none; here it is what the ped has on most
// often, so that a picture stays the same. Its place is the socket of the same name.
void Library::clothe(const Mesh& body, Making& m) {
    float none = 0, all = 0, most = 0;
    std::string what;
    for (const auto& [mesh, weight] : body.wears) {
        (mesh.empty() ? none : all) += weight;
        if (!mesh.empty() && weight >= most) most = weight, what = mesh;
    }
    Mesh worn;
    std::string why;
    if (all <= none || !mesh(what, worn, why)) return;
    const std::string name = lower(last_of(what));
    for (const Socket& s : sockets(body.skeleton))
        if (s.name == name) return m.add(*this, worn, within(s.place, body.of_bone(s.bone)));
}

std::vector<Socket> Library::sockets(const std::string& skeleton) const {
    std::vector<Socket> all;
    Package p;
    Bytes uexp;
    if (skeleton.empty() || !package(skeleton, p, uexp)) return all;
    for (const Export& e : p.exports) {
        if (e.cls != "SkeletalMeshSocket") continue;
        Socket s;
        float at[3] = {}, turn[3] = {}, scale[3] = {1, 1, 1};
        Reader r(p, uexp, e);
        for (Property q; upackage::next(r, q);) {
            if (q.name == "SocketName") s.name = lower(q.read(p).name());
            else if (q.name == "BoneName") s.bone = lower(q.read(p).name());
            else if (q.name == "RelativeLocation") s.moved = floats(q, at, 3);
            else if (q.name == "RelativeRotation") s.turned = floats(q, turn, 3);
            else if (q.name == "RelativeScale") floats(q, scale, 3);
        }
        s.place = from_rotator(turn, at, scale);
        all.push_back(std::move(s));
    }
    return all;
}

// The one wheel a vehicle has, at each of its places for one: sockets of its skeleton. Those on the left are turned
// round unless the socket is turned itself.
void Library::wheels(const Mesh& body, Making& m) {
    Mesh wheel;
    std::string why;
    if (body.wheel.empty() || !mesh(body.wheel, wheel, why)) return;
    std::vector<Place> placed;
    for (const Socket& s : sockets(body.skeleton)) {
        if (!begins(s.name, "wheel_") || !s.moved) continue;
        const Place place = within(!s.turned && s.name[6] == 'l' ? within(turned_round(), s.place) : s.place, body.of_bone(s.bone));
        const auto same = [&place](const Place& o) {  // some have two or three sockets for one wheel
            return std::fabs(o.m[3][0] - place.m[3][0]) + std::fabs(o.m[3][1] - place.m[3][1]) + std::fabs(o.m[3][2] - place.m[3][2]) < 2;
        };
        if (std::any_of(placed.begin(), placed.end(), same)) continue;
        placed.push_back(place);
        m.add(*this, wheel, place);
    }
}

// How a material looks. False: it is not seen in the game.
bool Library::dress(const std::string& path, const std::string& slot, Making& m, Part& out) {
    const std::shared_ptr<const Material> mat = material(path);
    if (!mat) return true;  // plain
    const std::string own = lower(mat->own);
    if (own == "mi_transparentcar" || begins(own, "mi_vehicle_glass_shatter") || mat->root == "M_TransparentBlock") return false;
    if (mat->blend == "BLEND_Additive" || begins(mat->blend, "BLEND_Modulate")) return false;  // shafts of light and the like
    out.blended = mat->blend == "BLEND_Translucent" || mat->blend == "BLEND_AlphaComposite";
    out.cut = mat->blend == "BLEND_Masked" ? mat->clip : 0;
    out.bright = mat->shading == "MSM_Unlit";
    if (const auto t = mat->vectors.find("ColorMult"); t != mat->vectors.end()) std::copy(t->second.begin(), t->second.end(), out.tint);
    if (m.out.vehicle) {
        out.paint = paint_of(own);
        if (!out.paint) out.paint = paint_of(lower(slot));
        if (out.paint) std::fill(out.tint, out.tint + 3, 1.0f);  // what is there only marks which colour goes here
    }
    const auto put = [&](const char* name) {
        const std::string of = mat->texture(name);
        if (!begins(of, "/Game/")) return -1;  // none, or one of the engine's plain ones
        const auto it = m.known.find(of);
        if (it != m.known.end()) return it->second;
        const std::shared_ptr<const Texture> t = texture(of, m.most);
        const int at = t ? static_cast<int>(m.out.textures.size()) : -1;
        if (t) m.out.textures.push_back(t);
        m.known.emplace(of, at);
        return at;
    };
    out.base = put("BaseColor");
    out.bumps = put("Normal");
    if (out.bumps >= 0 && m.out.textures[static_cast<size_t>(out.bumps)]->image.format != txd::Format::BC5) out.bumps = -1;
    out.packed = put("PackedTexture");

    // Where there is a packed texture these are factors of it; without one they are the values themselves.
    const bool packed = out.packed >= 0;
    out.metal = mat->scalar("MetallicMult", mat->scalar("Metallic", packed ? 1.0f : 0.0f));
    out.rough = mat->scalar("RoughnessMult", 1) * mat->scalar("Roughness", packed ? 1.0f : 0.7f);
    if (mat->root == "M_Character_VGD" || mat->root == "M_Character_Hair_VGD" || mat->root == "M_Character_TripleBlend")
        out.metal = 0;  // of skin and hair the red is something else
    if (mat->root == "M_Vehicle_Paint") out.coat = true, out.metal = 0, out.rough = 0.45f, out.tint[3] = 1;
    if (mat->root == "M_Mirror") out.metal = 1, out.rough = 0.05f;
    if (mat->root == "M_Glass") {
        out.tint[3] = std::min(1.0f, out.tint[3] * mat->scalar("OpacityMult", 1) + mat->scalar("ExtraOpacity", 0));
        out.metal = 0, out.rough = 0.1f;
        for (int i = 0; m.out.vehicle && i < 3; ++i) out.tint[i] *= 0.35f;  // the dark panes the cars have in the game
    }
    return true;
}

void Library::Making::add(Library& from, const Mesh& mesh, const Place& in_model) {
    const Place at = within(in_model, stands);
    std::vector<char> stays(mesh.bones.size(), 1);
    for (size_t i = 0; !out.ped && i < stays.size(); ++i)
        stays[i] = out.vehicle ? shown(mesh.bones[i].name, car ? car->extras : 0) : !ends(mesh.bones[i].name, "_dam");
    constexpr uint32_t kNone = ~0u;
    std::vector<uint32_t> moved(mesh.vertices.size(), kNone);
    for (const Mesh::Section& s : mesh.sections) {
        std::vector<uint32_t> own;
        const uint64_t end = std::min<uint64_t>(uint64_t{s.first} + s.count, mesh.indices.size());
        for (uint64_t i = s.first; i + 2 < end; i += 3) {
            const uint32_t* t = &mesh.indices[static_cast<size_t>(i)];
            if (mesh.hangs.empty() || stays[mesh.hangs[t[0]]]) own.insert(own.end(), t, t + 3);
        }
        if (own.empty()) continue;
        Part part;
        const size_t m = static_cast<size_t>(s.material);
        if (m < mesh.materials.size() && !from.dress(mesh.materials[m].first, mesh.materials[m].second, *this, part)) continue;
        part.first = static_cast<uint32_t>(out.indices.size());
        part.count = static_cast<uint32_t>(own.size());
        for (const uint32_t i : own) {
            if (moved[i] == kNone) {
                moved[i] = static_cast<uint32_t>(out.vertices.size());
                Vertex v = mesh.vertices[i];
                float place[3], normal[3];
                at.apply(v.pos, place);
                at.turn(v.normal, normal);
                const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
                for (int a = 0; a < 3; ++a) {
                    const float side = a == 1 ? -1.0f : 1.0f;  // Unreal's y is the other way round
                    v.pos[a] = side * place[a] / 100;
                    v.normal[a] = length > 0 ? side * normal[a] / length : (a == 2 ? 1.0f : 0.0f);
                }
                out.vertices.push_back(v);
            }
            out.indices.push_back(moved[i]);
        }
        out.parts.push_back(part);
    }
}

bool Library::cover(const std::string& path, int most, Model& m, Part& part) {
    Making making{m, most, {}, nullptr, {}};
    for (size_t i = 0; i < m.textures.size(); ++i)
        if (!m.textures[i]->path.empty()) making.known.emplace(m.textures[i]->path, static_cast<int>(i));
    Part made;
    if (!dress(path, {}, making, made) || made.base < 0) return false;
    made.first = part.first;
    made.count = part.count;
    part = made;
    return true;
}

bool Library::load(int id, int most, Model& out, std::string& why) {
    out = Model{};
    out.id = id;
    out.ped = id <= kLastPed;
    bounds(id, out.bounds);
    why.clear();
    Making m{out, most, {}, nullptr, {}};
    Mesh one;
    if (id == 0 || skinlist::like(id) == 0) {  // CJ, in what SA-MP gives him
        out.name = "player";
        m.stands = yaw(-90);
        for (const char* part : {"SK_cs_head", "SK_cs_hands", "SK_vest", "SK_jeans", "SK_sneaker"}) {
            one = {};
            if (!mesh(std::string(kPlayer) + part, one, why)) return false;
            m.add(*this, one, Place{});
        }
    } else {
        const Entry* e = entry(id);
        if (!e) {
            why = "this game has no mesh of it";
            return false;
        }
        out.name = e->name;
        const auto car = cars_.find(id);
        if (car != cars_.end()) {
            out.vehicle = true;
            out.colour1 = car->second.colour1;
            out.colour2 = car->second.colour2;
            m.car = &car->second;
        }
        if (e->mesh.empty()) {
            if (!blueprint(e->blueprint, m, why)) return false;
        } else {
            if (!mesh(e->mesh, one, why)) return false;
            if (e->mesh.find("/Characters/") != std::string::npos && !one.bones.empty()) m.stands = yaw(-90);
            // A bumper or a spoiler stands here where a car wears it. SA has it by the place it is fixed at.
            m.add(*this, one, out.ped || out.vehicle || one.bones.empty() ? Place{} : back(one.of_bone(lower(e->name))));
            if (out.vehicle) wheels(one, m);
            else clothe(one, m);
        }
    }
    if (out.indices.empty()) {
        why = "nothing of it is to be seen";
        return false;
    }
    surround(out);
    if (id == kCylinder) {  // here it is of dark iron: white light that fades upwards, as SA has it
        out.lit = false;
        out.textures.clear();
        for (Part& p : out.parts) {
            const uint32_t first = p.first, count = p.count;
            p = Part{};
            p.first = first;
            p.count = count;
            p.blended = true;
        }
        for (Vertex& v : out.vertices) v.colour = 0x00FFFFFF | static_cast<uint32_t>(230 - 200 * std::clamp(v.pos[2], 0.0f, 1.0f)) << 24;
    }
    return true;
}

Stand stand(const Shape& s, float zoom, const float turn[9]) {
    zoom = std::max(zoom, 0.01f);
    if (s.ped) return {0, 0.05f, 2.25f * zoom};
    const float* b = s.bounds;
    if (b[3] > 0) return s.vehicle ? Stand{0, 0, (1 + 2 * b[3]) * zoom} : Stand{-b[0], -b[2], (0.1f + 2.25f * b[3]) * zoom};
    // Without a collision SA-MP would show it from the inside: here all of it is to be seen.
    const float* c = s.centre;
    return {-(turn[0] * c[0] + turn[1] * c[1] + turn[2] * c[2]), -(turn[6] * c[0] + turn[7] * c[1] + turn[8] * c[2]), (0.1f + 2.25f * s.radius) * zoom};
}

void surround(Model& m) {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (const Vertex& v : m.vertices)
        for (int i = 0; i < 3; ++i) lo[i] = std::min(lo[i], v.pos[i]), hi[i] = std::max(hi[i], v.pos[i]);
    for (int i = 0; i < 3; ++i) m.centre[i] = (lo[i] + hi[i]) * 0.5f;
    float farthest = 0;
    for (const Vertex& v : m.vertices) {
        const float x = v.pos[0] - m.centre[0], y = v.pos[1] - m.centre[1], z = v.pos[2] - m.centre[2];
        farthest = std::max(farthest, x * x + y * y + z * z);
    }
    m.radius = std::sqrt(farthest);
}

}  // namespace sampde::umodel
