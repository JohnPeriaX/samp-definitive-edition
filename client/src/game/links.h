#pragma once

#include <string>

// A web page the game opens, the menu behind Escape has some, opens outside the game. The browser would be the game's own
// child, and Steam puts its overlay into every one of those: while the browser lives, and Edge stays in the background for
// good, Steam says that the game is still running and starts no second one.
namespace sampde::links {

bool install();

// Explorer opens the address, or starts the program, as after a double click on the desktop: what comes up is Explorer's.
// False when there is no Explorer to ask. `show` as for ShowWindow.
bool open_outside(const std::wstring& what, const std::wstring& arguments = {}, int show = 1);

bool is_page(const std::wstring& address);

}  // namespace sampde::links
