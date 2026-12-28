#include "game/runmesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace sampde::runmesh {
namespace {

constexpr float kSmoothCos = 0.64f;  // faces that meet at less than 50 degrees are one rounded surface
constexpr uint32_t kSolid = 250;     // of 255: a corner's alpha from here on is no fading
constexpr uint32_t kBeamEnds = 8, kBeamMost = 128;  // a beam of light is gone at its one end and see-through at the other

Vector operator-(const Vector& a, const Vector& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector operator+(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector operator*(const Vector& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(const Vector& a, const Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector cross(const Vector& a, const Vector& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
bool unit(Vector& v) {
    const float n = std::sqrt(dot(v, v));
    if (!(n > 1e-8f)) return false;
    v = v * (1 / n);
    return true;
}

using Place = std::array<int32_t, 3>;
Place place_of(const Vector& v) {
    return {static_cast<int32_t>(std::lround(v.x * 20)), static_cast<int32_t>(std::lround(v.y * 20)),
            static_cast<int32_t>(std::lround(v.z * 20))};
}

struct Face {
    Vector area;  // its normal, as long as twice its area
    Vector normal;
    bool real = false;
};

// The colour of a part without a texture: what its corners are painted, on average. ARGB.
uint32_t painted(const rwmodel::Model& model, const rwmodel::Part& part) {
    uint64_t sum[3] = {};
    for (uint32_t i = part.first; i < part.first + part.count; ++i)
        for (int k = 0; k < 3; ++k) sum[k] += model.vertices[model.indices[i]].colour >> (8 * k) & 0xFF;  // red first
    if (!part.count) return 0;
    return 0xFF000000 | static_cast<uint32_t>(sum[0] / part.count) << 16 | static_cast<uint32_t>(sum[1] / part.count) << 8 |
           static_cast<uint32_t>(sum[2] / part.count);
}

struct Fading {
    uint32_t least = 255, most = 0;  // the alpha of the part's corners
    bool any() const { return least < kSolid; }
};
Fading fading_of(const rwmodel::Model& model, const rwmodel::Part& part) {
    Fading f;
    for (uint32_t i = part.first; i < part.first + part.count; ++i) {
        const uint32_t alpha = model.vertices[model.indices[i]].colour >> 24;
        f.least = std::min(f.least, alpha);
        f.most = std::max(f.most, alpha);
    }
    return f;
}

// The coordinates of a beam's texture out of how solid its corners are. The gradient of this game's beams has 16 rows:
// from the middle of the first to the middle of the last, as it would begin anew beyond.
void lay_out_beam(Section& s, float most) {
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
    for (const Vector& v : s.vertices) {
        lo[0] = std::min(lo[0], v.x), hi[0] = std::max(hi[0], v.x);
        lo[1] = std::min(lo[1], v.y), hi[1] = std::max(hi[1], v.y);
    }
    const int across = hi[0] - lo[0] >= hi[1] - lo[1] ? 0 : 1;
    const float width = std::max(hi[across] - lo[across], 1.0f);
    constexpr float kRows = 16;
    for (size_t i = 0; i < s.vertices.size(); ++i) {
        const float at = across ? s.vertices[i].y : s.vertices[i].x, gone = 1 - std::min(s.fades[i].a / most, 1.0f);
        s.uvs[i] = {(at - lo[across]) / width, (0.5f + gone * (kRows - 1)) / kRows};
    }
}

}  // namespace

void build(const rwmodel::Model& model, bool both_sides, Mesh& out) {
    out.name = model.name;
    out.sections.clear();
    std::vector<Vector> at(model.vertices.size());
    for (size_t i = 0; i < at.size(); ++i) {
        const float* p = model.vertices[i].pos;
        at[i] = {p[0] * 100, -p[1] * 100, p[2] * 100};
    }

    const size_t count = model.indices.size() / 3;
    std::vector<Face> faces(count);
    std::map<Place, std::vector<uint32_t>> around;  // the faces at each place
    for (size_t f = 0; f < count; ++f) {
        const Vector &a = at[model.indices[f * 3]], &b = at[model.indices[f * 3 + 1]], &c = at[model.indices[f * 3 + 2]];
        Face& face = faces[f];
        face.area = cross(c - a, b - a);  // the front of a triangle, with y turned round
        face.normal = face.area;
        face.real = unit(face.normal);
        if (!face.real) continue;
        for (int k = 0; k < 3; ++k) around[place_of(at[model.indices[f * 3 + static_cast<size_t>(k)]])].push_back(static_cast<uint32_t>(f));
    }

    for (const rwmodel::Part& part : model.parts) {
        Section s;
        s.part = static_cast<size_t>(&part - model.parts.data());
        s.material = part.material;
        s.slide = part.slide;
        s.texture = part.texture_name;
        s.txd = part.texture >= 0 && static_cast<size_t>(part.texture) < model.dictionaries.size()
                    ? model.dictionaries[static_cast<size_t>(part.texture)] : model.txd;
        const uint32_t c = part.colour;  // 0xAABBGGRR
        if (c != 0xFFFFFFFF) s.colour = (c & 0xFF00FF00) | (c & 0xFF) << 16 | (c >> 16 & 0xFF);
        const Fading fading = fading_of(model, part);
        s.beam = fading.least <= kBeamEnds && fading.most <= kBeamMost && fading.most > kBeamEnds &&
                 (s.texture.empty() || s.texture == "white");
        if ((s.texture.empty() || s.beam) && !s.colour) s.colour = painted(model, part);
        std::map<std::pair<uint32_t, std::array<int32_t, 4>>, int32_t> known;
        std::set<std::array<Place, 3>> beam_faces;  // SA has each of a beam's twice, one for either side: one shows from both
        for (uint32_t i = part.first; i + 2 < part.first + part.count; i += 3) {
            const Face& face = faces[i / 3];
            if (!face.real) continue;
            uint32_t index[3];
            Vector p[3];
            Uv uv[3];
            for (int k = 0; k < 3; ++k) {
                index[k] = model.indices[i + static_cast<uint32_t>(k)];
                p[k] = at[index[k]];
                uv[k] = {model.vertices[index[k]].uv[0], model.vertices[index[k]].uv[1]};
            }
            if (s.beam) {
                std::array<Place, 3> corners{place_of(p[0]), place_of(p[1]), place_of(p[2])};
                std::sort(corners.begin(), corners.end());
                if (!beam_faces.insert(corners).second) continue;
            }
            // Along u and along v, for the normal maps.
            const Vector e1 = p[1] - p[0], e2 = p[2] - p[0];
            const float u1 = uv[1].u - uv[0].u, v1 = uv[1].v - uv[0].v, u2 = uv[2].u - uv[0].u, v2 = uv[2].v - uv[0].v;
            const float turn = u1 * v2 - u2 * v1 < 0 ? -1.0f : 1.0f;
            const Vector along_u = (e1 * v2 - e2 * v1) * turn, along_v = (e2 * u1 - e1 * u2) * turn;
            for (int k = 0; k < 3; ++k) {
                Vector n;
                for (const uint32_t other : around[place_of(p[k])])
                    if (dot(faces[other].normal, face.normal) > kSmoothCos) n = n + faces[other].area;
                if (!unit(n)) n = face.normal;
                Vector t = along_u - n * dot(along_u, n);
                if (!unit(t)) {
                    t = cross(n, std::fabs(n.z) < 0.9f ? Vector{0, 0, 1} : Vector{1, 0, 0});
                    unit(t);
                }
                const bool flip = dot(cross(n, t), along_v) < 0;
                const std::pair<uint32_t, std::array<int32_t, 4>> key{
                    index[k], {static_cast<int32_t>(std::lround(n.x * 500)), static_cast<int32_t>(std::lround(n.y * 500)),
                               static_cast<int32_t>(std::lround(n.z * 500)), flip ? 1 : 0}};
                const auto [it, fresh] = known.emplace(key, static_cast<int32_t>(s.vertices.size()));
                if (fresh) {
                    s.vertices.push_back(p[k]);
                    s.normals.push_back(n);
                    s.uvs.push_back(uv[k]);
                    s.tangents.push_back({t, flip, {}});
                    if (fading.any()) s.fades.push_back({1, 1, 1, static_cast<float>(model.vertices[index[k]].colour >> 24) / 255.0f});
                }
                s.triangles.push_back(it->second);
            }
        }
        if (s.triangles.empty()) continue;
        if (s.beam) lay_out_beam(s, static_cast<float>(fading.most) / 255.0f);
        if (both_sides && !s.beam) {
            const int32_t front = static_cast<int32_t>(s.vertices.size());
            const size_t corners = s.triangles.size();
            for (int32_t i = 0; i < front; ++i) {
                const size_t j = static_cast<size_t>(i);
                s.vertices.push_back(Vector(s.vertices[j]));
                s.normals.push_back(s.normals[j] * -1.0f);
                s.uvs.push_back(Uv(s.uvs[j]));
                s.tangents.push_back({s.tangents[j].x, !s.tangents[j].flip, {}});
                if (!s.fades.empty()) s.fades.push_back(Colour(s.fades[j]));
            }
            for (size_t i = 0; i < corners; i += 3)
                for (const size_t k : {i, i + 2, i + 1}) s.triangles.push_back(s.triangles[k] + front);
        }
        out.sections.push_back(std::move(s));
    }
}

}  // namespace sampde::runmesh
