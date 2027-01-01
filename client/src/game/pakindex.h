#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// What this game's paks hold: the full directory index of each .pak in Content/Paks (UE 4.26, pak version 11), read
// from the files themselves on a thread of its own. Of the packages only the textures (T_*), materials (MI_*) and
// meshes (SM_*, BP_*, SKR_*, SK_*) are kept, by name, so that SA-MP's names find this game's own versions of them.
namespace sampde::pakindex {

// Once: reads the paks in the background. folder: where they are, empty: those of the game this runs in.
void start(const std::wstring& folder = {});
bool ready();  // they are read (or reading failed: then nothing is found)
bool wait();   // until they are; false: nobody started it. Not for the game's own threads

// The packages of that name (lower case, no extension), as paths under Content without the extension, e.g.
// "SanAndreas/Textures/txd/T_chit_BC". Empty: none, or not ready.
const std::vector<std::string>& find(const std::string& name);

// The material of a texture: the package MI_<texture>_<dictionary>, else MI_<texture>, as a path under Content; empty:
// there is none. Ours (SampDe/, from our own pak in ~mods) go before San Andreas' world, and that before the rest of
// San Andreas; those of GTA III and Vice City, which the paks hold too, never count.
std::string material(const std::string& dictionary, const std::string& texture);
// The one to draw for a texture as SA-MP names it. samps: the dictionary is one of SA-MP's own archive: some of its
// textures have the name of another picture of SA's. Empty: SA-MP's own picture has to do.
std::string material_for(const std::string& dictionary, const std::string& texture, bool samps);
// The same as `material`, only ours and only for that very dictionary.
std::string our_material(const std::string& dictionary, const std::string& texture);
// A name as a package may have it (what Unreal does not allow in one becomes _), as our pak's are made.
std::string package_name(std::string name);
// This game has a mesh of the model of that name (SM_, BP_, SKR_ or SK_ and the name). Also true while that is not
// known: not read yet, or the paks could not be read.
bool has_mesh(const std::string& model);
// The static mesh SM_<model> of San Andreas (not GTA III's or Vice City's), as a path under Content; empty: none.
std::string mesh_path(const std::string& model);
// Of "/Game/<path>.<name>" that no pak holds: the same with the folder where San Andreas has a package of that name.
// Empty: it is there, or nowhere.
std::string moved(const std::string& object);

// "/Game/<path>.<name>": the object path Unreal loads a package's asset by.
std::string object_path(const std::string& path);

// For tests: names as if a pak held them ("Gameface/Content/X/MI_a.uasset"); then they are ready.
void add_for_test(const std::vector<std::string>& files);

// For tests: the directory index of a pak held in memory (the whole file or its last part, as it ends).
struct Listing {
    std::vector<std::string> files;  // "Gameface/Content/.../T_chit_BC.uasset"
};
bool parse_tail(const uint8_t* data, size_t size, uint64_t file_size, uint64_t data_offset, Listing& out);

}  // namespace sampde::pakindex
