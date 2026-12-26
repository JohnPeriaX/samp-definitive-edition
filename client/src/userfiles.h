#pragma once

#include <string>

namespace sampde {

// The folder where SA-MP keeps what the player saves, Documents\GTA San Andreas User Files\SAMP, or a folder in it.
// Made when it is missing; empty when that does not work.
std::wstring user_dir(const wchar_t* inside = L"");
std::wstring gallery_dir();  // beside it: San Andreas's folder for the pictures of the player's camera

}  // namespace sampde
