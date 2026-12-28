#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/pictures.h"
#include "game/rotation.h"
#include "game/runmesh.h"
#include "game/ue.h"
#include "net/messages.h"

// SetObjectMaterial on this game's objects: SA-MP names a texture of SA (a dictionary and a texture), this game has
// a material of its own for each of them (MI_<texture>, with its normal map and roughness, under the ColorMult tint
// SA's material colours became), and meshes whose material slots are SA's materials in the opposite order, a few
// models remade. So the server's texture becomes this game's material of that name in the slot of that material,
// tinted by the server's colour; a texture only SA-MP has, or a text, becomes a texture made here. Game thread only.
namespace sampde::materials {

// Reads, in the background, which texture each material of SA's models has (from the original game when this PC
// has one): the slot of a material is then found by its name.
void start();

// waiting: files are still being read, try again; not_ready: the actor has no mesh, try again, but not for ever.
enum class Result { done, waiting, not_ready, failed };

// The server's materials and texts of an object, by index, on the actor that draws it.
Result apply(uintptr_t actor, int model, const std::map<int, net::msg::ObjectMaterial>& materials);

// SA draws some of its models from both sides: one stands in a shed and sees its walls. This game's materials of most of
// them are seen from the front only, and the shed was not there from within. An object of such a model gets their
// two-sided kind, in every slot the server has no material of its own in. After apply().
void from_both_sides(uintptr_t actor, int model);

// How far what the actor draws is seen, centimetres.
void seen_up_to(uintptr_t actor, float centimetres);

// An object of SA-MP's own (a model this game has not): its mesh is hung on the actor of an object of the game,
// whose own mesh is hidden, with this game's materials where it has the textures. Called again when the actor or
// the server's materials change.
struct Own {
    ue::Ref actor, mesh, root;
    std::vector<ue::Ref> parts;  // of an actor of several: those hidden for it
    uint64_t pushed = 0;  // its sections with a text, moved out a little (see apply_own)
    uint64_t shown = 0;   // its sections that are drawn at all
    bool sign_glass_hidden = false;
};
// How high each of the object's own axes (SA's x, y and z) points in the world, from its matrix: which of its texts lie
// on a floor.
struct Facing {
    float x = 0, y = 0, z = 1;
};
// pickup: the actor is one of this game's pickups (BP_Pickup_SanAndreas), which turns its PickupMesh: the mesh goes on
// that one, which is hidden instead of the root.
// land: a piece of land the server took away and put back itself, where this game's own ground is a part of another mesh
// and stays. Both in one plane flickered: of a big piece only what the server changed is drawn, a little above.
enum class Place { object, pickup, land };
Result apply_own(uintptr_t actor, int model, const std::map<int, net::msg::ObjectMaterial>& materials, float distance, Own& own,
                 Facing facing = {}, Place place = Place::object, int text_sort = -1);
// Takes it off the actor again, if that is still there: the game may have another use for it.
void take_off(Own& own);

// Pictures this game has not are shown as SA had them first and made finer meanwhile (pictures::finer). Every frame.
void refine();

// Some of these models have a texture that moves over them: snow falls, water flows, lights blink (rwmodel::Slide). Every
// frame, with the game's time in seconds.
void slide(double seconds);

// The size of what one of this game's pickups shows (its PickupMesh, and SA-MP's mesh on it), in the world: this game
// makes it twice as big as SA (BP_Pickup_Base: PickupMesh RelativeScale3D 2). False: no such part.
bool pickup_size(uintptr_t actor, float scale);

// Whether this game's mesh of a model (the one on the actor) is SA's in shape: where the two boxes around them are
// more than a few centimetres apart, an object of it is drawn with SA's mesh (apply_own), as SA-MP's maps were made
// on that one. Asked once per model. parts: this game draws it with an actor of several parts (its trees, plants, tags
// and car parts), which stays as it is until the server changes how it looks: only SA's mesh has the materials it means.
enum class Geometry { waiting, same, differs, parts };
Geometry geometry(uintptr_t actor, int model);
bool known_to_differ(int model);  // without looking: false as long as geometry() has not told

// An object worn by a ped (SetPlayerAttachedObject): a mesh on a bone of the ped's skeleton, this game's mesh of the
// model where it has one, else the original's with its textures. Called again when the ped's actor changes.
struct Worn {
    ue::Ref actor, mesh;
};
struct Wearing {
    int model = 0;
    std::string bone;  // in this game's skeletons, e.g. "Head"
    rot::Worn place;   // on the bone
};
Result wear(uintptr_t actor, const Wearing& what, Worn& worn);
void take_off(Worn& worn);
bool put(Worn& worn, const rot::Worn& place);                            // elsewhere on its bone
// What this game holds in a hand because the body has no such socket for it goes on that bone instead.
void hang_elsewhere(uintptr_t body, uintptr_t thing, const char* socket, const char* bone, const rot::Worn& place);
bool where(const Worn& worn, rot::Quat& turn, float (&centimetres)[3]);  // in Unreal's world

// A material of its own on a component's first slot: `parent` with other textures, by the names of its parameters.
// 0: it cannot be made.
uintptr_t dress(uintptr_t component, uintptr_t parent, const std::vector<std::pair<const char*, uintptr_t>>& textures);

// A mesh behind everything that shines by itself in the colours of a picture, whatever the light is. It is hung on an
// actor and goes with it, but stands at a place of its own (Unreal's centimetres).
struct Backdrop {
    ue::Ref mesh, paint;
};
bool hang(uintptr_t actor, const runmesh::Mesh& mesh, const float (&at)[3], Backdrop& out);
bool shine(Backdrop& what, const pictures::Picture& picture, float brightness);
void take_off(Backdrop& what);

// The slots (their names lower case, as the mesh has them) that SA's material `index` of a model is in, from the
// textures of the model's materials in the original (per geometry, "" for one without): those named after its texture
// (MI_<texture>, maybe with the dictionary or a colour after it); else by place among the materials and slots no name
// ties together, textured ones with this game's own slots and those without a texture with its colour slots
// (MI_Color_<RRGGBBAA>), in turned round order, as this game turned the order round.
std::vector<int> slots_for(const std::vector<std::vector<std::string>>& textures, int index, const std::vector<std::string>& slots);

}  // namespace sampde::materials
