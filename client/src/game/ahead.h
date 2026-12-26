#pragma once

// More pictures a second, all of them as they were. Before each picture the game's drawing thread waited until the thread
// that talks to the graphics card was through with the picture before, and that one then had nothing to do; now they work at
// the same time. /fpsboost and the settings (F3) switch it.
namespace sampde::ahead {

bool install();

}  // namespace sampde::ahead
