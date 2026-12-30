#pragma once

#include <cstdint>

// This game's own table of models says which mesh a model has and which class of actor shows it. Some of its 18919 entries
// are wrong, which its story never notices and servers do:
// - The wheel 1082 has a plain mesh, as every wheel, but the class of the tuning parts with bones, which takes any mesh for
//   one with bones. The game ends the moment such an object is made.
// - 67 models, most of them rocks of the desert, name their mesh in a folder it is no longer in. The game finds nothing to
//   show and goes on: an object of them is solid and cannot be seen.
namespace sampde::modeltable {

bool mend();  // every step, a part at a time; -> done, or nothing to do

// Both take a model's info, -> something was wrong and is right now.
bool make_plain(uintptr_t info, int model);  // it had the class of the parts with bones
bool find_mesh(uintptr_t info, int model);   // its mesh is in another folder

}  // namespace sampde::modeltable
