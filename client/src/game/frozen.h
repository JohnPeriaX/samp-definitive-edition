/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was
 * not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#pragma once

// A player the server has frozen (TogglePlayerControllable) still sends the keys it holds, and in SA-MP everybody else
// sees it walk on the spot. Its packets tell better: the keys of a walk, but no speed and the animation of one who
// stands. A walk begins like that too, for a packet or two. Pure rules, for the tests.
namespace sampde {

class Frozen {
public:
    static constexpr double kNoStart = 0.15;  // seconds: no walk takes as long to begin

    void packet(bool walk_keys, float speed, bool stands, double at) {
        if (!walk_keys || !stands || speed > 0.002f) since_ = -1;
        else if (since_ < 0 || at < since_) since_ = at;
        at_ = at;
    }
    bool now() const { return since_ >= 0 && at_ - since_ >= kNoStart; }

private:
    double since_ = -1, at_ = 0;
};

}  // namespace sampde
