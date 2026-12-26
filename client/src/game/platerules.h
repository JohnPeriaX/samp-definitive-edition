#pragma once

#include <string>

// What a number plate says, from the server's text, and how that goes on a plate of this game.
namespace sampde::plates {

constexpr char kNobodys[] = "XYZSR998";  // SA-MP's: of a vehicle whose number the server has not told

// This game writes a plate with quads of its letters A..Z and 0..9 side by side, each a cell of one picture (8 in a row,
// 5 rows), in the middle of the plate.
constexpr float kLetterWide = 0.1172f, kLetterHigh = 0.1992f;  // of the picture, and as much of the plate's scale
constexpr float kBlankWide = 0.09f;

struct Line {
    std::wstring text;
    bool games = false;  // this game has all of its letters
    float squeeze = 1;   // of their width, so that they fit on the plate
    // Otherwise: the letters of this game whose cells they take in a picture made here, and what is in the cells of
    // A, B, C ... (platetext::draw).
    std::wstring stand_ins, letters;
};
Line line_of(const std::string& server_text);  // CP1251

}  // namespace sampde::plates
