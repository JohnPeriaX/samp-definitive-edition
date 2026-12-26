#pragma once

#include <algorithm>

// From how far an object of the server's is seen. SA draws one as far as its model's list says (or as the server says),
// times the slider of its settings; this game drew it from anywhere: rooms a server keeps high over the town hung in its
// sky.
namespace sampde::sight {

constexpr float kSlider = 1.8f;       // at its end
constexpr float kAtLeast = 300.0f;    // where the town is: what a server's own streaming shows is not cut any shorter
constexpr float kHigh = 200.0f;       // above this there is hardly a town, and SA's distance counts
constexpr float kHighAtLeast = 100.0f;

// metres; 0: no limit is known
inline float object(float distance, float z) {
    if (!(distance > 0)) return 0;
    return std::max(distance * kSlider, z > kHigh ? kHighAtLeast : kAtLeast);
}

}  // namespace sampde::sight
