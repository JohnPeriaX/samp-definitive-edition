#pragma once

#include "net/messages.h"
#include "ui/menurows.h"

namespace sampde::overlay {
struct Frame;
}

// The menus of a server (CreateMenu, ShowMenuForPlayer). SA-MP has SA draw them, with the script commands of its shops;
// in this game those commands do nothing any more, so they are drawn here, in SA's places and sizes.
namespace sampde::servermenu {

// Game thread.
void create(const net::msg::MenuCreate& menu);  // the server sends a menu before it shows it
void show(int id);
void hide(int id);
void clear();  // the session is over
Asks update(const Keys& keys);  // every frame

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::servermenu
