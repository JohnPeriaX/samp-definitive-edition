#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game/runmesh.h"
#include "ui/signtext.h"

// What SA-MP has and this game has not: the meshes of SA-MP's own objects, the pictures of its own textures, and
// the pictures of object texts. Read and made on a thread of its own from the original game's files; asking for one
// starts it. Game thread only.
namespace sampde::pictures {

void start();
bool settled();  // the original game's files are open, or there are none
bool is_samps(const std::string& txd);  // a dictionary of SA-MP's own (lower case); false until settled
bool known_model(int id);               // the original's IDE files (SA-MP's too) have that number; true until settled

enum class State { waiting, none, ready };

struct Picture {
    std::vector<uint8_t> png;
    bool alpha = false;  // has pixels that are not solid
    int width = 0, height = 0;
};

State mesh(int model, std::shared_ptr<const runmesh::Mesh>& out);
void forget_mesh(int model);  // once read, as it is not wanted: read again when asked
State texture(const std::string& txd, const std::string& name, std::shared_ptr<const Picture>& out);  // lower case
State text(const signtext::Text& text, std::shared_ptr<const Picture>& out);
std::string key_of(const signtext::Text& text);

}  // namespace sampde::pictures
