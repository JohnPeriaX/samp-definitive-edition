#pragma once

#include <string>

// Texts of SA-MP servers come as bytes, in the code page of the people they are for. Whoever has a Thai Windows gets them
// as Thai, everybody else as Cyrillic, whatever Windows they have. A player of other servers names their code page in
// samp-de.ini.
namespace sampde::text {

void use_code_page(unsigned code_page);  // at the start, before any text is read; 0: as above
bool servers_are_thai();
std::u16string letters_of_servers();  // what else than ASCII the code page has, for the fonts

std::string utf8_from_server(const std::string& server_text);
std::string to_server(const std::string& utf8_text);
std::wstring widen_server(const std::string& server_text);
std::string utf8(const std::wstring& text);
std::wstring widen_utf8(const char* utf8_text);

}  // namespace sampde::text
