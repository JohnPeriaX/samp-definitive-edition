#pragma once

#include <string>

// Texts of SA-MP servers come as bytes, in the code page of the people they are for, and nothing says which one that is.
// SA-MP shows them in the code page of the player's Windows, so do we: Thai on a Thai one, Lithuanian on a Lithuanian one.
// Many who play on servers in Russian have no Russian Windows, though. Where Windows writes Latin letters the text itself
// tells: a Cyrillic word is made of high bytes alone, a Latin one has plain letters among them. A player may name the
// code page of their servers in samp-de.ini.
namespace sampde::text {

void use_code_page(unsigned code_page);  // at the start, before any text is read; 0: as above
unsigned code_page_of_windows();         // the one for programs that know no Unicode
bool servers_are_thai();
std::u16string letters_of_servers();  // what else than ASCII their texts have, for the fonts
int letters_version();                // another one when a text brought letters which that has not had before

std::string utf8_from_server(const std::string& server_text);
// A server's text in UTF-8, every {RRGGBB} in front of the letter where SA-MP's players see that colour begin. SA-MP colours
// a text while D3DX draws it: each piece drawn takes the codes that come next and one letter (samp.dll R5 0x73bc0). A letter
// with its marks is one piece though, so in Thai and Vietnamese the colours come later than written, and servers there
// write them for that.
std::string as_seen(const std::string& server_text);
std::string to_server(const std::string& utf8_text);
std::wstring widen_server(const std::string& server_text);
std::string utf8(const std::wstring& text);
std::wstring widen_utf8(const char* utf8_text);

// How much the words of a text speak for Cyrillic (above 0) or for another alphabet (below).
int speaks_for_cyrillic(const std::string& server_text);

// The code page of a text on a Windows with that one. lean: what the texts before have spoken for, kept from one to the next.
unsigned code_page_of(const std::string& server_text, unsigned windows, int& lean);

}  // namespace sampde::text
