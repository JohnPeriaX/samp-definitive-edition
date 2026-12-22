#pragma once

#include <cstdint>
#include <vector>

#include "game/ped.h"

// Players do not get stuck in each other. The others stand where their owners' computers have them, whatever is there
// here, and each pulled back to that place they hold a player between them like a wall.
//  - Two others never push each other: their places come from the server.
//  - The local player bumps into the others as always, but where that keeps it from walking on, or where it stands inside
//    one (a spawn), it goes through those around it until it is out again.
// Nor do they have to stay near each other, as the game's own two players do.
// Nothing of it is sent: the server gets the player's own place as before. Game thread only.
namespace sampde::crowd {

struct Body {
    uintptr_t ped = 0;
    ped::Vec3 at;
};

// Whom the local player goes through now.
class Passing {
public:
    // on_foot and walks: it is on foot, and the player holds a direction.
    void update(uint64_t now_ms, const ped::Vec3& me, bool on_foot, bool walks, const std::vector<Body>& others);
    bool holds(uintptr_t ped) const;
    size_t count() const { return through_.size(); }

private:
    struct Through {
        uintptr_t ped;
        uint64_t near_ms;  // when it was last close
    };
    std::vector<Through> through_;
    ped::Vec3 from_;         // the player has not got away from here
    uint64_t from_ms_ = 0;   // since then, with a direction held
};

bool install();
void update(bool in_world);  // every frame among the scripts, after the players

}  // namespace sampde::crowd
