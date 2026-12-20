#pragma once

#include <string>

namespace sampde::net {

// Answer to the server's ID_AUTH_KEY challenge: 40 upper-case hex digits. Servers ship a
// table of 256 ready-made pairs that differs between builds, so the client computes it.
std::string auth_answer(const std::string& challenge);

}  // namespace sampde::net
