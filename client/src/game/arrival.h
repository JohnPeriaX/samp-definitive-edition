#pragma once

#include <algorithm>
#include <cstdint>

#include "net/samp.h"

// A change of place by the server: into an interior, out of it, a teleport, a spawn, another view of its camera. The
// place is loaded behind the curtain (ui/curtain.h), in haste, and shown once it is whole: the map, the server's
// objects with their materials, and the textures as sharp as they get. Game thread only.
namespace sampde::arrival {

// When the new place may be seen. Times in milliseconds.
class Gate {
public:
    struct Look {
        bool there = false;    // the map is streamed for the new place, the player and the view are at it
        bool map = false;      // what stands near is loaded
        bool objects = false;  // and so are the ground under the player and the server's objects
        int coarse = 0;        // textures in sight short of their size, see streamer::coarse
        bool flies = false;    // the server has the camera fly past
    };
    // What each took, for the log; 0: not reached.
    struct Took {
        int there = 0, map = 0, objects = 0, all = 0;
        bool in_vain = false;  // shown as it was, the time was up
    };

    // The first sign of a change, or the next one: another order for the same move, or one for a further move.
    // False: this one is not hidden, the server has moved the player about for too long already.
    bool begin(uint64_t now, uint64_t least = 0, uint64_t most = kMost) {
        if (waiting_) {
            last_ = now;
            steady_ = looks_ = 0;
            most_ = std::max(most_, most);
            return true;
        }
        spent_ = std::max(0.0, spent_ - static_cast<double>(now - ended_) / 2);
        ended_ = now;
        if (tired_ && spent_ > kRested) return false;
        tired_ = false;
        waiting_ = true;
        first_ = last_ = now;
        flight_ = 0;
        least_ = least;
        most_ = most;
        steady_ = looks_ = 0;
        took_ = {};
        return true;
    }

    bool waiting() const { return waiting_; }
    const Took& took() const { return took_; }

    // Every frame. True: show it now.
    bool look(uint64_t now, const Look& l) {
        if (!waiting_) return false;
        const int since = static_cast<int>(now - first_);
        if (now - first_ >= most_) return end(now, true);
        const bool there = l.there || now - last_ >= kThereWithin;
        note(took_.there, there, since);
        note(took_.map, there && l.map, since);
        note(took_.objects, there && l.map && l.objects, since);
        // The place of a camera that flies is never whole, and what it flies past is there to be seen.
        if (!l.flies) flight_ = 0;
        else if (!flight_) flight_ = now;
        if (flight_ && now - first_ >= least_ && ((there && l.map) || now - flight_ >= kFlightWithin)) return end(now, !l.map);
        // One of a model that does not load, or a place without any ground, must not take the whole time.
        const bool objects = l.objects || (took_.map && since - took_.map >= kObjectsWithin);
        if (!there || !l.map || !objects) {
            steady_ = looks_ = 0;
            return false;
        }
        if (++steady_ < 2) return false;
        // The streamer has to look at what is new before it knows how sharp that is to be.
        if (looks_++ == 0) whole_ = now;
        const uint64_t whole = now - whole_;
        const bool sharp = looks_ >= kLooks && whole >= kLooksTake && l.coarse <= kCoarse;
        if ((!sharp && whole < kSharpWithin) || now - first_ < least_) return false;
        return end(now, false);
    }

    void stop(uint64_t now) {
        if (waiting_) end(now, true);
    }

    static constexpr uint64_t kMost = 4000, kThereWithin = 700, kObjectsWithin = 2000, kSharpWithin = 1000, kLooksTake = 120, kFlightWithin = 800;
    static constexpr int kLooks = 8, kCoarse = 12;
    static constexpr double kTired = 6000, kRested = 2000;  // of the dark: it goes at half the speed it came

private:
    static void note(int& at, bool reached, int since) {
        if (reached && !at) at = std::max(since, 1);
        if (!reached) at = 0;
    }
    bool end(uint64_t now, bool in_vain) {
        waiting_ = false;
        took_.all = static_cast<int>(now - first_);
        took_.in_vain = in_vain;
        spent_ += took_.all;
        tired_ = spent_ > kTired;
        ended_ = now;
        return true;
    }

    bool waiting_ = false, tired_ = false;
    uint64_t first_ = 0, last_ = 0, whole_ = 0, ended_ = 0, flight_ = 0, least_ = 0, most_ = kMost;
    int steady_ = 0, looks_ = 0;
    double spent_ = 0;
    Took took_;
};

void install();
void on_event(const net::GameEvent& e, bool in_world);  // before anything else sees it
void camera_flight();                                  // keep a scripted camera flight moving
void update();                                          // every frame, the last among the scripts
void reset();                                           // the session is over

}  // namespace sampde::arrival
