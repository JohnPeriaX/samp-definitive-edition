#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// SA-MP's editor of objects and worn things (EditObject, EditAttachedObject): three axes with a handle each. The mouse
// drags a handle: along its axis it moves or scales, across it it turns (samp.dll 0.3.7-R1, 0x6eea0).
namespace sampde::editor {

enum class Mode : uint8_t { Move, Turn, Scale };
enum Button : int { kNone = -1, kX, kY, kZ, kMove, kTurn, kScale, kSave };
inline bool is_axis(int button) { return button >= kX && button <= kZ; }

struct Point {
    float x = 0, y = 0;  // pixels
    bool seen = false;   // false: behind the camera
};
struct Axis {
    Point plus, minus;  // its ends: the handle is at the first one
};

// How an axis lies on the screen: noted when it is not dragged, so that nothing turns round under the hand.
struct Way {
    bool upright = false;  // more upright than lying
    bool turned = false;   // the end with the handle is to the left, or above
};
inline Way way_of(const Axis& a) {
    Way w;
    w.upright = !(std::fabs(a.plus.y - a.minus.y) < std::fabs(a.plus.x - a.minus.x));
    w.turned = w.upright ? a.plus.y < a.minus.y : a.plus.x < a.minus.x;
    return w;
}

// What so many pixels of the mouse change: one metre of an object for a hundred of them along the axis.
inline float change(const Way& w, Mode mode, float dx, float dy) {
    const float d = w.upright != (mode == Mode::Turn) ? dy : dx;
    return (w.turned ? -d : d) * 0.01f;
}

constexpr float kDegrees = 10.0f;    // of a turn, for a change of one
constexpr float kWornShare = 0.1f;   // what is worn moves and grows so much less than an object
constexpr float kHandles = 0.125f;   // metres from the middle to an end, per metre to the camera
constexpr uint64_t kTellEveryMs = 250;  // the server hears of an object that is dragged

inline float turned_by(float degrees, float change) { return std::remainder(degrees + change * kDegrees, 360.0f); }
inline float scaled_by(float scale, float change) { return std::max(0.0f, scale + change * kWornShare); }

}  // namespace sampde::editor
