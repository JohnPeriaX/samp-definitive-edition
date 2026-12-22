#pragma once

#include <cstdint>

// What becomes of a server's vehicle that blew up in this game. No game code in here.
//
// samp.dll 0.3.7-R1 (0x1b8d0) takes the wreck away 15 seconds later, and that is all: when the server repairs it, or its
// driver's game never blew it up, that player drives a burnt car, or none. Here it is made anew then.
namespace sampde::vehicles {

class Wreck {
public:
    enum class Do { kNothing, kTakeAway, kMakeAnew };

    // How whole it is, by the server (always right) or by a packet of its driver, whose own game may blow it up a
    // moment later than this one.
    void told(float health, bool by_driver, uint64_t now_ms) {
        if (since_ && (by_driver ? health >= kBurns && now_ms - since_ > kLaterMs : health > 0.0f)) whole_ = true;
    }

    // Every frame while it is in the world, and while it is not because of kTakeAway. burnt: it has no health here.
    Do look(bool burnt, uint64_t now_ms) {
        if (whole_) {
            *this = {};
            return Do::kMakeAnew;
        }
        if (!since_) {
            if (burnt) since_ = now_ms;
        } else if (!away_ && now_ms - since_ > kStaysMs) {
            away_ = true;
            return Do::kTakeAway;
        }
        return Do::kNothing;
    }

    bool away() const { return away_; }

private:
    static constexpr float kBurns = 250.0f;  // the game sets a vehicle with less on fire
    static constexpr uint64_t kLaterMs = 1500, kStaysMs = 15000;

    uint64_t since_ = 0;  // 0: it has not blown up
    bool whole_ = false, away_ = false;
};

// Which vehicle this client reports as destroyed (RPC 136): only the one its player drove last, and that once.
class LastDriven {
public:
    // Every frame; id: the vehicle the player drives, -1 while it drives none.
    void drives(int id) {
        if (id >= 0 && id == told_) return;  // still at the wheel of the wreck
        told_ = -1;
        if (id < 0) lets_go();
        now_ = id;
    }
    void lets_go() {  // begins to get out, or dies at the wheel
        if (now_ >= 0) last_ = now_;
    }
    int last() const { return last_; }
    void told() {  // the server knows that last() is lost
        told_ = last_;
        if (now_ == told_) now_ = -1;
        last_ = -1;
    }

private:
    int now_ = -1, last_ = -1, told_ = -1;
};

}  // namespace sampde::vehicles
