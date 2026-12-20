#pragma once

#include <cstddef>
#include <cstdint>

// Logging for the network code, which is shared by the client DLL and the console
// probe: each host installs its own sink.
namespace sampde::net {

using LogSink = void (*)(const char* line);

void set_log_sink(LogSink sink);
void logf(const char* fmt, ...);

// Hex dumps of every datagram (protocol debugging).
void set_trace(bool on);
bool trace();
void log_hex(const char* what, const uint8_t* data, size_t len);

}  // namespace sampde::net

#define NLOG(...) ::sampde::net::logf(__VA_ARGS__)
