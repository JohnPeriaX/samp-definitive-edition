#include "game/runmesh.h"

#include <array>
#include <cmath>
#include <map>
#include <utility>

namespace sampde::runmesh {
namespace {

constexpr float kSmoothCos = 0.64f;  // faces that meet at less than 50 degrees are one rounded surface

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
        if (s.texture.empty() && !s.colour) s.colour = painted(model, part);
        std::map<std::pair<uint32_t, std::array<int32_t, 4>>, int32_t> known;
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
                }
                s.triangles.push_back(it->second);
            }
        }
        if (s.triangles.empty()) continue;
        if (both_sides) {
            const int32_t front = static_cast<int32_t>(s.vertices.size());
            const size_t corners = s.triangles.size();
            for (int32_t i = 0; i < front; ++i) {
                const size_t j = static_cast<size_t>(i);
                s.vertices.push_back(Vector(s.vertices[j]));
                s.normals.push_back(s.normals[j] * -1.0f);
                s.uvs.push_back(Uv(s.uvs[j]));
                s.tangents.push_back({s.tangents[j].x, !s.tangents[j].flip, {}});
            }
            for (size_t i = 0; i < corners; i += 3)
                for (const size_t k : {i, i + 2, i + 1}) s.triangles.push_back(s.triangles[k] + front);
        }
        out.sections.push_back(std::move(s));
    }
}

}  // namespace sampde::runmesh
