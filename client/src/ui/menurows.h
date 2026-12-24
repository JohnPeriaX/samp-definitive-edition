#pragma once

#include <string>
#include <vector>

// Which row of a server's menu is chosen, and what the player's keys do to it: the rules of SA's CMenuSystem (gta_sa.exe
// 0x580800, 0x581990) and of SA-MP's CMenuPool (samp.dll 0.3.7 0x7e60).
namespace sampde::servermenu {

// SA's menu sounds, its AE_FRONTEND_*.
enum Sound { kNoSound = 0, kSelectSound = 1, kBackSound = 2, kHighlightSound = 3 };

struct Keys {  // the game's own controls, as they are now
    bool up = false, down = false;
    bool take = false;   // sprint; in a vehicle the gas, SA has both on one button
    bool leave = false;  // enter or leave a vehicle
};

struct Asks {
    int row = -1;       // tell the server that this row was chosen
    bool left = false;  // or that the menu was left
    bool over = false;  // the menu goes
    int sounds[2] = {};
};

class Rows {
public:
    void set(const std::vector<std::string>& texts, const bool* enabled, bool menu_enabled) {
        texts_ = texts;
        enabled_.assign(enabled, enabled + texts.size());
        menu_enabled_ = menu_enabled;
        count_ = 0;
        for (const std::string& text : texts_) count_ += !text.empty();
        ending_ = false;
        chosen_ = 0;
        while (chosen_ < count_ && !open(chosen_)) ++chosen_;
        if (chosen_ >= count_) chosen_ = 0;
    }
    int chosen() const { return chosen_; }
    int count() const { return count_; }  // SA counts the rows with a text and draws so many from the first on

    // One frame. The game's sounds come whether the row can be taken or not.
    Asks step(const Keys& now) {
        const Keys was = before_;
        before_ = now;
        Asks asks;
        int sounds = 0;
        if (now.leave && !was.leave) asks.sounds[sounds++] = kBackSound;
        if (now.take && !was.take) asks.sounds[sounds++] = kSelectSound;
        if (now.take && !was.take) {
            if (!menu_enabled_) return asks;
            ending_ = true;
            asks.row = chosen_;
            return asks;
        }
        if (now.leave && !was.leave) {
            ending_ = true;
            asks.left = true;
            return asks;
        }
        if (ending_) {
            ending_ = false;
            asks.over = true;
            return asks;
        }
        const int way = now.up && !was.up ? -1 : now.down && !was.down ? 1 : 0;
        if (!way || count_ <= 1) return asks;
        asks.sounds[0] = kHighlightSound;
        for (int i = 0, at = chosen_; i < count_; ++i) {
            at = (at + way + count_) % count_;
            if (!open(at)) continue;
            chosen_ = at;
            break;
        }
        return asks;
    }
    void hold(const Keys& now) { before_ = now; }  // no menu: only what is held already counts later

private:
    bool open(int row) const { return row < static_cast<int>(texts_.size()) && enabled_[static_cast<size_t>(row)] && !texts_[static_cast<size_t>(row)].empty(); }

    std::vector<std::string> texts_;
    std::vector<bool> enabled_;
    bool menu_enabled_ = true, ending_ = false;
    int count_ = 0, chosen_ = 0;
    Keys before_;
};

}  // namespace sampde::servermenu
