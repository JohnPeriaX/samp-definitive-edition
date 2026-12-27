#pragma once

#include <string>
#include <string_view>
#include <vector>

// The files with the client's texts: one "<language>.txt" for each language in the folder samp-de-lang beside the
// client. Its own languages are built into the client (client/lang), which puts them there. The player can change them,
// add others and choose one; else the client speaks the language of the game, or English where it has no file for that.
namespace sampde::langfiles {

struct Language {
    std::string tag;   // the name of its file: "ru", "pt-BR"
    std::string name;  // what it calls itself: "Русский"
};

// Game thread. dir: the client's folder. Before any text is needed.
void start(const std::wstring& dir);
void game_says(const std::string& tag);  // the language the game is in
void look();                             // now and then: a file saved while the game runs is read again

std::vector<Language> all();          // by their names
std::u16string letters_of_names();    // what those are written with, for the fonts
std::string name_as_the_game();       // of the language the game's own one leads to
std::string chosen();                 // "" = as the game
void choose(const std::string& tag);  // kept in samp-de.ini

// The parts of it, for the tests.
std::string own_copy(std::string_view text);  // what the client writes: with a check sum at the end
bool is_own_copy(std::string_view file);      // still as the client wrote it, any version of it
// The one of these languages for "pt-BR": pt-BR, else pt, else "".
std::string match(const std::string& wanted, const std::vector<std::string>& tags);

}  // namespace sampde::langfiles
