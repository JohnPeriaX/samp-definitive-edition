#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "lang_keys.h"

// The texts of the client itself, in one language at a time. They are written in files, see client/lang and langfiles.h.
namespace sampde::lang {

enum class Id {
#define SAMPDE_TEXT(name) name,
    SAMPDE_TEXTS(SAMPDE_TEXT)
#undef SAMPDE_TEXT
    Count
};
const char* name_of(Id id);  // as it stands in the files

struct With {
    const char* name;  // of a {name} in the text
    std::string text;
};

// UTF-8, from any thread. The pointer stays good when the language changes. Without any file: the name, and the texts
// that belong into it behind it.
const char* tr(Id id);
std::string tr(Id id, std::initializer_list<With> with);

// How the language writes numbers: "1,288.5" in English, "1 288,5" in Russian.
const char* decimal_point();
const char* thousands_mark();

int version();             // another one after every change
std::string tag();         // of the language in use: "ru"
std::u16string letters();  // all that the texts are written with, for the fonts

// --- the files ---

struct Line {
    std::string name, text;
};
using File = std::vector<Line>;

// The lines "name = text". UTF-8; a file that is none is taken as UTF-16 by its mark, or as Windows' own code page.
File parse(std::string_view file);
const std::string* find(const File& file, const char* name);  // null: not there, or empty

// What a translator got wrong, one thing a line; nothing about the lines that are missing.
std::vector<std::string> faults(const File& file, const File& english);
std::vector<std::string> missing(const File& file);

// Uses these files from now on: every text comes from the first one that has it. more: letters shown besides the texts.
void use(const std::string& tag, const std::vector<const File*>& files, const std::string& more = {});

std::wstring wide(std::string_view utf8);
std::string utf8(std::wstring_view wide);

}  // namespace sampde::lang
