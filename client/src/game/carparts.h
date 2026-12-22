#pragma once

#include <algorithm>
#include <deque>
#include <vector>

// The components (tuning) of one vehicle by the server: what it has, and what the game still has to do for it.
namespace sampde::vehicles {

class Parts {
public:
    struct Step {
        enum class Do : unsigned char {
            kPutOn,
            kTakeOff,
            kRenew,  // taken off and put on at once, as servers do for endless nitro: it stays where it is
        } what;
        int component;
        bool asked = false;  // its model has been asked for
    };

    void said(int component, bool on) {
        std::erase(has_, component);
        if (on) has_.push_back(component);
        // Not when something else of the same place may lie between: only the very last word counts.
        if (on && !steps_.empty() && steps_.back().component == component && steps_.back().what == Step::Do::kTakeOff)
            steps_.back().what = Step::Do::kRenew;
        else if (!on && !steps_.empty() && steps_.back().component == component && steps_.back().what == Step::Do::kRenew)
            steps_.back().what = Step::Do::kTakeOff;
        else
            steps_.push_back({on ? Step::Do::kPutOn : Step::Do::kTakeOff, component});
    }
    void on_a_new_copy() {  // the game has made the vehicle anew, with nothing on it
        steps_.clear();
        for (const int component : has_) steps_.push_back({Step::Do::kPutOn, component});
    }
    std::deque<Step>& steps() { return steps_; }

private:
    std::vector<int> has_;
    std::deque<Step> steps_;
};

}  // namespace sampde::vehicles
