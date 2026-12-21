#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

// What lies over the ground, or lay there: the faces of the game's collision models as seen from above, in the world
// of the original game (metres). read() is for the game thread; a finished Cover may be asked from any thread.
namespace sampde::surfaces {

struct Face {
    float x[3], y[3];                    // the corners from above
    float a, b, c;                       // z = a * x + b * y + c
    float left, right, bottom, top;      // the box around them, from above
};

struct Piece {
    float min[3] = {}, max[3] = {};
    bool gone = false;  // ground that has been taken away; false: something put over it
    std::vector<Face> faces;
};

// The box of a CColModel in its place: right, forward, up and position of the matrix, three floats each.
void box_of(uintptr_t collision, const float matrix[12], float min[3], float max[3]);

// Its faces. False: the game has not loaded its shapes (now).
bool read(uintptr_t collision, const float matrix[12], Piece& out);

class Cover {
public:
    explicit Cover(std::vector<std::shared_ptr<const Piece>> pieces);
    // Nothing that grows on the ground at this point is to be seen: the ground is gone, or something lies on it.
    bool over(float x, float y, float z) const;
    size_t size() const { return pieces_.size(); }

private:
    std::vector<std::shared_ptr<const Piece>> pieces_;
    std::unordered_map<uint32_t, std::vector<uint32_t>> cells_;
};

// The cells of a grid over the world a box touches from above.
constexpr float kCell = 16.0f;
int cell(float v);
uint32_t cell_key(int x, int y);
template <typename Fn>
void each_cell(float left, float bottom, float right, float top, Fn&& fn) {
    for (int x = cell(left), last = cell(right); x <= last; ++x)
        for (int y = cell(bottom), end = cell(top); y <= end; ++y) fn(cell_key(x, y));
}

}  // namespace sampde::surfaces
