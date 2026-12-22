#pragma once

#include <cstddef>
#include <string>
#include <vector>

// What the chat makes of words: commands typed with a Cyrillic layout on, and the names of players in its lines.
namespace sampde::chatwords {

// A character typed behind `before`: what the same key types on a QWERTY keyboard while the word is a command, so that
// ".ьь" becomes "/mm" (the key of "/" types a dot there). 0: it is to stay as it is, as every word behind the command.
wchar_t command_key(const std::wstring& before, wchar_t c);

struct Range {
    size_t from = 0, to = 0;  // bytes, the same: nothing
    bool empty() const { return from >= to; }
};
// The name of a player at this byte of a line. `names`: those on the server; "Name_Surname" is one in any case.
Range name_at(const std::string& line, size_t at, const std::vector<std::string>& names);

}  // namespace sampde::chatwords
