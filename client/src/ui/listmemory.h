#pragma once

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace sampde::dialog {

// The row a list of the server was left at. Servers show the same menu again after every answer, and SA-MP starts each
// time at the first row. A server may also use one number for all of its lists: the title and the rows tell them apart.
class ListMemory {
  public:
    struct List {
        int id = 0, style = 0;
        std::string title;              // without colour codes
        std::vector<std::string> rows;  // the first column of each, without the header
    };

    void left_at(const List& list, int row) {
        if (row < 0 || row >= count(list)) return;
        const auto old = find(list);
        if (old != kept_.end()) kept_.erase(old);
        if (kept_.size() >= kMost) kept_.erase(kept_.begin());
        kept_.push_back({list.id, list.style, list.title, list.rows[static_cast<size_t>(row)], row, count(list)});
    }

    // Where it starts now.
    int row_of(const List& list) const {
        const auto e = std::find_if(kept_.begin(), kept_.end(), [&list](const Entry& k) { return k.is(list); });
        const int now = count(list);
        if (e == kept_.end() || now == 0) return 0;
        if (e->row < now && list.rows[static_cast<size_t>(e->row)] == e->text) return e->row;
        // Something came or went before it.
        if (std::count(list.rows.begin(), list.rows.end(), e->text) == 1)
            return static_cast<int>(std::find(list.rows.begin(), list.rows.end(), e->text) - list.rows.begin());
        // It reads otherwise now, "engine: off", or it has just been taken out: the place stays.
        return std::abs(now - e->count) <= 1 ? std::min(e->row, now - 1) : 0;
    }

  private:
    static constexpr size_t kMost = 64;
    struct Entry {
        int id, style;
        std::string title, text;  // text: of the row
        int row, count;

        bool is(const List& list) const { return id == list.id && style == list.style && title == list.title; }
    };

    static int count(const List& list) { return static_cast<int>(list.rows.size()); }
    std::vector<Entry>::iterator find(const List& list) {
        return std::find_if(kept_.begin(), kept_.end(), [&list](const Entry& k) { return k.is(list); });
    }

    std::vector<Entry> kept_;  // the newest last
};

}  // namespace sampde::dialog
