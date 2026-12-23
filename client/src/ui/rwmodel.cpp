#include "ui/rwmodel.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <unordered_map>

#include "log.h"
#include "skinlist.h"

namespace sampde::rwmodel {
namespace {

constexpr uint32_t kStruct = 0x01, kString = 0x02, kExtension = 0x03, kTexture = 0x06, kMaterial = 0x07,
                   kMaterialList = 0x08, kFrameList = 0x0e, kGeometry = 0x0f, kClump = 0x10, kAtomic = 0x14,
                   kGeometryList = 0x1a, kBinMesh = 0x50e, kFrameName = 0x253f2fe,
                   kSkin = 0x116, kHAnim = 0x11e, kAnimation = 0x1b, kSlides = 0x2b, kSlideOf = 0x135;
constexpr uint32_t kSlideByParts = 0x1c1;  // the kind of animation whose keys hold a turn, a scale, a skew and a move
// RpGeometry flags.
constexpr uint32_t kTextured = 0x04, kPrelit = 0x08, kLight = 0x20, kModulate = 0x40, kTextured2 = 0x80, kNative = 0x01000000;

// samp.dll 0.3.7-R1 at 0x10101a08: 256 RGBA entries; here 0xRRGGBB.
const uint32_t kPalette[256] = {
    0x000000, 0xF5F5F5, 0x2A77A1, 0x840410, 0x263739, 0x86446E, 0xD78E10, 0x4C75B7,
    0xBDBEC6, 0x5E7072, 0x46597A, 0x656A79, 0x5D7E8D, 0x58595A, 0xD6DAD6, 0x9CA1A3,
    0x335F3F, 0x730E1A, 0x7B0A2A, 0x9F9D94, 0x3B4E78, 0x732E3E, 0x691E3B, 0x96918C,
    0x515459, 0x3F3E45, 0xA5A9A7, 0x635C5A, 0x3D4A68, 0x979592, 0x421F21, 0x5F272B,
    0x8494AB, 0x767B7C, 0x646464, 0x5A5752, 0x252527, 0x2D3A35, 0x93A396, 0x6D7A88,
    0x221918, 0x6F675F, 0x7C1C2A, 0x5F0A15, 0x193826, 0x5D1B20, 0x9D9872, 0x7A7560,
    0x989586, 0xADB0B0, 0x848988, 0x304F45, 0x4D6268, 0x162248, 0x272F4B, 0x7D6256,
    0x9EA4AB, 0x9C8D71, 0x6D1822, 0x4E6881, 0x9C9C98, 0x917347, 0x661C26, 0x949D9F,
    0xA4A7A5, 0x8E8C46, 0x341A1E, 0x6A7A8C, 0xAAAD8E, 0xAB988F, 0x851F2E, 0x6F8297,
    0x585853, 0x9AA790, 0x601A23, 0x20202C, 0xA4A096, 0xAA9D84, 0x78222B, 0x0E316D,
    0x722A3F, 0x7B715E, 0x741D28, 0x1E2E32, 0x4D322F, 0x7C1B44, 0x2E5B20, 0x395A83,
    0x6D2837, 0xA7A28F, 0xAFB1B1, 0x364155, 0x6D6C6E, 0x0F6A89, 0x204B6B, 0x2B3E57,
    0x9B9F9D, 0x6C8495, 0x4D8495, 0xAE9B7F, 0x406C8F, 0x1F253B, 0xAB9276, 0x134573,
    0x96816C, 0x64686A, 0x105082, 0xA19983, 0x385694, 0x525661, 0x7F6956, 0x8C929A,
    0x596E87, 0x473532, 0x44624F, 0x730A27, 0x223457, 0x640D1B, 0xA3ADC6, 0x695853,
    0x9B8B80, 0x620B1C, 0x5B5D5E, 0x624428, 0x731827, 0x1B376D, 0xEC6AAE, 0x000000,
    0x177517, 0x210606, 0x125478, 0x452A0D, 0x571E1E, 0x010701, 0x25225A, 0x2C89AA,
    0x8A4DBD, 0x35963A, 0xB7B7B7, 0x464C8D, 0x84888C, 0x817867, 0x817A26, 0x6A506F,
    0x583E6F, 0x8CB972, 0x824F78, 0x6D276A, 0x1E1D13, 0x1E1306, 0x1F2518, 0x2C4531,
    0x1E4C99, 0x2E5F43, 0x1E9948, 0x1E9999, 0x999976, 0x7C8499, 0x992E1E, 0x2C1E08,
    0x142407, 0x993E4D, 0x1E4C99, 0x198181, 0x1A292A, 0x16616F, 0x1B6687, 0x6C3F99,
    0x481A0E, 0x7A7399, 0x746D99, 0x53387E, 0x222407, 0x3E190C, 0x46210E, 0x991E1E,
    0x8D4C8D, 0x805B80, 0x7B3E7E, 0x3C1737, 0x733517, 0x781818, 0x83341A, 0x8E2F1C,
    0x7E3E53, 0x7C6D7C, 0x020C02, 0x072407, 0x163012, 0x16301B, 0x642B4F, 0x368452,
    0x999590, 0x818D96, 0x99991E, 0x7F994C, 0x839292, 0x788222, 0x2B3C99, 0x3A3A0B,
    0x8A794E, 0x0E1F49, 0x15371C, 0x15273A, 0x375775, 0x060820, 0x071326, 0x20394B,
    0x2C5089, 0x15426C, 0x103250, 0x241663, 0x692015, 0x8C8D94, 0x516013, 0x090F02,
    0x8C573A, 0x52888E, 0x995C52, 0x99581E, 0x993A63, 0x998F4E, 0x99311E, 0x0D1842,
    0x521E1E, 0x42420D, 0x4C991E, 0x082A1D, 0x96821D, 0x197F19, 0x3B141F, 0x745217,
    0x893F8D, 0x7E1A6C, 0x0B370B, 0x27450D, 0x071F24, 0x784573, 0x8A653A, 0x732617,
    0x319490, 0x56941D, 0x59163D, 0x1B8A2F, 0x38160B, 0x041804, 0x355D8E, 0x2E3F5B,
    0x561A28, 0x4E0E27, 0x706C67, 0x3B3E42, 0x2E2D33, 0x7B7E7D, 0x4A4442, 0x28344E,
};

struct Chunk {
    uint32_t type = 0, size = 0, stamp = 0;
    size_t body = 0;
    size_t end() const { return body + size; }
};

bool chunk_at(const uint8_t* d, size_t end, size_t at, Chunk& c) {
    if (at > end || end - at < 12) return false;
    memcpy(&c.type, d + at, 4);
    memcpy(&c.size, d + at + 4, 4);
    memcpy(&c.stamp, d + at + 8, 4);
    c.body = at + 12;
    return c.size <= end - c.body;
}

// RenderWare's library version out of a chunk's stamp, e.g. 0x36003 for SA.
uint32_t rw_version(uint32_t stamp) {
    return (stamp & 0xffff0000) ? (((stamp >> 14) & 0x3ff00) + 0x30000) | ((stamp >> 16) & 0x3f) : stamp << 8;
}

// The clump of a file; some have a dictionary of moving textures before it.
bool find_clump(const uint8_t* d, size_t size, Chunk& clump) {
    for (size_t at = 0; chunk_at(d, size, at, clump); at = clump.end())
        if (clump.type == kClump) return true;
    return false;
}

struct Reader {
    const uint8_t* d;
    size_t at, end;
    bool ok = true;
    template <typename T>
    T get() {
        T v{};
        if (end - at < sizeof(T) || at > end) {
            ok = false;
            return v;
        }
        memcpy(&v, d + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    void skip(size_t n) {
        if (at > end || end - at < n) {
            ok = false;
            at = end;
        } else {
            at += n;
        }
    }
};

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string text_at(const uint8_t* d, size_t at, size_t room) {
    std::string s(reinterpret_cast<const char*>(d + at), room);
    s.resize(strnlen(s.c_str(), s.size()));
    return s;
}

std::string text_of(const uint8_t* d, const Chunk& c) { return text_at(d, c.body, c.size); }

// RwMatrix: right, up, at, position; a point goes to right * x + up * y + at * z + position.
struct Matrix {
    float r[3] = {1, 0, 0}, u[3] = {0, 1, 0}, a[3] = {0, 0, 1}, p[3] = {0, 0, 0};
};

void apply(const Matrix& m, const float v[3], float out[3]) {
    for (int i = 0; i < 3; ++i) out[i] = m.r[i] * v[0] + m.u[i] * v[1] + m.a[i] * v[2] + m.p[i];
}

Matrix compose(const Matrix& parent, const Matrix& local) {
    Matrix m;
    const auto turn = [&](const float v[3], float out[3]) {
        for (int i = 0; i < 3; ++i) out[i] = parent.r[i] * v[0] + parent.u[i] * v[1] + parent.a[i] * v[2];
    };
    turn(local.r, m.r);
    turn(local.u, m.u);
    turn(local.a, m.a);
    apply(parent, local.p, m.p);
    return m;
}

struct Frame {
    Matrix local, world;
    int parent = -1;
    bool done = false;
    std::string name;  // lower case
    int bone = -1;     // its HAnim id
    std::vector<int> hierarchy;  // the root of a skeleton: the ids of its bones in the skin's order
};

struct Material {
    uint32_t colour = 0xFFFFFFFF;  // 0xAABBGGRR
    std::string texture;           // lower case, empty: none
    std::string slide;             // the animation of its texture coordinates, empty: none
};

struct Geometry {
    uint32_t flags = 0;
    uint32_t vertices = 0;
    std::vector<float> positions, uvs;
    std::vector<uint32_t> prelit;
    std::vector<uint32_t> triangles;  // v0 v1 v2 material
    std::vector<Material> materials;
    std::vector<Matrix> binds;  // a skin's: its bones' inverse bind matrices
};

struct Atomic {
    int frame = -1, geometry = -1;
};

bool read_texture(const uint8_t* d, const Chunk& texture, std::string& name) {
    Chunk c;
    int strings = 0;
    for (size_t at = texture.body; chunk_at(d, texture.end(), at, c); at = c.end()) {
        if (c.type == kString && strings++ == 0) name = lower(text_of(d, c));
    }
    return true;
}

bool read_material(const uint8_t* d, const Chunk& material, Material& out) {
    Chunk s;
    if (!chunk_at(d, material.end(), material.body, s) || s.type != kStruct) return false;
    Reader r{d, s.body, s.end()};
    r.get<int32_t>();  // flags
    const uint8_t rgba[4] = {r.get<uint8_t>(), r.get<uint8_t>(), r.get<uint8_t>(), r.get<uint8_t>()};
    out.colour = rgba[0] | rgba[1] << 8 | rgba[2] << 16 | static_cast<uint32_t>(rgba[3]) << 24;
    r.get<int32_t>();
    const int32_t textured = r.get<int32_t>();
    if (!r.ok) return false;
    Chunk c, e, n;
    bool found = false;
    for (size_t at = s.end(); chunk_at(d, material.end(), at, c); at = c.end()) {
        if (c.type == kTexture && textured && !found) {
            read_texture(d, c, out.texture);
            found = true;
        }
        if (c.type != kExtension) continue;
        for (size_t x = c.body; chunk_at(d, c.end(), x, e); x = e.end()) {
            if (e.type != kSlideOf || !chunk_at(d, e.end(), e.body, n) || n.type != kStruct) continue;
            Reader names{d, n.body, n.end()};
            if (!(names.get<uint32_t>() & 1) || !names.ok) continue;  // bit 0: the first set of coordinates has one
            out.slide = text_at(d, names.at, std::min<size_t>(32, names.end - names.at));
        }
    }
    return true;
}

// The animations a .dff begins with, by their names.
std::map<std::string, std::shared_ptr<const Slide>> read_slides(const uint8_t* d, size_t size) {
    std::map<std::string, std::shared_ptr<const Slide>> out;
    Chunk list, c;
    for (size_t at = 0; chunk_at(d, size, at, list) && list.type != kClump; at = list.end()) {
        if (list.type != kSlides) continue;
        for (size_t x = list.body; chunk_at(d, list.end(), x, c); x = c.end()) {
            if (c.type != kAnimation) continue;
            Reader r{d, c.body, c.end()};
            r.get<uint32_t>();  // version
            const uint32_t kind = r.get<uint32_t>(), count = r.get<uint32_t>();
            r.get<uint32_t>();  // flags
            auto slide = std::make_shared<Slide>();
            slide->length = r.get<float>();
            r.get<uint32_t>();
            if (!r.ok || r.end - r.at < 64) continue;
            const std::string name = text_at(d, r.at, 32);
            r.skip(64);  // the name, and which key goes to which set of coordinates
            if (kind != kSlideByParts || count < 2 || count > 4096 || !(slide->length > 0)) continue;
            for (uint32_t i = 0; i < count && r.ok; ++i) {
                Slide::Key k;
                k.time = r.get<float>();
                r.get<float>();  // a turn: none of the games' models has one, nor a skew
                k.scale[0] = r.get<float>();
                k.scale[1] = r.get<float>();
                r.get<float>();
                k.move[0] = r.get<float>();
                k.move[1] = r.get<float>();
                r.get<int32_t>();  // the key before
                slide->keys.push_back(k);
            }
            if (!r.ok) continue;
            std::stable_sort(slide->keys.begin(), slide->keys.end(),
                             [](const Slide::Key& a, const Slide::Key& b) { return a.time < b.time; });
            out.emplace(name, std::move(slide));
        }
    }
    return out;
}

bool read_materials(const uint8_t* d, const Chunk& list, std::vector<Material>& out) {
    Chunk s;
    if (!chunk_at(d, list.end(), list.body, s) || s.type != kStruct) return false;
    Reader r{d, s.body, s.end()};
    const int32_t count = r.get<int32_t>();
    if (!r.ok || count < 0 || count > 4096) return false;
    std::vector<int32_t> index(static_cast<size_t>(count));
    for (int32_t& i : index) i = r.get<int32_t>();
    if (!r.ok) return false;
    std::vector<Material> own;
    Chunk c;
    for (size_t at = s.end(); chunk_at(d, list.end(), at, c); at = c.end()) {
        if (c.type != kMaterial) continue;
        Material m;
        if (!read_material(d, c, m)) return false;
        own.push_back(m);
    }
    size_t next = 0;
    for (const int32_t i : index) {
        if (i < 0) {
            if (next >= own.size()) return false;
            out.push_back(own[next++]);
        } else {
            if (static_cast<size_t>(i) >= out.size()) return false;
            out.push_back(out[static_cast<size_t>(i)]);
        }
    }
    return true;
}

// The triangles out of the bin mesh, which is what the game draws. The geometry's own list has the same ones, but in
// a third of SA-MP's models all of them with the first material.
void read_bin_mesh(const uint8_t* d, const Chunk& c, Geometry& g) {
    std::vector<uint32_t> triangles;
    Reader r{d, c.body, c.end()};
    const uint32_t strip = r.get<uint32_t>(), meshes = r.get<uint32_t>();
    r.get<uint32_t>();
    for (uint32_t m = 0; m < meshes && r.ok; ++m) {
        const uint32_t n = r.get<uint32_t>(), material = r.get<uint32_t>();
        if (!r.ok || n > (c.size / 4)) return;
        std::vector<uint32_t> idx(n);
        for (uint32_t& i : idx) {
            i = r.get<uint32_t>();
            if (i >= g.vertices) return;
        }
        if (!r.ok) return;
        if (strip & 1) {
            for (uint32_t k = 2; k < n; ++k) {
                const uint32_t a = idx[k - 2], b = idx[k - 1], e = idx[k];
                if (a == b || b == e || a == e) continue;
                if (k & 1) triangles.insert(triangles.end(), {b, a, e, material});
                else triangles.insert(triangles.end(), {a, b, e, material});
            }
        } else {
            for (uint32_t k = 2; k < n; k += 3) triangles.insert(triangles.end(), {idx[k - 2], idx[k - 1], idx[k], material});
        }
    }
    if (r.ok && !triangles.empty()) g.triangles = std::move(triangles);
}

// A skin: bone count, bones used, weights a vertex, the bones used, 4 bone indices and 4 weights a vertex, then a
// matrix a bone (in old files each after a 0xDEADDEAD).
void read_skin(const uint8_t* d, const Chunk& c, Geometry& g) {
    Reader r{d, c.body, c.end()};
    const uint8_t bones = r.get<uint8_t>(), used = r.get<uint8_t>();
    r.skip(2);
    r.skip(used);
    r.skip(static_cast<size_t>(g.vertices) * 20);
    std::vector<Matrix> binds;
    for (int b = 0; b < bones; ++b) {
        if (!used) r.skip(4);
        float m[16];
        for (float& f : m) f = r.get<float>();
        if (!r.ok) return;
        Matrix x;
        memcpy(x.r, m, 12);
        memcpy(x.u, m + 4, 12);
        memcpy(x.a, m + 8, 12);
        memcpy(x.p, m + 12, 12);
        binds.push_back(x);
    }
    g.binds = std::move(binds);
}

bool read_geometry(const uint8_t* d, const Chunk& geometry, Geometry& g) {
    Chunk s;
    if (!chunk_at(d, geometry.end(), geometry.body, s) || s.type != kStruct) return false;
    Reader r{d, s.body, s.end()};
    g.flags = r.get<uint32_t>();
    const int32_t triangles = r.get<int32_t>(), vertices = r.get<int32_t>(), morphs = r.get<int32_t>();
    if (!r.ok || triangles < 0 || vertices < 0 || vertices > 0x100000 || triangles > 0x200000 || morphs < 1) return false;
    if (rw_version(s.stamp) < 0x34000) r.skip(12);
    if (g.flags & kNative) return false;
    g.vertices = static_cast<uint32_t>(vertices);
    if (g.flags & kPrelit) {
        g.prelit.resize(g.vertices);
        for (uint32_t& c : g.prelit) c = r.get<uint32_t>();  // R G B A bytes: 0xAABBGGRR
    }
    uint32_t sets = (g.flags >> 16) & 0xff;
    if (!sets) sets = (g.flags & kTextured2) ? 2 : (g.flags & kTextured) ? 1 : 0;
    if (sets) {
        g.uvs.resize(static_cast<size_t>(g.vertices) * 2);
        for (float& f : g.uvs) f = r.get<float>();
        r.skip(static_cast<size_t>(sets - 1) * g.vertices * 8);
    }
    g.triangles.reserve(static_cast<size_t>(triangles) * 4);
    for (int32_t i = 0; i < triangles; ++i) {
        const uint16_t v1 = r.get<uint16_t>(), v0 = r.get<uint16_t>(), material = r.get<uint16_t>(), v2 = r.get<uint16_t>();
        g.triangles.insert(g.triangles.end(), {v0, v1, v2, material});
    }
    r.skip(16);  // the first morph target's sphere
    const int32_t has_positions = r.get<int32_t>(), has_normals = r.get<int32_t>();
    if (!r.ok || !has_positions) return false;
    g.positions.resize(static_cast<size_t>(g.vertices) * 3);
    for (float& f : g.positions) f = r.get<float>();
    (void)has_normals;
    if (!r.ok) return false;
    Chunk c;
    for (size_t at = s.end(); chunk_at(d, geometry.end(), at, c); at = c.end()) {
        if (c.type == kMaterialList && !read_materials(d, c, g.materials)) return false;
        if (c.type == kExtension) {
            Chunk e;
            for (size_t x = c.body; chunk_at(d, c.end(), x, e); x = e.end()) {
                if (e.type == kBinMesh) read_bin_mesh(d, e, g);
                if (e.type == kSkin) read_skin(d, e, g);
            }
        }
    }
    for (size_t i = 0; i < g.triangles.size(); i += 4) {
        if (g.triangles[i] >= g.vertices || g.triangles[i + 1] >= g.vertices || g.triangles[i + 2] >= g.vertices) return false;
    }
    return true;
}

const Matrix& world_of(std::vector<Frame>& frames, int i, int depth = 0) {
    Frame& f = frames[static_cast<size_t>(i)];
    if (f.done) return f.world;
    f.done = true;  // a loop in the file ends here
    f.world = f.local;
    if (f.parent >= 0 && f.parent < static_cast<int>(frames.size()) && f.parent != i && depth < 64)
        f.world = compose(world_of(frames, f.parent, depth + 1), f.local);
    return f.world;
}

bool ends_with(const std::string& s, const char* tail) {
    const size_t n = strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

// SA's colour keys of a vehicle's materials.
uint8_t paint_of(uint32_t colour) {
    switch (colour & 0xFFFFFF) {
    case 0x00FF3C: return 1;  // 60, 255, 0
    case 0xAF00FF: return 2;  // 255, 0, 175
    case 0xFFFF00: return 3;  // 0, 255, 255
    case 0xFF00FF: return 4;  // 255, 0, 255
    default: return 0;
    }
}

bool light_key(uint32_t colour) {
    switch (colour & 0xFFFFFF) {
    case 0x00AFFF:  // 255, 175, 0: front lights
    case 0xC8FF00:  // 0, 255, 200
    case 0x00FFB9:  // 185, 255, 0: rear lights
    case 0x003CFF:  // 255, 60, 0
        return true;
    default:
        return false;
    }
}

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(' ');
    const size_t b = s.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

void normalise(float v[3]) {
    const float n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (n > 1e-6f)
        for (int i = 0; i < 3; ++i) v[i] /= n;
}

// A ped's skin lies in the file the way its skeleton was bound (SA's: up along +Y, facing +Z); the game stands it
// up with its animations. The turn that puts its head up (+Z) and its face to +Y, as the game shows a ped, out of
// where its head, thighs and feet are. False: not a ped's skeleton.
bool upright(std::vector<Frame>& frames, Matrix& out) {
    int head = -1, lthigh = -1, rthigh = -1, lfoot = -1, rfoot = -1;
    for (size_t i = 0; i < frames.size(); ++i) {
        const std::string n = trimmed(frames[i].name);
        int* slot = n == "head" ? &head : n == "l thigh" ? &lthigh : n == "r thigh" ? &rthigh : n == "l foot" ? &lfoot
                  : n == "r foot" ? &rfoot : nullptr;
        if (slot && *slot < 0) *slot = static_cast<int>(i);
    }
    if (head < 0 || lthigh < 0 || rthigh < 0 || lfoot < 0 || rfoot < 0) return false;
    const float* h = world_of(frames, head).p;
    const float* lt = world_of(frames, lthigh).p;
    const float* rt = world_of(frames, rthigh).p;
    const float* lf = world_of(frames, lfoot).p;
    const float* rf = world_of(frames, rfoot).p;
    float up[3], left[3], front[3];
    for (int i = 0; i < 3; ++i) {
        up[i] = h[i] - (lf[i] + rf[i]) * 0.5f;
        left[i] = lt[i] - rt[i];
    }
    normalise(up);
    const float along = left[0] * up[0] + left[1] * up[1] + left[2] * up[2];
    for (int i = 0; i < 3; ++i) left[i] -= up[i] * along;
    normalise(left);
    front[0] = left[1] * up[2] - left[2] * up[1];  // left x up
    front[1] = left[2] * up[0] - left[0] * up[2];
    front[2] = left[0] * up[1] - left[1] * up[0];
    if (std::fabs(up[0]) + std::fabs(up[1]) + std::fabs(up[2]) < 0.5f || std::fabs(front[0]) + std::fabs(front[1]) + std::fabs(front[2]) < 0.5f)
        return false;
    // A point goes to (its part along the right, along the front, along up); the right is -left.
    out = Matrix{};
    for (int i = 0; i < 3; ++i) {
        const float right = -left[i];
        float* column = i == 0 ? out.r : i == 1 ? out.u : out.a;
        column[0] = right;
        column[1] = front[i];
        column[2] = up[i];
    }
    return true;
}

bool same_turn(const Matrix& a, const Matrix& b) {
    float d = 0;
    for (int i = 0; i < 3; ++i) d += std::fabs(a.r[i] - b.r[i]) + std::fabs(a.u[i] - b.u[i]) + std::fabs(a.a[i] - b.a[i]);
    return d < 0.3f;
}

// Where a skin's vertices are, as RenderWare skins it: a bone's place times its inverse bind matrix. With the
// bones where the file puts them that is one matrix for all of them; a file now and then has a bone that is not,
// so the one most bones agree on. None: not a skin, or no skeleton for it.
std::optional<Matrix> skin_space(std::vector<Frame>& frames, const Geometry& g) {
    if (g.binds.empty()) return std::nullopt;
    const Frame* root = nullptr;
    for (const Frame& f : frames)
        if (!f.hierarchy.empty()) root = &f;
    if (!root) return std::nullopt;
    std::vector<Matrix> spaces;
    for (size_t b = 0; b < g.binds.size() && b < root->hierarchy.size(); ++b) {
        for (size_t i = 0; i < frames.size(); ++i) {
            if (frames[i].bone != root->hierarchy[b]) continue;
            spaces.push_back(compose(world_of(frames, static_cast<int>(i)), g.binds[b]));
            break;
        }
    }
    size_t best = 0, most = 0;
    for (size_t i = 0; i < spaces.size(); ++i) {
        size_t agree = 0;
        for (const Matrix& other : spaces) agree += same_turn(spaces[i], other);
        if (agree > most) best = i, most = agree;
    }
    if (spaces.empty()) return std::nullopt;
    return spaces[best];
}

bool is_wheel_dummy(const std::string& name) {
    return name.size() == 14 && name.rfind("wheel_", 0) == 0 && ends_with(name, "_dummy");
}

}  // namespace

bool material_textures(const uint8_t* d, size_t size, std::vector<std::vector<std::string>>& out) {
    out.clear();
    Chunk clump, list, c;
    if (!find_clump(d, size, clump)) return false;
    for (size_t at = clump.body; chunk_at(d, clump.end(), at, list); at = list.end()) {
        if (list.type != kGeometryList) continue;
        for (size_t g = list.body; chunk_at(d, list.end(), g, c); g = c.end()) {
            if (c.type != kGeometry) continue;
            std::vector<std::string>& names = out.emplace_back();
            Chunk m;
            for (size_t x = c.body; chunk_at(d, c.end(), x, m); x = m.end()) {
                if (m.type != kMaterialList) continue;
                std::vector<Material> materials;
                if (read_materials(d, m, materials))
                    for (const Material& one : materials) names.push_back(one.texture);
                break;
            }
        }
        break;
    }
    return !out.empty();
}

Slide::Key Slide::at(double seconds) const {
    Key now;
    if (keys.empty()) return now;
    const float t = length > 0 ? static_cast<float>(std::fmod(std::max(seconds, 0.0), length)) : 0;
    size_t next = 0;
    while (next < keys.size() && keys[next].time <= t) ++next;
    const Key &a = keys[next ? next - 1 : 0], &b = keys[std::min(next, keys.size() - 1)];
    const float share = b.time > a.time ? std::clamp((t - a.time) / (b.time - a.time), 0.0f, 1.0f) : 0;
    now.time = t;
    for (int i = 0; i < 2; ++i) {
        now.scale[i] = a.scale[i] + (b.scale[i] - a.scale[i]) * share;
        now.move[i] = a.move[i] + (b.move[i] - a.move[i]) * share;
    }
    return now;
}

bool parse_clump(const uint8_t* d, size_t size, Shape shape, FindTexture find, void* context, Model& out,
                 std::string& why) {
    const bool vehicle = shape == Shape::vehicle, atomic = shape == Shape::atomic;
    Chunk clump;
    if (!find_clump(d, size, clump)) {
        why = "not a clump";
        return false;
    }
    std::vector<Frame> frames;
    std::vector<Geometry> geometries;
    std::vector<Atomic> atomics;
    Chunk c;
    for (size_t at = clump.body; chunk_at(d, clump.end(), at, c); at = c.end()) {
        if (c.type == kFrameList) {
            Chunk s;
            if (!chunk_at(d, c.end(), c.body, s) || s.type != kStruct) continue;
            Reader r{d, s.body, s.end()};
            const int32_t n = r.get<int32_t>();
            if (n < 0 || n > 1024) continue;
            frames.resize(static_cast<size_t>(n));
            for (Frame& f : frames) {
                float m[12];
                for (float& v : m) v = r.get<float>();
                memcpy(f.local.r, m, 12);
                memcpy(f.local.u, m + 3, 12);
                memcpy(f.local.a, m + 6, 12);
                memcpy(f.local.p, m + 9, 12);
                f.parent = r.get<int32_t>();
                r.get<int32_t>();
            }
            if (!r.ok) {
                why = "frames cut short";
                return false;
            }
            size_t i = 0;
            Chunk e;
            for (size_t x = s.end(); chunk_at(d, c.end(), x, e) && i < frames.size(); x = e.end()) {
                if (e.type != kExtension) continue;
                Chunk n2;
                for (size_t y = e.body; chunk_at(d, e.end(), y, n2); y = n2.end()) {
                    if (n2.type == kFrameName) frames[i].name = lower(text_of(d, n2));
                    if (n2.type != kHAnim) continue;
                    Reader h{d, n2.body, n2.end()};
                    h.get<int32_t>();
                    frames[i].bone = h.get<int32_t>();
                    const int32_t count = h.get<int32_t>();
                    if (count <= 0 || count > 256) continue;
                    h.skip(8);
                    for (int32_t b = 0; b < count && h.ok; ++b) {
                        frames[i].hierarchy.push_back(h.get<int32_t>());
                        h.skip(8);
                    }
                    if (!h.ok) frames[i].hierarchy.clear();
                }
                ++i;
            }
        } else if (c.type == kGeometryList) {
            Chunk g;
            for (size_t x = c.body; chunk_at(d, c.end(), x, g); x = g.end()) {
                if (g.type != kGeometry) continue;
                geometries.emplace_back();
                if (!read_geometry(d, g, geometries.back())) geometries.back() = Geometry{};  // left out, still counted
            }
        } else if (c.type == kAtomic) {
            Chunk s;
            if (!chunk_at(d, c.end(), c.body, s) || s.type != kStruct) continue;
            Reader r{d, s.body, s.end()};
            Atomic a;
            a.frame = r.get<int32_t>();
            a.geometry = r.get<int32_t>();
            if (r.ok) atomics.push_back(a);
        }
    }
    if (atomics.empty() || frames.empty()) {
        why = "no atomics";
        return false;
    }

    // What to draw: each atomic at its frame. A vehicle shows neither its damaged parts nor its far version nor
    // extras, and its one wheel goes to every wheel dummy (those on the left turned round).
    struct Placed {
        int geometry;
        Matrix matrix;
    };
    std::vector<Placed> placed;
    std::vector<int> wheel_dummies;
    for (size_t i = 0; i < frames.size(); ++i)
        if (vehicle && is_wheel_dummy(frames[i].name)) wheel_dummies.push_back(static_cast<int>(i));
    bool kept = false;  // an object's one atomic
    for (const Atomic& a : atomics) {
        if (a.frame < 0 || a.frame >= static_cast<int>(frames.size()) || a.geometry < 0 ||
            a.geometry >= static_cast<int>(geometries.size()) || geometries[a.geometry].positions.empty())
            continue;
        const Frame& f = frames[static_cast<size_t>(a.frame)];
        if (atomic) {
            // bar_barrier16: its _l0 and _dam atomics stand on frames turned 90 degrees and 1.8 m aside; the game
            // draws the first as it is and the second only when it is broken.
            if (kept || ends_with(trimmed(f.name), "_dam")) continue;
            kept = true;
            placed.push_back({a.geometry, Matrix{}});
            continue;
        }
        if (vehicle && (ends_with(f.name, "_dam") || ends_with(f.name, "_vlo") || f.name.rfind("extra", 0) == 0)) continue;
        const bool wheel = vehicle && !wheel_dummies.empty() && (f.name == "wheel" || is_wheel_dummy(f.name));
        if (!wheel) {
            placed.push_back({a.geometry, skin_space(frames, geometries[a.geometry]).value_or(world_of(frames, a.frame))});
            continue;
        }
        const Matrix local = f.name == "wheel" ? f.local : Matrix{};
        for (const int w : wheel_dummies) {
            Matrix at;
            memcpy(at.p, world_of(frames, w).p, sizeof(at.p));
            if (frames[static_cast<size_t>(w)].name[6] == 'l') {  // wheel_l?_dummy
                at.r[0] = -1;
                at.u[1] = -1;
            }
            placed.push_back({a.geometry, compose(at, local)});
        }
    }

    Matrix stand;
    if (shape == Shape::clump && upright(frames, stand))
        for (Placed& p : placed) p.matrix = compose(stand, p.matrix);

    const auto slides = read_slides(d, size);
    std::map<std::string, int> texture_index;
    for (const Placed& p : placed) {
        const Geometry& g = geometries[static_cast<size_t>(p.geometry)];
        const uint32_t base = static_cast<uint32_t>(out.vertices.size());
        bool prelit_alpha = false;
        for (uint32_t v = 0; v < g.vertices; ++v) {
            Vertex x{};
            apply(p.matrix, &g.positions[static_cast<size_t>(v) * 3], x.pos);
            if (!g.uvs.empty()) {
                x.uv[0] = g.uvs[static_cast<size_t>(v) * 2];
                x.uv[1] = g.uvs[static_cast<size_t>(v) * 2 + 1];
            }
            x.colour = g.prelit.empty() ? 0xFFFFFFFF : g.prelit[v];
            prelit_alpha |= (x.colour >> 24) != 0xFF;
            out.vertices.push_back(x);
        }
        for (size_t m = 0; m < std::max<size_t>(g.materials.size(), 1); ++m) {
            Part part;
            part.first = static_cast<uint32_t>(out.indices.size());
            for (size_t t = 0; t < g.triangles.size(); t += 4) {
                if (g.triangles[t + 3] != m && !(g.materials.empty() && m == 0)) continue;
                out.indices.insert(out.indices.end(), {base + g.triangles[t], base + g.triangles[t + 1], base + g.triangles[t + 2]});
            }
            part.count = static_cast<uint32_t>(out.indices.size()) - part.first;
            if (!part.count) continue;
            const Material mat = m < g.materials.size() ? g.materials[m] : Material{};
            part.material = static_cast<int>(m);
            part.texture_name = mat.texture;
            part.colour = mat.colour;
            if (const auto s = slides.find(mat.slide); s != slides.end()) part.slide = s->second;
            part.lit = (g.flags & kLight) != 0;
            if (vehicle) {
                part.paint = paint_of(mat.colour);
                if (light_key(mat.colour)) part.colour |= 0x00FFFFFF;
            } else if (!(g.flags & kModulate)) {
                part.colour = 0xFFFFFFFF;  // RenderWare leaves the material's colour out then
            }
            const txd::Image* image = mat.texture.empty() ? nullptr : find(context, mat.texture);
            if (image) {
                auto it = texture_index.find(mat.texture);
                if (it == texture_index.end()) {
                    it = texture_index.emplace(mat.texture, static_cast<int>(out.textures.size())).first;
                    out.textures.push_back(*image);
                }
                part.texture = it->second;
            }
            part.translucent = (part.colour >> 24) != 0xFF || prelit_alpha ||
                               (image && image->alpha && image->format != txd::Format::BC1);
            out.parts.push_back(part);
        }
    }
    if (out.indices.empty()) {
        why = "nothing to draw";
        return false;
    }
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (const Vertex& v : out.vertices) {
        for (int i = 0; i < 3; ++i) {
            lo[i] = std::min(lo[i], v.pos[i]);
            hi[i] = std::max(hi[i], v.pos[i]);
        }
    }
    for (int i = 0; i < 3; ++i) out.centre[i] = (lo[i] + hi[i]) * 0.5f;
    float r2 = 0;
    for (const Vertex& v : out.vertices) {
        const float dx = v.pos[0] - out.centre[0], dy = v.pos[1] - out.centre[1], dz = v.pos[2] - out.centre[2];
        r2 = std::max(r2, dx * dx + dy * dy + dz * dz);
    }
    out.radius = std::sqrt(r2);
    out.vehicle = vehicle;
    return true;
}

uint32_t vehicle_colour(int index) {
    const uint32_t v = kPalette[static_cast<uint32_t>(index) & 0xFF];
    return 0xFF000000 | (v & 0xFF) << 16 | (v & 0xFF00) | (v >> 16 & 0xFF);
}

std::unordered_map<std::string, std::pair<int, int>> first_colours(const std::vector<uint8_t>& carcols) {
    std::unordered_map<std::string, std::pair<int, int>> colours;
    std::string text(carcols.begin(), carcols.end()), section;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        for (char& ch : line)
            if (ch == ',' || ch == '\t' || ch == '\r') ch = ' ';
        char name[64] = {};
        int c1 = -1, c2 = -1;
        const int n = sscanf_s(line.c_str(), "%63s %d %d", name, static_cast<unsigned>(sizeof(name)), &c1, &c2);
        if (n == 1) {
            section = lower(name);
            continue;
        }
        if ((section == "car" || section == "car4") && n == 3) colours.emplace(lower(name), std::make_pair(c1, c2));
    }
    return colours;
}

// --- the library ---------------------------------------------------------------------------------------------

struct Library::Impl {
    struct Entry {
        size_t archive = 0;
        uint32_t offset = 0, size = 0;  // in 2048-byte sectors
    };
    struct Def {
        std::string dff, txd;  // lower case
        bool vehicle = false;
        bool atomic = false;  // objs / tobj: CAtomicModelInfo
        float distance = 0;
        uint32_t flags = 0;
    };
    std::wstring folder, with_samp;  // the original's, and the one that has SA-MP's "SAMP" in it
    std::vector<HANDLE> archives;
    std::unordered_map<std::string, Entry> files;  // "name.dff", "name.txd"
    std::unordered_map<int, Def> defs;
    std::unordered_map<std::string, std::string> parents;  // texture dictionary: the one it falls back on
    std::unordered_map<std::string, std::pair<int, int>> colours;  // a vehicle's first colours
    std::map<std::string, std::vector<txd::Image>> dictionaries;  // read ones
    std::vector<const std::vector<txd::Image>*> chain;            // of the model being read
    std::vector<std::string> chained;                             // the names of those
    size_t samps = static_cast<size_t>(-1);                       // SAMP.img among the archives
    std::unordered_map<std::string, std::vector<uint8_t>> collisions;  // of SA-MP's models, by name
    struct Shape {  // where the collision of one of the original's own models is
        std::string file;
        uint32_t offset = 0, size = 0;  // in that .col file, in bytes
    };
    std::once_flag shapes_listed;
    std::unordered_map<std::string, Shape> shapes;  // by name, lower case: the first of a name counts

    // Every .col file of the original's archives (not SA-MP's): which entry is in which, once, when first asked.
    void list_shapes() {
        for (const auto& [name, entry] : files) {
            if (entry.archive == samps || name.size() < 5 || name.compare(name.size() - 4, 4, ".col") != 0) continue;
            const std::vector<uint8_t> data = read_entry(name);
            for (size_t at = 0; at + 0x20 <= data.size() && memcmp(&data[at], "COL", 3) == 0;) {
                uint32_t length = 0;
                memcpy(&length, &data[at + 4], 4);
                if (length > data.size() - at - 8) break;
                if (data[at + 3] == '2' || data[at + 3] == '3') {
                    std::string model(reinterpret_cast<const char*>(&data[at + 8]), 22);
                    model.resize(strnlen(model.c_str(), 22));
                    shapes.emplace(lower(model), Shape{name, static_cast<uint32_t>(at), length + 8});
                }
                at += size_t{length} + 8;
            }
        }
    }

    ~Impl() {
        for (HANDLE h : archives) CloseHandle(h);
    }

    std::wstring place_of(const std::wstring& path) const {
        const std::wstring& in = path.compare(0, 5, L"SAMP\\") == 0 ? with_samp : folder;
        return in.empty() ? in : in + L"\\" + path;
    }

    std::vector<uint8_t> read_file(const std::wstring& path, size_t most = 64u << 20) {
        std::vector<uint8_t> data;
        const HANDLE f = CreateFileW(place_of(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) return data;
        LARGE_INTEGER size = {};
        if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && static_cast<uint64_t>(size.QuadPart) <= most) {
            data.resize(static_cast<size_t>(size.QuadPart));
            DWORD got = 0;
            if (!ReadFile(f, data.data(), static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()) data.clear();
        }
        CloseHandle(f);
        return data;
    }

    void add_archive(const wchar_t* path) {
        const HANDLE f = CreateFileW(place_of(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_RANDOM_ACCESS, nullptr);
        if (f == INVALID_HANDLE_VALUE) return;
        uint32_t head[2] = {};
        DWORD got = 0;
        if (!ReadFile(f, head, sizeof(head), &got, nullptr) || got != sizeof(head) || head[0] != 0x32524556 || head[1] > 200000) {
            CloseHandle(f);  // only the "VER2" archives of SA
            return;
        }
        std::vector<uint8_t> dir(static_cast<size_t>(head[1]) * 32);
        if (!ReadFile(f, dir.data(), static_cast<DWORD>(dir.size()), &got, nullptr) || got != dir.size()) {
            CloseHandle(f);
            return;
        }
        const size_t index = archives.size();
        archives.push_back(f);
        for (size_t i = 0; i < head[1]; ++i) {
            const uint8_t* e = &dir[i * 32];
            Entry entry;
            entry.archive = index;
            memcpy(&entry.offset, e, 4);
            uint16_t stream = 0, archive = 0;
            memcpy(&stream, e + 4, 2);
            memcpy(&archive, e + 6, 2);
            entry.size = stream ? stream : archive;
            std::string name(reinterpret_cast<const char*>(e + 8), 24);
            name.resize(strnlen(name.c_str(), 24));
            files.emplace(lower(name), entry);  // the first archive added wins
        }
    }

    std::vector<uint8_t> read_entry(const std::string& name) {
        std::vector<uint8_t> data;
        const auto it = files.find(name);
        if (it == files.end() || !it->second.size || it->second.size > 32768) return data;
        const HANDLE f = archives[it->second.archive];
        LARGE_INTEGER at;
        at.QuadPart = static_cast<LONGLONG>(it->second.offset) * 2048;
        if (!SetFilePointerEx(f, at, nullptr, FILE_BEGIN)) return data;
        data.resize(static_cast<size_t>(it->second.size) * 2048);
        DWORD got = 0;
        if (!ReadFile(f, data.data(), static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()) data.clear();
        return data;
    }

    void read_ide(const std::wstring& path) {
        const std::vector<uint8_t> file = read_file(path, 8u << 20);
        std::string section;
        size_t at = 0;
        while (at < file.size()) {
            size_t end = at;
            while (end < file.size() && file[end] != '\n') ++end;
            std::string line(reinterpret_cast<const char*>(&file[at]), end - at);
            at = end + 1;
            const size_t hash = line.find('#');
            if (hash != std::string::npos) line.resize(hash);
            std::vector<std::string> fields;
            std::string field;
            for (const char ch : line + ",") {
                if (ch == ',') {
                    while (!field.empty() && std::isspace(static_cast<unsigned char>(field.back()))) field.pop_back();
                    size_t s = 0;
                    while (s < field.size() && std::isspace(static_cast<unsigned char>(field[s]))) ++s;
                    fields.push_back(lower(field.substr(s)));
                    field.clear();
                } else {
                    field.push_back(ch);
                }
            }
            if (fields.size() == 1) {
                if (!fields[0].empty()) section = fields[0];
                continue;
            }
            if (section == "txdp" && fields.size() >= 2) {
                parents[fields[0]] = fields[1];
                continue;
            }
            const bool models = section == "objs" || section == "tobj" || section == "anim" || section == "peds" ||
                                section == "cars" || section == "weap" || section == "hier";
            if (!models || fields.size() < 3) continue;
            char* stop = nullptr;
            const long id = strtol(fields[0].c_str(), &stop, 10);
            if (stop == fields[0].c_str() || id < 0 || id > 30000) continue;
            Def def;
            def.dff = fields[1];
            def.txd = fields[2];
            def.vehicle = section == "cars";
            def.atomic = section == "objs" || section == "tobj";
            if ((section == "objs" || section == "tobj") && fields.size() >= 5) {  // id, dff, txd, distance(s), flags
                const size_t last = section == "tobj" ? fields.size() - 3 : fields.size() - 1;  // then the hours
                def.distance = strtof(fields[3].c_str(), nullptr);
                if (last > 3) def.flags = strtoul(fields[last].c_str(), nullptr, 10);
            }
            defs[static_cast<int>(id)] = def;
        }
    }

    const std::vector<txd::Image>* dictionary(const std::string& name) {
        auto it = dictionaries.find(name);
        if (it != dictionaries.end()) return &it->second;
        std::vector<uint8_t> file = name == "vehicle" ? read_file(L"models\\generic\\vehicle.txd") : read_entry(name + ".txd");
        it = dictionaries.emplace(name, txd::parse(file.data(), file.size())).first;
        return &it->second;
    }

    // The dictionary and those it falls back on. Reading one may let all the others go, so they are read first.
    void add_chain(std::string txd) {
        std::vector<std::string> names;
        for (int depth = 0; !txd.empty() && depth < 8; ++depth) {
            names.push_back(txd);
            const auto parent = parents.find(txd);
            txd = parent == parents.end() ? std::string() : parent->second;
        }
        if (dictionaries.size() > 24) dictionaries.clear();
        for (const std::string& name : names) chain.push_back(dictionary(name));
        chained = std::move(names);
    }

    static const txd::Image* find(void* self, const std::string& texture) {
        for (const auto* images : static_cast<Impl*>(self)->chain) {
            for (const txd::Image& image : *images)
                if (lower(image.name) == texture) return &image;
        }
        return nullptr;
    }
};

Library::Library() : impl_(std::make_unique<Impl>()) {}
Library::~Library() = default;

bool Library::open(const std::wstring& folder, const std::wstring& spare) {
    Impl& m = *impl_;
    m.folder = folder;
    const bool here = !folder.empty() && GetFileAttributesW((folder + L"\\SAMP\\SAMP.img").c_str()) != INVALID_FILE_ATTRIBUTES;
    m.with_samp = here ? folder : spare;
    m.add_archive(L"SAMP\\SAMP.img");  // SA-MP loads it after the game's, so its models win
    if (!m.archives.empty()) m.samps = 0;
    m.add_archive(L"models\\gta3.img");
    m.add_archive(L"models\\gta_int.img");
    if (m.archives.empty()) return false;
    m.read_ide(L"data\\default.ide");
    m.read_ide(L"data\\vehicles.ide");
    m.read_ide(L"data\\peds.ide");
    for (const skinlist::Skin& skin : skinlist::kStory) {
        Impl::Def def;
        def.dff = def.txd = skin.name;
        m.defs[skin.id] = def;
    }
    const std::vector<uint8_t> dat = m.read_file(L"data\\gta.dat", 1u << 20);
    std::string text(dat.begin(), dat.end());
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        if (line.size() > 4 && (line.compare(0, 4, "IDE ") == 0 || line.compare(0, 4, "ide ") == 0)) {
            const std::string path = line.substr(4);
            m.read_ide(std::wstring(path.begin(), path.end()));
        }
    }
    m.read_ide(L"SAMP\\SAMP.ide");
    const std::vector<uint8_t> shapes = m.read_file(L"SAMP\\SAMPCOL.img");
    if (shapes.size() > 8 && memcmp(shapes.data(), "VER2", 4) == 0) {
        uint32_t entries = 0;
        memcpy(&entries, &shapes[4], 4);
        for (size_t i = 0; i < entries && 8 + (i + 1) * 32 <= shapes.size(); ++i) {
            uint32_t sector = 0;
            uint16_t sectors = 0;
            memcpy(&sector, &shapes[8 + i * 32], 4);
            memcpy(&sectors, &shapes[8 + i * 32 + 4], 2);
            const size_t from = static_cast<size_t>(sector) * 2048, size = static_cast<size_t>(sectors) * 2048;
            if (from >= shapes.size()) continue;
            m.collisions.merge(parse_collisions(&shapes[from], std::min(size, shapes.size() - from)));
        }
    }
    m.colours = first_colours(m.read_file(L"data\\carcols.dat", 1u << 20));
    SLOG("previews: the original game at %ls, SA-MP's files at %ls: %zu archives, %zu files, %zu models",
         folder.empty() ? L"-" : folder.c_str(), m.samps == 0 ? m.with_samp.c_str() : L"-", m.archives.size(), m.files.size(),
         m.defs.size());
    return !m.defs.empty();
}

bool Library::materials(int id, std::vector<std::vector<std::string>>& out, std::string& why) {
    Impl& m = *impl_;
    const auto def = m.defs.find(id);
    if (def == m.defs.end()) {
        why = "no such model in the IDE files";
        return false;
    }
    const std::vector<uint8_t> dff = m.read_entry(def->second.dff + ".dff");
    if (dff.empty() || !material_textures(dff.data(), dff.size(), out)) {
        why = def->second.dff + ".dff is not read";
        return false;
    }
    return true;
}

float Library::distance_of(int id) const {
    const auto def = impl_->defs.find(id);
    return def == impl_->defs.end() ? 0 : def->second.distance;
}

uint32_t Library::flags_of(int id) const {
    const auto def = impl_->defs.find(id);
    return def == impl_->defs.end() ? 0 : def->second.flags;
}

bool Library::is_samps(const std::string& txd) const {
    const auto it = impl_->files.find(txd + ".txd");
    return it != impl_->files.end() && it->second.archive == impl_->samps;
}

const txd::Image* Library::picture(const std::string& txd, const std::string& texture) {
    Impl& m = *impl_;
    m.chain.clear();
    m.add_chain(txd);
    return Impl::find(&m, texture);
}

std::vector<uint8_t> Library::collision(int id) const {
    Impl& m = *impl_;
    const auto def = m.defs.find(id);
    if (def == m.defs.end()) return {};
    const auto it = m.collisions.find(def->second.dff);
    if (it != m.collisions.end()) return it->second;
    std::call_once(m.shapes_listed, [&m] { m.list_shapes(); });  // one of the original's own
    const auto shape = m.shapes.find(def->second.dff);
    if (shape == m.shapes.end()) return {};
    const std::vector<uint8_t> file = m.read_entry(shape->second.file);
    if (file.size() < size_t{shape->second.offset} + shape->second.size) return {};
    const auto from = file.begin() + shape->second.offset;
    const std::vector<uint8_t> entry = as_col3(std::vector<uint8_t>(from, from + shape->second.size));
    auto read = parse_collisions(entry.data(), entry.size());
    const auto found = read.find(def->second.dff);
    return found == read.end() ? std::vector<uint8_t>() : std::move(found->second);
}

std::vector<uint8_t> as_col3(std::vector<uint8_t> e) {
    constexpr size_t kCol2Head = 0x6c;  // COL3 adds the count of shadow faces and where its vertices and faces are
    if (e.size() < kCol2Head || memcmp(e.data(), "COL2", 4) != 0) return e;
    uint32_t length = 0, offsets[6];
    memcpy(&length, &e[4], 4);
    memcpy(offsets, &e[0x54], sizeof(offsets));  // from the fifth byte: all that follows moves on by 12
    for (uint32_t& o : offsets)
        if (o) o += 12;
    memcpy(&e[0x54], offsets, sizeof(offsets));
    length += 12;
    memcpy(&e[4], &length, 4);
    e[3] = '3';
    e.insert(e.begin() + kCol2Head, 12, 0);
    return e;
}

std::unordered_map<std::string, std::vector<uint8_t>> parse_collisions(const uint8_t* data, size_t size) {
    std::unordered_map<std::string, std::vector<uint8_t>> out;
    const auto number = [](const uint8_t* p, int bytes) {
        uint32_t v = 0;
        memcpy(&v, p, static_cast<size_t>(bytes));
        return v;
    };
    for (size_t at = 0; at + 8 <= size && memcmp(data + at, "COL3", 4) == 0;) {
        const size_t length = number(data + at + 4, 4), whole = length + 8;  // what follows, and with the first 8 bytes
        if (length > size - at - 8) break;
        const uint8_t* e = data + at;
        at += whole;
        constexpr size_t kHead = 0x78;  // the name, the number, the bounds, the counts and the offsets
        if (whole < kHead) continue;
        const uint32_t spheres = number(e + 0x48, 2), boxes = number(e + 0x4a, 2), faces = number(e + 0x4c, 2);
        const uint32_t lines = e[0x4e], flags = number(e + 0x50, 4);
        uint32_t offsets[6];
        memcpy(offsets, e + 0x54, sizeof(offsets));  // from the fifth byte: spheres, boxes, lines, vertices, faces, planes
        const auto inside = [&](uint32_t offset, size_t bytes) {
            return !bytes || (offset >= kHead - 4 && offset + 4 <= whole && bytes <= whole - 4 - offset);
        };
        bool good = e[0x4f] < 0x80;  // above: shrunk, as only this game's own files are
        good = good && inside(offsets[0], spheres * size_t{20}) && inside(offsets[1], boxes * size_t{28}) &&
               inside(offsets[2], lines * size_t{16}) && inside(offsets[4], faces * size_t{8});
        uint32_t last = 0;
        for (uint32_t i = 0; good && i < faces; ++i)
            for (int k = 0; k < 3; ++k) last = std::max(last, number(e + 4 + offsets[4] + i * 8 + k * 2, 2));
        good = good && inside(offsets[3], faces ? (last + 1) * size_t{6} : 0);
        if (good && (flags & 8)) {  // groups of faces, before the faces: 28 bytes each, then how many
            good = faces && offsets[4] >= kHead;
            const uint32_t groups = good ? number(e + offsets[4], 4) : 0;
            good = good && groups <= (offsets[4] - (kHead - 4) - 4) / 28;
            for (uint32_t i = 0; good && i < groups; ++i) {
                const uint8_t* g = e + offsets[4] - (groups - i) * size_t{28};
                good = number(g + 24, 2) <= number(g + 26, 2) && number(g + 26, 2) < faces;
            }
        }
        uint32_t shadow[3];  // the faces of its shadow: how many, the vertices, the faces
        memcpy(shadow, e + 0x6c, sizeof(shadow));
        if (good && shadow[0]) {
            good = shadow[0] < 65536 && inside(shadow[2], shadow[0] * size_t{8});
            last = 0;
            for (uint32_t i = 0; good && i < shadow[0]; ++i)
                for (int k = 0; k < 3; ++k) last = std::max(last, number(e + 4 + shadow[2] + i * 8 + k * 2, 2));
            good = good && inside(shadow[1], (last + 1) * size_t{6});
        }
        if (!good) continue;
        std::string name(reinterpret_cast<const char*>(e + 8), 22);
        name.resize(strnlen(name.c_str(), 22));
        out.emplace(lower(name), std::vector<uint8_t>(e, e + whole));
    }
    return out;
}

std::string Library::name_of(int id) const {
    const auto def = impl_->defs.find(id);
    return def == impl_->defs.end() ? std::string() : def->second.dff;
}

bool Library::load(int id, Model& out, std::string& why) {
    Impl& m = *impl_;
    const auto def = m.defs.find(id);
    if (def == m.defs.end()) {
        why = "no such model in the IDE files";
        return false;
    }
    const std::vector<uint8_t> dff = m.read_entry(def->second.dff + ".dff");
    if (dff.empty()) {
        why = def->second.dff + ".dff is not in the archives";
        return false;
    }
    m.chain.clear();
    m.add_chain(def->second.txd);
    if (def->second.vehicle) m.chain.push_back(m.dictionary("vehicle"));
    out = Model{};
    out.id = id;
    out.name = def->second.dff;
    const Shape shape = def->second.vehicle ? Shape::vehicle : def->second.atomic ? Shape::atomic : Shape::clump;
    if (!parse_clump(dff.data(), dff.size(), shape, &Impl::find, &m, out, why)) return false;
    out.txd = def->second.txd;
    for (const txd::Image& image : out.textures) {
        std::string from = out.txd;
        for (size_t i = 0; i < m.chain.size() && i < m.chained.size(); ++i) {
            const auto& images = *m.chain[i];
            if (std::any_of(images.begin(), images.end(), [&](const txd::Image& x) { return x.name == image.name; })) {
                from = m.chained[i];
                break;
            }
        }
        out.dictionaries.push_back(std::move(from));
    }
    const auto colours = m.colours.find(def->second.dff);
    if (colours != m.colours.end()) {
        out.colour1 = colours->second.first;
        out.colour2 = colours->second.second;
    }
    return true;
}

}  // namespace sampde::rwmodel
