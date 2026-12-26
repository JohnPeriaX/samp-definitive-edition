#pragma once

#include <string>

// Texts of SA-MP servers come as bytes, in the code page of the people they are for. Whoever has a Thai Windows gets them
// as Thai, everybody else as Cyrillic, whatever Windows they have.
namespace sampde::text {

bool servers_are_thai();

std::string utf8_from_server(const std::string& server_text);
std::string to_server(const std::string& utf8_text);
std::wstring widen_server(const std::string& server_text);
std::string utf8(const std::wstring& text);
std::wstring widen_utf8(const char* utf8_text);

}  // namespace sampde::text
