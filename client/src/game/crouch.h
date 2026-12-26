#pragma once

namespace sampde::crouch {

// San Andreas crouches when the key goes down (0x540720), the Definitive Edition when it is let go (0x115a1e0). Who
// crouches between two shots does it so that the next one comes sooner: it came later by the whole press, or the
// crouch fell into the next shot.
class Key {
  public:
    // Once per press, also for one that came and went between two frames.
    bool goes_down(bool held, bool let_go) const { return (held || let_go) && !held_; }
    void frame(bool held) { held_ = held; }

  private:
    bool held_ = false;
};

struct Now {
    bool ducking;     // the player crouches
    bool key;         // the crouch key goes down
    bool sprint;      // is held
    bool enter;       // goes down
    int move_state;   // see off::kPedMoveState
};

constexpr int kRuns = 6;

// Whether the player goes down now, or gets up. There, but not here, the keys to sprint and to enter a vehicle get it up
// (0x688007, 0x688025), and who runs does not go down (0x692620).
constexpr bool turns(const Now& n) {
    return n.ducking ? n.key || n.sprint || n.enter : n.key && n.move_state < kRuns;
}

}  // namespace sampde::crouch
