#include "game/surfaces.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/memory.h"
#include "game/offsets.h"

namespace sampde::surfaces {
namespace {

constexpr int kMostTriangles = 20000, kMostBoxes = 2000;  // more is not a collision model
constexpr float kFlatEnough = 0.02f;  // square metres from above: less is a wall
constexpr float kWorld = 20000.0f;    // metres: nothing is further out

// How far the ground may be off the collision of what has been taken away: this game's meshes are not the original's.
constexpr float kGoneBelow = 1.0f, kGoneAbove = 1.0f;
// What lies on a lawn covers it from just under the ground up to where grass no longer reaches.
constexpr float kOverBelow = 0.1f, kOverAbove = 1.0f;

struct Shapes {
    int boxes = 0, triangles = 0;
    uintptr_t box = 0, vertex = 0, triangle = 0;
};

bool shapes_of(uintptr_t collision, Shapes& out) {
    __try {
        const uintptr_t data = collision ? mem::field<uintptr_t>(collision, off::kCollisionData) : 0;
        if (!data) return false;
        out.boxes = mem::field<uint16_t>(data, off::kShapesBoxes);
        out.triangles = mem::field<uint16_t>(data, off::kShapesTriangles);
        out.box = mem::field<uintptr_t>(data, off::kShapesBox);
        out.vertex = mem::field<uintptr_t>(data, off::kShapesVertex);
        out.triangle = mem::field<uintptr_t>(data, off::kShapesTriangle);
        if (!out.box) out.boxes = 0;
        if (!out.vertex || !out.triangle) out.triangles = 0;
        return out.boxes <= kMostBoxes && out.triangles <= kMostTriangles;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Nine floats per triangle, six per box.
bool copy(const Shapes& s, float* corners, float* boxes) {
    __try {
        for (int i = 0; i < s.triangles; ++i) {
            const uintptr_t t = s.triangle + static_cast<uintptr_t>(i) * off::kShapesTriangleSize;
            for (int k = 0; k < 3; ++k) {
                const int32_t v = mem::field<int32_t>(t, static_cast<uintptr_t>(k) * 4);
                if (v < 0 || v > 0xFFFF) return false;
                const float* from = reinterpret_cast<const float*>(s.vertex) + v * 3;
                for (int j = 0; j < 3; ++j) corners[i * 9 + k * 3 + j] = from[j];
            }
        }
        for (int i = 0; i < s.boxes; ++i) {
            const float* from = reinterpret_cast<const float*>(s.box + static_cast<uintptr_t>(i) * off::kShapesBoxSize);
            for (int j = 0; j < 6; ++j) boxes[i * 6 + j] = from[j];
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void to_world(const float m[12], const float p[3], float out[3]) {
    for (int i = 0; i < 3; ++i) out[i] = m[9 + i] + m[i] * p[0] + m[3 + i] * p[1] + m[6 + i] * p[2];
}

void add(Piece& piece, const float p[3][3]) {
    Face f;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            if (!(std::fabs(p[i][j]) < kWorld)) return;
        f.x[i] = p[i][0];
        f.y[i] = p[i][1];
    }
    // Twice the area from above, with a sign for the way round.
    const float area = (f.x[1] - f.x[0]) * (f.y[2] - f.y[0]) - (f.x[2] - f.x[0]) * (f.y[1] - f.y[0]);
    if (std::fabs(area) < kFlatEnough * 2) return;
    const float z1 = p[1][2] - p[0][2], z2 = p[2][2] - p[0][2];
    f.a = (z1 * (f.y[2] - f.y[0]) - z2 * (f.y[1] - f.y[0])) / area;
    f.b = (z2 * (f.x[1] - f.x[0]) - z1 * (f.x[2] - f.x[0])) / area;
    f.c = p[0][2] - f.a * f.x[0] - f.b * f.y[0];
    if (area < 0) {  // all go round the same way
        std::swap(f.x[1], f.x[2]);
        std::swap(f.y[1], f.y[2]);
    }
    f.left = std::min({f.x[0], f.x[1], f.x[2]});
    f.right = std::max({f.x[0], f.x[1], f.x[2]});
    f.bottom = std::min({f.y[0], f.y[1], f.y[2]});
    f.top = std::max({f.y[0], f.y[1], f.y[2]});
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            piece.min[j] = piece.faces.empty() && i == 0 ? p[i][j] : std::min(piece.min[j], p[i][j]);
            piece.max[j] = piece.faces.empty() && i == 0 ? p[i][j] : std::max(piece.max[j], p[i][j]);
        }
    piece.faces.push_back(f);
}

bool inside(const Face& f, float x, float y) {
    if (x < f.left || x > f.right || y < f.bottom || y > f.top) return false;
    constexpr float kEdge = -0.0005f;  // two faces share their edge: no gap between them
    for (int i = 0; i < 3; ++i) {
        const int n = i == 2 ? 0 : i + 1;
        if ((f.x[n] - f.x[i]) * (y - f.y[i]) - (f.y[n] - f.y[i]) * (x - f.x[i]) < kEdge) return false;
    }
    return true;
}

}  // namespace

void box_of(uintptr_t collision, const float matrix[12], float min[3], float max[3]) {
    const float* const box = &mem::field<float>(collision, 0);  // CColModel begins with it
    for (int corner = 0; corner < 8; ++corner) {
        const float p[3] = {box[corner & 1 ? 3 : 0], box[corner & 2 ? 4 : 1], box[corner & 4 ? 5 : 2]};
        float w[3];
        to_world(matrix, p, w);
        for (int j = 0; j < 3; ++j) {
            min[j] = corner ? std::min(min[j], w[j]) : w[j];
            max[j] = corner ? std::max(max[j], w[j]) : w[j];
        }
    }
}

bool read(uintptr_t collision, const float matrix[12], Piece& out) {
    Shapes s;
    if (!shapes_of(collision, s)) return false;
    std::vector<float> corners(static_cast<size_t>(s.triangles) * 9), boxes(static_cast<size_t>(s.boxes) * 6);
    if (!copy(s, corners.data(), boxes.data())) return false;
    out.faces.clear();
    float w[3][3];
    for (int i = 0; i < s.triangles; ++i) {
        for (int k = 0; k < 3; ++k) to_world(matrix, &corners[static_cast<size_t>(i) * 9 + k * 3], w[k]);
        add(out, w);
    }
    // Two triangles per side: a box may lie on any of them.
    constexpr int kSides[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4},
                                   {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 3, 7}, {1, 7, 5}};
    for (int i = 0; i < s.boxes; ++i) {
        const float* const b = &boxes[static_cast<size_t>(i) * 6];
        for (const auto& side : kSides) {
            for (int k = 0; k < 3; ++k) {
                const int corner = side[k];
                const float p[3] = {b[corner & 1 ? 3 : 0], b[corner & 2 ? 4 : 1], b[corner & 4 ? 5 : 2]};
                to_world(matrix, p, w[k]);
            }
            add(out, w);
        }
    }
    return true;
}

int cell(float v) { return static_cast<int>(std::floor(v / kCell)); }

uint32_t cell_key(int x, int y) {
    return static_cast<uint32_t>(static_cast<uint16_t>(x)) << 16 | static_cast<uint16_t>(y);
}

Cover::Cover(std::vector<std::shared_ptr<const Piece>> pieces) : pieces_(std::move(pieces)) {
    for (uint32_t i = 0; i < pieces_.size(); ++i) {
        const Piece& p = *pieces_[i];
        if (p.faces.empty()) continue;
        each_cell(p.min[0], p.min[1], p.max[0], p.max[1], [&](uint32_t key) { cells_[key].push_back(i); });
    }
}

bool Cover::over(float x, float y, float z) const {
    const auto it = cells_.find(cell_key(cell(x), cell(y)));
    if (it == cells_.end()) return false;
    for (const uint32_t i : it->second) {
        const Piece& p = *pieces_[i];
        const float below = p.gone ? kGoneBelow : kOverBelow, above = p.gone ? kGoneAbove : kOverAbove;
        if (x < p.min[0] || x > p.max[0] || y < p.min[1] || y > p.max[1] || z < p.min[2] - above || z > p.max[2] + below)
            continue;
        for (const Face& f : p.faces) {
            if (!inside(f, x, y)) continue;
            const float height = f.a * x + f.b * y + f.c - z;
            if (height >= -below && height <= above) return true;
        }
    }
    return false;
}

}  // namespace sampde::surfaces
