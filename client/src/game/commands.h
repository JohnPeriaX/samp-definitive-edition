#pragma once

#include <string>

namespace sampde::net {
class Session;
}

// The commands SA-MP's client handles itself: /q, /save, /rs, /interior, /fpslimit, /pagesize, /fontsize, /timestamp,
// /nametagstatus, /dl, /mem, /rcon. Only their names are taken, so the commands of a server are never shadowed.
namespace sampde::commands {

// text: what the player typed, CP1251. true: it was one of them and must not go to the server. Game thread.
bool run(const std::string& text, net::Session* session);

}  // namespace sampde::commands
