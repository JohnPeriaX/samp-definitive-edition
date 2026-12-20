#pragma once

#include <cstdint>

// The debug log, samp-de.debug.log: everything of the normal log plus what the client does in detail (RPCs and
// packets in and out, the game's script commands it runs) and once a second how the network and the game
// loop are doing. Times are the PC's clock, so the logs of two copies of the game can be laid side by side.
// Thread-safe. Off when [debug] log=0 in samp-de.ini.
namespace sampde::debuglog {

void open(const wchar_t* path);
bool enabled();
void line(const char* fmt, ...);
void text(const char* line);  // a finished line, for the normal log
void flush();

// How often the game loop's parts ran, written once a second by tick().
enum class Counter : int { GameFrame, Draw, Scripts, RemotePed, RemoteVehicle, Count };
void count(Counter c);
void tick();  // game thread, every frame

}  // namespace sampde::debuglog

#define DLOG(...)                                                              \
    do {                                                                       \
        if (::sampde::debuglog::enabled()) ::sampde::debuglog::line(__VA_ARGS__); \
    } while (0)
