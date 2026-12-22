#pragma once

#include <cstdint>

// This game's own table of models says which mesh a model has and which class of actor shows it. One of its 18919
// entries does not fit itself: the wheel 1082 has a plain mesh, as every wheel, but the class of the tuning parts with
// bones, which takes any mesh for one with bones. The game ends the moment such an object is made. Its story never makes
// one, servers do.
namespace sampde::modeltable {

bool mend();  // every step; -> done, or nothing to do

bool make_plain(uintptr_t info, int model);  // the model's info; -> it lost the class of the parts with bones

}  // namespace sampde::modeltable
