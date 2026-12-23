#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace sampde::overlay {
struct Frame;
}

// SA-MP server dialogs (ShowPlayerDialog): message box, input, password, list, tab lists, and the menus of the client
// itself. While one is open it takes the keyboard and the mouse from the game.
namespace sampde::dialog {

enum Style { kMessageBox = 0, kInput = 1, kList = 2, kPassword = 3, kTabList = 4, kTabListHeaders = 5 };

constexpr int kLocal = 0x10000;  // ids from here on are the client's own, the server knows nothing of them

struct Response {
    int id = 0;
    int button = 0;      // 1 = first button, 0 = second button or Esc
    int list_item = -1;  // -1 when the dialog has no list
    std::string text;    // CP1251: the typed text, or the chosen row's first column
};

// Game thread. Strings are in the server code page (CP1251), those of the client's own dialogs in UTF-8; both may hold
// {RRGGBB} codes.
// selected: the row of a list that is chosen at first.
void show(int id, int style, const std::string& title, const std::string& button1, const std::string& button2,
          const std::string& body, int selected = 0);
void hide();
bool is_open();
bool is_local();  // the last one shown is the client's own
int selected();   // the row chosen in it now
// Also true for a moment after an answer: the next dialog of a menu finds the mouse where it was.
bool wants_pointer();
void take_responses(std::vector<Response>& out);

// Game thread, for every message the game takes from its queue. True: the game must not see it.
bool handle_message(const MSG& msg);

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::dialog
