#pragma once

#include <cstdint>

#include "game/pictures.h"
#include "game/runmesh.h"

// What is seen past the walls of a server's interior. SA draws its sky in every interior too: from the colour of the
// top down to that of the horizon, and under it a grey for a place near the ground. This game draws no sky there, and
// all around was black. The colours are the ones the game has for the hour and the weather, SA's own; they shine from a
// great shell around the view, over a server's rooms only. Game thread only.
namespace sampde::roomsky {

void install();
// The actor of the level that lights servers' rooms, when it is to be seen: the shell goes with it. 0: no sky here.
void hang(uintptr_t actor);
void update();               // every step

struct Colour {
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Colour&) const = default;
};
struct Colours {
    Colour top, horizon, below;
    bool operator==(const Colours&) const = default;
};
// now: the game's top and horizon, red, green, blue each; hour: 0 to 24; height: of the view, metres.
Colours colours(const uint16_t* now, float hour, float height, bool foggy);

// The colours from top to bottom, a row for each, and the shell they go on: SA's bands by the slope of the view.
pictures::Picture picture(const Colours& c);
Colour row(const Colours& c, int y);
constexpr int kRows = 256;
runmesh::Mesh shell(float metres);

}  // namespace sampde::roomsky
