#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game/matrules.h"
#include "game/runmesh.h"
#include "ui/signtext.h"
#include "ui/txd.h"

// What SA-MP has and this game has not: the meshes of SA-MP's own objects, the pictures of its own textures, and
// the pictures of object texts. Read on a thread of its own from the original game's files, the texts drawn on others;
// asking for one starts it. Game thread only.
namespace sampde::pictures {

void start();
bool settled();  // the original game's files are open, or there are none
bool is_samps(const std::string& txd);  // a dictionary of SA-MP's own (lower case); false until settled
bool known_model(int id);               // the original's IDE files (SA-MP's too) have that number; true until settled

enum class State { waiting, none, ready };

struct Picture {
    txd::Image image;  // with its smaller levels
    matrules::Through through = matrules::Through::nothing;
};

State mesh(int model, std::shared_ptr<const runmesh::Mesh>& out);
void forget_mesh(int model);  // once read, as it is not wanted: read again when asked
State texture(const std::string& txd, const std::string& name, std::shared_ptr<const Picture>& out);  // lower case
// The same picture made finer, for things one stands right before: up to 512 pixels, with clean edges. That takes a
// while, on threads of its own: the plain one is shown until then. `key` is the caller's; `plain` is needed when it asks
// for the first time. none: it is large enough, or one colour all over.
State finer(const std::string& key, const std::shared_ptr<const Picture>& plain, std::shared_ptr<const Picture>& out);
void forget_finer(const std::string& key);
State text(const signtext::Text& text, std::shared_ptr<const Picture>& out);
std::string key_of(const signtext::Text& text);
// Once Unreal has its own copy (a sign has megabytes): read or drawn again when asked.
void forget_texture(const std::string& txd, const std::string& name);
void forget_text(const signtext::Text& text);

}  // namespace sampde::pictures
