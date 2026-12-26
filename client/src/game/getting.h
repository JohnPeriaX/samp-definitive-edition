#pragma once

#include <cstdint>

// Another player gets into a vehicle: what our copy is to do, by the server's word and by its owner's packets. Times are
// net::now_us(), speeds as in the packets (metres in a fiftieth of a second).
namespace sampde::riders {

constexpr uint64_t kMs = 1000;
constexpr int kSaysGettingIn = 3;                  // the special action SA-MP's client sends all the while
constexpr uint64_t kLongest = 8000 * kMs;          // walking to the door included
constexpr uint64_t kBegins = 300 * kMs;            // the game needs a few frames to begin
constexpr uint64_t kAskAgain = 500 * kMs;          // it did not: something was in the way
constexpr uint64_t kWordCounts = 600 * kMs;
constexpr uint64_t kWithoutWord = 1500 * kMs;      // of one whose client does not say that it gets in
constexpr uint64_t kStickCancels = 600 * kMs;      // ... and walks away instead
constexpr uint64_t kBeforeFirstRide = 1500 * kMs;  // from the last word to the first packet from inside: 0.83 s were seen
constexpr float kWalksAway = 1.0f / 50;
constexpr int kMostAsks = 12;

struct Getting {
    int vehicle = -1;  // -1: into none
    bool as_passenger = false;
    uint64_t since = 0;   // the server's word
    uint64_t said = 0;    // its owner's last one, 0: none
    uint64_t asked = 0;   // the game was asked to play it
    uint64_t began = 0;   // it plays it
    int asks = 0;
    bool inside = false;  // our copy sits there already
};

// The server says it. One who presses the key again and again does not begin anew each time.
inline void begins(Getting& g, int vehicle, bool as_passenger, uint64_t now) {
    if (g.vehicle != vehicle || g.as_passenger != as_passenger) g = {vehicle, as_passenger};
    g.since = now;
}

// A packet of its owner's from outside. True: it does not get in any more.
inline bool gives_up(Getting& g, int action, bool stick, float speed, uint64_t now) {
    if (g.vehicle < 0) return false;
    if (action == kSaysGettingIn) {
        g.said = now;
        return false;
    }
    // Between the last word and the first packet from inside its owner sits there and may steer already.
    if (g.said) return now - g.said > kBeforeFirstRide || (speed > kWalksAway && !g.inside);
    return stick && now - g.since > kStickCancels;
}

enum class Step {
    walk,  // as its packets say
    ask,   // the game for the animation
    wait,  // the game moves it
};

// Every frame. here: there is such a vehicle in our world; plays: the game is busy with it; inside: it sits in there.
inline Step next(Getting& g, bool here, bool plays, bool inside, uint64_t now) {
    const auto since = [now](uint64_t t) { return now > t ? now - t : 0; };
    if (g.vehicle < 0 || !here) return Step::walk;
    g.inside = inside;
    if (plays && !g.began) g.began = now;
    if (plays || inside) return Step::wait;
    const bool wanted = g.said ? since(g.said) < kWordCounts : since(g.since) < kWithoutWord;
    if (!g.asks || (wanted && since(g.asked) > kAskAgain && g.asks < kMostAsks)) {
        g.asked = now;
        ++g.asks;
        return Step::ask;
    }
    return g.asks == 1 && since(g.asked) < kBegins ? Step::wait : Step::walk;
}

inline bool too_long(const Getting& g, uint64_t now) { return g.vehicle >= 0 && now > g.since && now - g.since > kLongest; }

}  // namespace sampde::riders
