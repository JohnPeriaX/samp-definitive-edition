#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct ImDrawList;
struct ImFont;
struct ImVec2;

// Text from SA-MP servers: legacy-encoded strings with {RRGGBB} colour codes. The client's own texts are UTF-8 with the same codes.
namespace sampde::text {

enum class Coding { Server, Utf8 };

struct Segment {
    uint32_t rgb;      // 0xRRGGBB
    std::string text;  // UTF-8
    bool coded = false;  // its colour is of a {RRGGBB} in the text, not the one given with it
};
using Rich = std::vector<Segment>;

Rich parse(const std::string& text, uint32_t base_rgb, Coding coding = Coding::Server);
// The same for a text of several lines: a colour goes on in the next line.
std::vector<Rich> parse_lines(const std::string& text, uint32_t base_rgb, Coding coding = Coding::Server);
std::string strip_codes(const std::string& text);

std::string utf8_from_server(const std::string& server_text);
std::string to_server(const std::string& utf8_text);
std::string utf8(const std::wstring& text);
std::wstring widen_utf8(const char* utf8_text);
std::wstring widen_server(const std::string& server_text);

float width(ImFont* font, float size, const Rich& text);
std::string plain(const Rich& text);  // the letters alone
// The character of a line this many pixels from its start: its first byte, npos behind the end.
size_t byte_at(ImFont* font, float size, const std::string& utf8_text, float x);

struct Paint {
    float edge = 0;         // pixels of black around the letters, for text straight over the game
    float alpha = 1;
    float base_alpha = 1;   // of the letters before any {RRGGBB}: those after one are solid, as in SA-MP
};
float draw(ImDrawList* list, ImFont* font, float size, const ImVec2& pos, const Rich& text, const Paint& paint = {});

// Breaks a text into lines that are not wider than `width`, at spaces where there are any.
std::vector<Rich> wrap(ImFont* font, float size, const Rich& text, float width);

}  // namespace sampde::text
