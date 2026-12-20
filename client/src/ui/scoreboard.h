#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sampde::overlay {
struct Frame;
}

// The players of the server: a short press of TAB (held, the key stays the game's own). What is typed while it is open
// looks for a name or an id. A double click or Enter tells the server which player was chosen.
namespace sampde::scoreboard {

struct Row {
    int id = 0;
    std::string name;  // CP1251
    uint32_t rgb = 0xFFFFFF;
    int score = 0;
    uint32_t ping = 0;
    bool me = false;
};

// Game thread.
void open();
void close();
bool is_open();
// Where its scroll bar is and how far down the list is (0..1), as last drawn: for the tests.
struct Bar {
    float x = 0, top = 0, bottom = 0, part = 0;
};
Bar bar();
void publish(const std::string& server, std::vector<Row> rows);  // server: its name, CP1251
void take_clicks(std::vector<int>& ids);
bool handle_message(const MSG& msg);  // true: the game must not see it

void draw(const overlay::Frame& f);  // render thread

}  // namespace sampde::scoreboard
