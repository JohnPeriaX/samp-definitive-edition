#include "ui/safont.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

#include "log.h"
#include "ui/letterart.h"
#include "ui/letters.h"
#include "ui/overlay.h"

namespace sampde::safont {
namespace {

// --- the game's assets ---------------------------------------------------------------------------

struct Pending {
    uint8_t metrics[2][0xd2] = {};
    std::vector<txd::Image> fonts, hud;
};

std::mutex g_mutex;
std::unique_ptr<Pending> g_pending;  // from the game thread to the render thread
bool g_have_assets = false;          // under g_mutex

// Render thread.
uint8_t g_metrics[2][0xd2] = {};
overlay::Texture g_font_tex[2];  // [0] font2: gothic and menu, [1] font1: subtitles and pricedown
std::map<std::string, overlay::Texture> g_hud;
bool g_ready = false;
bool g_russified = false;  // the widths are of fonts with Cyrillic letters (see russified)

// SA's own DATA\FONTS.DAT, for a PC without the original game: the widths servers have placed their texts by.
constexpr uint8_t kSaWidths[2][0xd2] = {
    {
        12, 11, 12, 28, 28, 31, 28, 7, 13, 13, 30, 26, 10, 13, 11, 17, 15, 10, 16, 16, 15, 16, 15, 17, 16, 15,
        15, 10, 26, 26, 26, 22, 11, 26, 25, 21, 27, 23, 20, 25, 24, 17, 19, 25, 23, 33, 30, 26, 25, 27, 28, 24,
        24, 25, 25, 33, 26, 22, 20, 28, 17, 33, 14, 28, 10, 13, 12, 11, 12, 11, 10, 13, 12, 7, 7, 12, 7, 18,
        12, 12, 13, 12, 10, 12, 8, 13, 13, 19, 17, 13, 13, 21, 18, 37, 11, 37, 26, 26, 26, 26, 31, 21, 23, 23,
        23, 23, 17, 17, 17, 17, 26, 26, 26, 26, 25, 25, 25, 25, 13, 13, 13, 13, 13, 18, 11, 11, 11, 11, 11, 8,
        8, 9, 9, 12, 12, 12, 12, 13, 13, 13, 13, 30, 12, 30, 27, 27, 27, 27, 27, 27, 27, 27, 27, 27, 18, 31,
        26, 26, 28, 24, 24, 28, 28, 9, 23, 28, 24, 30, 27, 29, 25, 29, 26, 26, 27, 27, 29, 36, 30, 29, 26, 31,
        31, 31, 31, 36, 26, 24, 24, 24, 24, 12, 9, 12, 12, 29, 29, 29, 29, 27, 27, 27, 27, 25, 27, 22, 27, 27,
        10, 27,
    },
    {
        15, 10, 17, 22, 22, 34, 26, 9, 12, 12, 22, 23, 12, 17, 12, 15, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
        13, 13, 21, 21, 21, 18, 10, 25, 19, 19, 21, 16, 15, 25, 22, 9, 17, 21, 16, 28, 24, 26, 19, 27, 19, 19,
        18, 21, 24, 33, 24, 21, 22, 12, 15, 12, 10, 21, 10, 20, 19, 15, 20, 20, 14, 20, 19, 9, 9, 19, 9, 27,
        19, 20, 19, 20, 14, 16, 14, 19, 20, 28, 22, 21, 18, 19, 12, 20, 14, 14, 25, 25, 25, 25, 28, 19, 16, 16,
        16, 16, 11, 9, 12, 12, 26, 26, 26, 26, 21, 21, 21, 21, 20, 20, 20, 20, 20, 32, 15, 20, 20, 20, 20, 11,
        9, 11, 11, 20, 20, 20, 20, 19, 19, 19, 19, 24, 19, 18, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 16, 19,
        19, 19, 19, 19, 16, 19, 19, 9, 19, 20, 14, 29, 19, 19, 19, 19, 19, 19, 21, 19, 21, 32, 20, 19, 19, 19,
        19, 19, 19, 29, 19, 19, 19, 19, 19, 9, 9, 9, 9, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 10, 9,
        10, 20,
    },
};

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// --- letters -----------------------------------------------------------------------------------------


int metric_of(int font) { return font == 1 || font == 3 ? 1 : 0; }  // fonts.dat: 0 = gothic/menu, 1 = the others
int texture_of(int font) { return metric_of(font); }

// CFont::FindSubFontCharacter, with the replacement of '_' by a space.
uint16_t sa_glyph(uint8_t c, int font) {
    int i = c < 0x20 ? 0 : c - 0x20;
    if (i == 0x3f) return 0;  // '_'
    if (font < 2) {
        if (i == 0x91) return 0x40;
        return static_cast<uint16_t>(i > 0x9b ? 0 : i);
    }
    if (font == 3) {
        switch (i) {
        case 0x01: return 0xd0;
        case 0x04: return 0x5d;
        case 0x07: return 0xce;
        case 0x08:
        case 0x09: return static_cast<uint16_t>(i + 0x56);
        case 0x0e: return 0xcf;
        case 0x1a: return 0x9a;
        default: break;
        }
    }
    if (i == 0x06) return 0x0a;
    if (i >= 0x10 && i <= 0x19) return static_cast<uint16_t>(i + 0x80);
    if (i == 0x1f) return 0x5b;
    if (i >= 0x21 && i <= 0x3a) return static_cast<uint16_t>(i + 0x7a);
    if (i == 0x3e) return 0x20;
    if (i >= 0x41 && i <= 0x5a) return static_cast<uint16_t>(i + 0x5a);
    if (i >= 0x60 && i <= 0x76) return static_cast<uint16_t>(i + 0x55);
    if (i >= 0x77 && i <= 0x8c) return static_cast<uint16_t>(i + 0x3e);
    if (i == 0x8d || i == 0x8e) return 0xcc;
    if (i == 0x8f) return 0xcd;
    return static_cast<uint16_t>(i < 0xd0 ? i : 0);
}

// SA's fonts have no Cyrillic: such a letter is as wide as a Latin letter of a like shape, unless the widths are those
// of a russified fonts.txd.
// Russian servers write the letters Latin has no twin for with the codes of SA's accented letters, which the
// russified fonts.txd of SA-MP draws as Cyrillic ("RusToGame"): capitals from 0x80, small ones 0x17 further, then
// н and м; А, В... that look Latin stay Latin. Text in plain CP1251 (0xC0 and up) is Cyrillic as it is.
constexpr char16_t kRusToGame[0x30] = {
    u'Б', u'Ф', u'Г', u'Д', u'Ж', u'И', u'Й', u'Л', u'З', u'Ц', u'Щ', u'В', u'П', u'Ч', u'Ш', u'Т',  // 0x80
    u'Ъ', u'Ы', u'Ь', u'Э', u'Ю', u'Я', 0,    u'б', u'ф', u'г', u'д', u'ж', u'и', u'й', u'л', u'з',  // 0x90
    u'ц', u'щ', u'в', u'п', u'ч', u'ш', u'т', u'ъ', u'ы', u'ь', u'э', u'ю', u'я', 0,    u'н', u'м',  // 0xA0
};

// SA draws the menu font (2) through CFont::FindNewCharacter, which gives some codes the glyph of others: 0xEC that of
// 0xAE (н) and 0x96 an М. Servers that write their menu font texts with RusToGame codes use them so. In a text in
// plain CP1251 0xEC stays м.
std::string game_codes(const std::string& raw, int font) {
    if (font != 2) return raw;
    bool game = false;
    for (const char ch : raw) {
        const uint8_t c = static_cast<uint8_t>(ch);
        if (c >= 0x80 && c < 0xb0) {
            game = true;
            break;
        }
    }
    if (!game) return raw;
    std::string out = raw;
    for (char& ch : out)
        if (static_cast<uint8_t>(ch) == 0xec) ch = static_cast<char>(0xae);
    return out;
}

// The Cyrillic letter a byte of a text draw stands for, 0 for none.
uint16_t russian(uint8_t c) {
    if (c >= 0x80 && c < 0xb0) return static_cast<uint16_t>(kRusToGame[c - 0x80]);
    if (c == 0xa8) return 0x401;
    if (c == 0xb8) return 0x451;
    if (c >= 0xc0) return static_cast<uint16_t>(0x410 + (c - 0xc0));
    return 0;
}

// The Latin letters RusToGame writes for the Cyrillic ones that look the same.
char latin_twin(uint16_t u) {
    switch (u) {
    case 0x410: return 'A';
    case 0x401:
    case 0x415: return 'E';
    case 0x41a: return 'K';
    case 0x41c: return 'M';
    case 0x41d: return 'H';
    case 0x41e: return 'O';
    case 0x420: return 'P';
    case 0x421: return 'C';
    case 0x423: return 'Y';
    case 0x425: return 'X';
    case 0x430: return 'a';
    case 0x435:
    case 0x451: return 'e';
    case 0x43a: return 'k';
    case 0x43e: return 'o';
    case 0x440: return 'p';
    case 0x441: return 'c';
    case 0x443: return 'y';
    case 0x445: return 'x';
    default: return 0;
    }
}

// A plain CP1251 Cyrillic byte as RusToGame writes it, for fonts with their own Cyrillic letters. Others stay.
uint8_t rus_to_game(uint8_t c) {
    if (c < 0xc0 && c != 0xa8 && c != 0xb8) return c;
    const uint16_t u = russian(c);
    for (int i = 0; i < 0x30; ++i) {
        if (kRusToGame[i] == u) return static_cast<uint8_t>(0x80 + i);
    }
    const char twin = latin_twin(u);
    return twin ? static_cast<uint8_t>(twin) : c;
}

char latin_like(uint16_t u) {
    static const char upper[] = "ABBFDEW3NNKNMHONPCTYWXUYWWbWbEWR";  // А..Я
    static const char lower[] = "abbrdew3uuknmhonpcmywxuywwbwbewa";  // а..я
    if (u == 0x401) return 'E';
    if (u == 0x451) return 'e';
    if (u >= 0x430 && u < 0x450) return lower[u - 0x430];
    if (u >= 0x410 && u < 0x430) return upper[u - 0x410];
    return 'N';
}

uint32_t with_alpha(uint32_t rgb, uint32_t alpha) { return (rgb & 0x00FFFFFF) | (alpha << 24); }

uint32_t lighter(uint32_t c) {
    uint32_t out = c & 0xFF000000;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t v = std::min<uint32_t>(((c >> shift) & 0xFF) * 3 / 2, 255);
        out |= v << shift;
    }
    return out;
}

// What ~k~~NAME~ shows: the key of SA's default keyboard controls.
const char* key_text(const std::string& action) {
    static const std::map<std::string, const char*> keys = {
        {"PED_FIREWEAPON", "LMB"},         {"PED_FIREWEAPON_ALT", "LCTRL"},  {"PED_LOCK_TARGET", "RMB"},
        {"PED_JUMPING", "LSHIFT"},         {"PED_SPRINT", "SPACE"},          {"PED_DUCK", "C"},
        {"SNEAK_ABOUT", "LALT"},           {"PED_ANSWER_PHONE", "TAB"},      {"PED_CYCLE_WEAPON_RIGHT", "E"},
        {"PED_CYCLE_WEAPON_LEFT", "Q"},    {"PED_LOOKBEHIND", "MMB"},        {"VEHICLE_ENTER_EXIT", "F"},
        {"GO_FORWARD", "W"},               {"GO_BACK", "S"},                 {"GO_LEFT", "A"},
        {"GO_RIGHT", "D"},                 {"VEHICLE_ACCELERATE", "W"},      {"VEHICLE_BRAKE", "S"},
        {"VEHICLE_STEERLEFT", "A"},        {"VEHICLE_STEERRIGHT", "D"},      {"VEHICLE_HANDBRAKE", "SPACE"},
        {"VEHICLE_HORN", "H"},             {"VEHICLE_FIREWEAPON", "LMB"},    {"VEHICLE_FIREWEAPON_ALT", "LCTRL"},
        {"VEHICLE_LOOKLEFT", "Q"},         {"VEHICLE_LOOKRIGHT", "E"},       {"VEHICLE_LOOKBEHIND", "MMB"},
        {"VEHICLE_RADIO_STATION_UP", "4"}, {"VEHICLE_RADIO_STATION_DOWN", "3"}, {"VEHICLE_MOUSELOOK", "RMB"},
        {"TOGGLE_SUBMISSIONS", "2"},       {"CONVERSATION_YES", "Y"},        {"CONVERSATION_NO", "N"},
        {"GROUP_CONTROL_FWD", "G"},        {"GROUP_CONTROL_BWD", "H"},       {"CAMERA_CHANGE_VIEW_ALL_SITUATIONS", "V"},
        {"PED_CENTER_CAMERA_BEHIND_PLAYER", "NUM5"}, {"SHOW_MOUSE_POINTER_TOGGLE", "F11"},
        {"VEHICLE_TURRETLEFT", "NUM4"},    {"VEHICLE_TURRETRIGHT", "NUM6"},  {"VEHICLE_TURRETUP", "NUM8"},
        {"VEHICLE_TURRETDOWN", "NUM2"},    {"VEHICLE_STEERUP", "UP"},        {"VEHICLE_STEERDOWN", "DOWN"},
    };
    auto it = keys.find(action);
    return it != keys.end() ? it->second : nullptr;
}

// The signs on SA's two sheets of letters, and where each is in the 32 x 20 units of its letter, measured on the game's
// own fonts.txd. Two fonts share a sheet, and the second one takes most of its signs from the first one's part. Some
// codes show another sign than their own: "|" is a "°" there, "^" and "@" an upside down "!", "{" a "?", "*" the second
// font's "&", and the gothic letters' and the menu font's "]" a star. What is not here SA does not draw at all ("[" of
// those two). The faces of this game have signs of their own shape and height, pricedown an infinity sign for "<" and
// a ":" low on the line like a "=": so the signs are put into SA's places.
struct Sign {
    uint8_t glyph, face;  // SA's glyph, and the font whose face has it
    char16_t letter;
    float x0, y0, x1, y1;
};
constexpr Sign kGothicSigns[] = {
    {0x01, 2, u'!', 2.2f, 5.2f, 8.1f, 15.3f}, {0x02, 2, u'"', 4.0f, 1.5f, 11.8f, 6.8f},
    {0x04, 2, u'$', 1.5f, 3.2f, 23.4f, 17.8f}, {0x05, 2, u'%', 2.0f, 4.8f, 28.5f, 15.6f},
    {0x07, 2, u'\'', 3.5f, 0.7f, 6.9f, 6.3f}, {0x08, 2, u'(', 2.5f, 4.8f, 10.7f, 15.6f},
    {0x09, 2, u')', 2.0f, 4.8f, 10.0f, 15.6f}, {0x0a, 2, u'&', 2.2f, 5.2f, 28.0f, 15.3f},
    {0x0b, 2, u'+', 3.0f, 3.7f, 24.5f, 15.3f}, {0x0c, 2, u',', 3.2f, 12.2f, 9.1f, 17.9f},
    {0x0d, 2, u'-', 2.0f, 9.0f, 10.2f, 11.1f}, {0x0e, 2, u'.', 1.2f, 13.8f, 5.2f, 15.3f},
    {0x0f, 2, u'/', 3.0f, 4.8f, 14.0f, 15.6f}, {0x1a, 2, u':', 3.2f, 6.9f, 9.1f, 15.3f},
    {0x1b, 2, u';', 2.2f, 6.9f, 8.1f, 17.9f}, {0x1c, 2, u'<', 3.0f, 4.2f, 24.4f, 14.6f},
    {0x1d, 2, u'=', 2.5f, 6.9f, 24.5f, 12.0f}, {0x1e, 2, u'>', 3.0f, 4.3f, 24.4f, 14.4f},
    {0x20, 2, u'\u00a1', 1.2f, 6.8f, 7.1f, 16.9f}, {0x3c, 2, u'\\', 2.7f, 4.8f, 14.0f, 15.6f},
    {0x3d, 3, u'*', 1.0f, 1.9f, 31.0f, 16.4f}, {0x3e, 2, u'\u00a1', 3.3f, 5.2f, 9.1f, 15.3f},
    {0x5b, 2, u'?', 2.0f, 5.2f, 18.3f, 15.3f}, {0x5c, 2, u'\u00b0', 1.0f, 4.7f, 16.3f, 10.5f},
};
constexpr Sign kSubtitleSigns[] = {
    {0x01, 1, u'!', 2.0f, 4.2f, 9.1f, 15.6f}, {0x02, 1, u'"', 0.9f, 3.1f, 15.3f, 7.7f},
    {0x03, 1, u'#', 2.0f, 3.1f, 21.4f, 15.3f}, {0x04, 1, u'$', 1.0f, 2.8f, 20.1f, 18.0f},
    {0x05, 1, u'%', 0.0f, 3.1f, 31.5f, 16.7f}, {0x06, 1, u'&', 0.9f, 3.8f, 24.2f, 15.6f},
    {0x07, 1, u'\'', 1.0f, 3.1f, 7.8f, 7.7f}, {0x08, 1, u'(', 2.0f, 4.1f, 11.1f, 18.1f},
    {0x09, 1, u')', 2.0f, 4.1f, 10.9f, 18.3f}, {0x0a, 3, u'&', 0.0f, 3.5f, 22.6f, 16.3f},
    {0x0b, 1, u'+', 2.0f, 4.9f, 20.0f, 14.2f}, {0x0c, 1, u',', 2.0f, 11.8f, 10.5f, 17.2f},
    {0x0d, 1, u'-', 1.9f, 10.0f, 12.3f, 13.0f}, {0x0e, 1, u'.', 1.3f, 11.6f, 9.1f, 15.6f},
    {0x0f, 1, u'/', 1.0f, 3.7f, 14.0f, 18.5f}, {0x1a, 1, u':', 3.0f, 7.4f, 10.2f, 15.6f},
    {0x1b, 1, u';', 2.0f, 7.4f, 10.5f, 17.4f}, {0x1c, 1, u'<', 3.0f, 5.1f, 21.0f, 14.2f},
    {0x1d, 1, u'=', 3.0f, 6.8f, 21.0f, 12.6f}, {0x1e, 1, u'>', 3.0f, 4.9f, 21.0f, 14.2f},
    {0x1f, 1, u'?', 0.9f, 3.8f, 15.3f, 15.4f}, {0x20, 3, u'\u00a1', 0.0f, 3.7f, 8.1f, 16.5f},
    {0x3b, 1, u'[', 3.1f, 4.2f, 12.2f, 18.0f}, {0x3c, 1, u'\\', 0.9f, 3.7f, 13.3f, 18.5f},
    {0x3d, 1, u']', 3.0f, 4.2f, 11.3f, 18.0f}, {0x3e, 1, u'\u00a1', 4.1f, 4.4f, 11.1f, 15.8f},
    {0x40, 1, u'`', 0.6f, 4.2f, 7.9f, 6.8f}, {0x5b, 3, u'?', 1.0f, 3.7f, 19.1f, 16.3f},
    {0x5c, 3, u'\u00b0', 3.0f, 3.1f, 12.2f, 7.8f}, {0x5d, 3, u'$', 0.0f, 2.6f, 18.1f, 17.4f},
    {0x5e, 3, u'(', 0.0f, 0.4f, 13.2f, 20.0f}, {0x5f, 3, u')', 0.0f, 0.4f, 13.2f, 20.0f},
    {0x9a, 3, u':', 4.1f, 6.3f, 12.2f, 14.2f}, {0xce, 3, u'\'', 1.0f, 0.0f, 9.1f, 4.6f},
    {0xcf, 3, u'.', 0.0f, 12.8f, 8.1f, 15.8f},
};

const Sign* sign_of(int font, uint16_t glyph) {
    const auto look = [&](const auto& table) -> const Sign* {
        for (const Sign& s : table)
            if (s.glyph == glyph) return &s;
        return nullptr;
    };
    return metric_of(font) == 0 ? look(kGothicSigns) : look(kSubtitleSigns);
}

struct Glyph {
    uint16_t sa = 0;      // SA's glyph: its width, and its picture where the face lacks the letter; 0 and 0xd0 are blanks
    uint16_t letter = 0;  // UTF-16 in this game's face, 0 for none
    int face = 0;         // the font whose face has it
    const Sign* sign = nullptr;  // its place, when it is no letter or digit
};

uint16_t capital_of(uint16_t u) {
    if ((u >= 'a' && u <= 'z') || (u >= 0x430 && u < 0x450)) return static_cast<uint16_t>(u - 0x20);
    return u == 0x451 ? 0x401 : u;
}

Glyph glyph_of(char letter, int font) {
    const uint8_t c = static_cast<uint8_t>(letter);
    Glyph g;
    g.letter = russian(c);
    if (!g.letter && font == 2 && c == 0x96) g.letter = u'М';
    if (g.letter) {  // as wide as in the russified fonts, else as a Latin letter of a like shape
        g.sa = g_russified ? sa_glyph(rus_to_game(c), font) : sa_glyph(static_cast<uint8_t>(latin_like(g.letter)), font);
    } else {
        g.sa = sa_glyph(c, font);
        g.letter = c > 0x20 && c < 0x7f && c != '_' ? c : 0;
    }
    g.face = font;
    if (font >= 2) g.letter = capital_of(g.letter);  // SA's menu and pricedown fonts have capitals only
    if (g.letter && g.letter < 0x80 && !std::isalnum(g.letter)) {
        g.sign = sign_of(font, g.sa);
        if (g.sign) {
            g.letter = g.sign->letter;
            g.face = g.sign->face;
        } else if (font != 0 || g.letter != '?') {  // the gothic face has a "?" of its own; SA's sheet has none
            g.letter = 0;
        }
    }
    return g;
}

// --- CFont: the lines --------------------------------------------------------------------------------
// GetCharacterSize, GetStringWidth, ParseToken and ProcessCurrentString of the game, rule by rule: servers have
// placed their texts and boxes by what these do, oddities included.

float advance(const Style& s, uint16_t sa) {
    // 208 letters, then the width of the missing ones and the one of all letters when they are not proportional.
    const uint8_t w = g_metrics[metric_of(s.font)][s.proportional ? std::min<uint16_t>(sa, 0xd1) : 0xd1];
    return (static_cast<float>(w) + static_cast<float>(s.outline)) * s.scale_x;
}

float letter_width(const Style& s, char letter) { return advance(s, glyph_of(letter, s.font).sa); }

enum class Symbol : uint8_t { None, Up, Down, Left, Right, Other };

struct Token {
    size_t next = 0;  // where the text goes on
    char tag = 0;     // a colour code: the next line starts with the last one again
    Symbol symbol = Symbol::None;
    bool new_line = false;
};

// The ~code~ that opens at `at`. Only its first letter counts. One without its end takes the rest of the text.
Token token_at(const std::string& t, size_t at) {
    Token k;
    size_t c = at + 1;
    const char code = c < t.size() ? t[c] : '\0';
    switch (code) {
    case '<': k.symbol = Symbol::Left; break;
    case '>': k.symbol = Symbol::Right; break;
    case 'U':
    case 'u': k.symbol = Symbol::Up; break;
    case 'D':
    case 'd': k.symbol = Symbol::Down; break;
    case 'N':
    case 'n': k.new_line = true; break;
    default:
        if (code && strchr("AaCcJjKkMmOoQqTtVvXx", code)) k.symbol = Symbol::Other;  // buttons of a console's pad
        else if (code && strchr("BbGgHhPpRrSsWwYyl", code)) k.tag = code;
        break;
    }
    while (c < t.size() && t[c] != '~') ++c;
    k.next = std::min(c + 1, t.size());
    return k;
}

// The width from `at` to the next space or, behind letters, the next code.
float word_width(const std::string& t, size_t at, const Style& s) {
    float width = 0;
    bool codes = false, letters = false;
    while (at < t.size() && t[at] != ' ') {
        if (t[at] != '~') {
            width += letter_width(s, t[at++]);
            letters = true;
            continue;
        }
        if (codes || letters) break;
        const size_t close = t.find('~', at + 1);
        at = close == std::string::npos ? t.size() : close + 1;
        codes = at < t.size() && t[at] == '~';
    }
    return width;
}

struct Line {
    std::string text;  // with its codes
    float x = 0;       // of its first letter
};

std::vector<Line> break_lines(std::string t, float x, const Style& s) {
    std::vector<Line> lines;
    const bool centre = s.align == kCentre, right = s.align == kRight;
    const float limit = centre ? s.wrap : right ? x - s.wrap : s.wrap;
    const float from = centre || right ? 0.0f : x;
    size_t at = 0, start = 0;
    float width = from;
    bool first = true;  // a word that does not fit goes to the next line, unless it is the first of its own
    char tag = 0;
    for (int guard = 0; at < t.size() && guard < 4000 && lines.size() < 256; ++guard) {
        const float total = width + word_width(t, at, s);
        const size_t code_at = at;
        Token code;
        if (t[at] == '~') {
            code = token_at(t, at);
            at = code.next;
            if (code.tag) tag = code.tag;
        }
        if ((total <= limit || first) && !code.new_line) {
            width = total;
            while (at < t.size() && t[at] != ' ' && t[at] != '~') ++at;
            if (at < t.size()) {
                if (t[at] == ' ') {
                    ++at;
                    width += letter_width(s, ' ');
                }
                first = false;
                continue;
            }
            lines.push_back({t.substr(start), centre ? x - width / 2 : right ? x - width : x});
            break;
        }
        if (code.symbol != Symbol::None) at = code_at;
        const size_t end = code.new_line ? code_at : at;
        lines.push_back({t.substr(start, end - start),
                         centre ? x - width / 2 : right ? x - (width - letter_width(s, ' ')) : x});
        if (tag) {
            t = std::string("~") + tag + "~" + t.substr(at);
            at = 0;
        }
        start = at;
        width = from;
        first = true;
        tag = 0;
    }
    return lines;  // a text that ends with a space has no last line: the game leaves it out as well
}

// ~k~~PED_JUMPING~ becomes the key's name before anything else.
std::string with_keys(const std::string& text) {
    std::string out;
    size_t at = 0;
    while (true) {
        const size_t open = text.find("~k~~", at);
        const size_t close = open == std::string::npos ? open : text.find('~', open + 4);
        if (close == std::string::npos) break;
        out.append(text, at, open - at);
        const std::string action = text.substr(open + 4, close - open - 4);
        const char* key = key_text(action);
        out += key ? key : action.c_str();
        at = close + 1;
    }
    out.append(text, at, std::string::npos);
    return out;
}

float line_height(const Style& s) { return 18.0f * s.scale_y; }  // CFont::GetHeight: 32 × scale / 2 + 2 × scale

// --- CFont: the letters ------------------------------------------------------------------------------

void draw_symbol(ImDrawList* dl, Symbol symbol, float x, float y, float size, uint32_t alpha) {
    const float l = x, r = x + size, t = y, b = y + size, mx = x + size / 2, my = y + size / 2;
    const uint32_t col = with_alpha(0xFFFFFFFF, alpha);
    switch (symbol) {
    case Symbol::Up: dl->AddTriangleFilled(ImVec2(l, b), ImVec2(mx, t), ImVec2(r, b), col); break;
    case Symbol::Down: dl->AddTriangleFilled(ImVec2(l, t), ImVec2(r, t), ImVec2(mx, b), col); break;
    case Symbol::Left: dl->AddTriangleFilled(ImVec2(l, my), ImVec2(r, t), ImVec2(r, b), col); break;
    case Symbol::Right: dl->AddTriangleFilled(ImVec2(l, t), ImVec2(r, my), ImVec2(l, b), col); break;
    default: break;  // the PC game has no pictures of the others
    }
}

// The colour behind a ~code~.
uint32_t coloured(uint32_t colour, char tag) {
    if (tag != 'l') tag = static_cast<char>(std::tolower(static_cast<unsigned char>(tag)));
    if (tag == 'h') return lighter(colour);
    const uint32_t rgb = token_colour(tag);
    return rgb ? with_alpha(rgb, colour >> 24) : colour;
}

// The colour the next line starts with.
uint32_t colour_after(const std::string& text, uint32_t colour) {
    for (size_t at = text.find('~'); at < text.size(); at = text.find('~', at)) {
        const Token code = token_at(text, at);
        if (code.symbol == Symbol::None && code.tag) colour = coloured(colour, code.tag);
        at = code.next;
    }
    return colour;
}

// Where SA's E sits in the 20 units of its line, measured on its fonts: its top and its bottom. The faces of this
// game are scaled and set so their E covers the same; an E, as pricedown's H stands taller than its other capitals.
constexpr float kLetterTop[4] = {3.16f, 4.21f, 5.26f, 3.68f};
constexpr float kLetterBottom[4] = {17.89f, 15.26f, 15.26f, 16.32f};

// Across, a letter of the face takes SA's width of it, so a text keeps SA's layout and SA's letters' proportions;
// within limits around the face's usual scale, so a letter SA draws far wider (Bank Gothic's 1) keeps its shape, set
// in the middle. The usual scale: SA's width over the face's of its letters and digits, the median. Render thread.
struct FaceScale {
    int of = 0;       // letters::generation()
    float usual = 0;  // SA's units for a height of the face
};
FaceScale g_face_scale[4];

float usual_scale(int font) {
    FaceScale& known = g_face_scale[font];
    if (known.of == letters::generation()) return known.usual;
    std::vector<float> ratios;
    for (const char c : std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789")) {
        const Glyph g = glyph_of(c, font);
        const letters::Shape* drawn = letters::shape(font, g.letter);
        const uint8_t w = g_metrics[metric_of(font)][std::min<uint16_t>(g.sa, 0xd1)];
        if (drawn && w) ratios.push_back(static_cast<float>(w) / drawn->advance);
    }
    std::sort(ratios.begin(), ratios.end());
    known = {letters::generation(), ratios.empty() ? 0.0f : ratios[ratios.size() / 2]};
    return known.usual;
}

// A face as a line of some height needs it.
struct Drawn {
    float usual = 0;  // see FaceScale
    float k = 0;      // pixels for a height of the face; 0: the face cannot be used

    Drawn(int font, float scale_y) {
        const letters::Shape* e = letters::shape(font, 'E');
        if (!e || !e->visible()) return;
        usual = usual_scale(font);
        if (usual > 0) k = (kLetterBottom[font] - kLetterTop[font]) * scale_y / (e->y1 - e->y0);
    }
};

// One line as RenderFontBuffer draws it, with this game's faces of SA's fonts; SA's own picture of a letter the face
// has not got. A shade, the edge or the shadow, keeps its colour; else the codes change it. The edge (more than 0): only
// that.
void draw_line(ImDrawList* dl, const std::string& text, float x, float y, const Style& s, uint32_t colour, bool shade,
               float edge_x, float edge_y) {
    const bool edge = edge_x > 0 || edge_y > 0;
    ImTextureID tex = reinterpret_cast<ImTextureID>(g_font_tex[texture_of(s.font)].view);
    const int font = std::clamp(s.font, 0, 3);
    std::optional<Drawn> faces[4];
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    for (size_t at = 0; at < text.size();) {
        if (text[at] == '~') {
            const Token code = token_at(text, at);
            at = code.next;
            if (code.symbol != Symbol::None) {
                const float size = 17.0f * s.scale_y;
                if (!edge) draw_symbol(dl, code.symbol, x, y + 2.0f * s.scale_y, size, colour >> 24);
                x += size + static_cast<float>(s.outline);
            } else if (!shade && code.tag) {
                colour = coloured(colour, code.tag);
            }
            continue;
        }
        const Glyph g = glyph_of(text[at++], font);
        const float left = x;
        x += advance(s, g.sa);
        // The game leaves out a letter whose corner is off the screen: of a text at y -1 only the shadow is seen.
        if (g.sa == 0 || g.sa == 0xd0 || !(colour >> 24)) continue;
        if (left < -edge_x || left > screen.x + edge_x || y < -edge_y || y > screen.y + edge_y) continue;
        if (!faces[g.face]) faces[g.face].emplace(g.face, s.scale_y);
        const Drawn& d = *faces[g.face];
        const letters::Shape* drawn = d.k != 0 && g.letter ? letters::shape(g.face, g.letter) : nullptr;
        if (drawn && drawn->visible() && g.sign) {
            const Sign& place = *g.sign;
            const float kx = (place.x1 - place.x0) * s.scale_x / (drawn->x1 - drawn->x0);
            const float ky = (place.y1 - place.y0) * s.scale_y / (drawn->y1 - drawn->y0);
            letters::draw(dl, g.face, g.letter, left + place.x0 * s.scale_x - drawn->x0 * kx,
                          y + place.y1 * s.scale_y + drawn->y0 * ky, kx, ky, colour, edge_x, edge_y);
            continue;
        }
        if (drawn) {
            const float width = g_metrics[metric_of(s.font)][std::min<uint16_t>(g.sa, 0xd1)];  // of the letter, proportional
            const float across = std::clamp(width / drawn->advance, d.usual * 0.75f, d.usual * 1.35f);
            const float x0 = left + (width - drawn->advance * across) * 0.5f * s.scale_x;
            letters::draw(dl, g.face, g.letter, x0, y + kLetterBottom[g.face] * s.scale_y, across * s.scale_x, d.k, colour,
                          edge_x, edge_y);
            continue;
        }
        if (!tex || g.sa >= 0xd0) continue;
        const float u0 = static_cast<float>(g.sa & 15) * 0.0625f;
        const float v0 = static_cast<float>(g.sa >> 4) / 12.8f;
        const bool low = g.sa >= 0xc0;  // the last rows of the sub fonts are shorter
        const auto put = [&](float to_x, float to_y) {
            dl->AddImage(tex, ImVec2(left + to_x, y + to_y), ImVec2(left + to_x + 32.0f * s.scale_x, y + to_y + (low ? 16.0f : 20.0f) * s.scale_y),
                         ImVec2(u0, v0 + 0.0021f), ImVec2(u0 + 0.0615f, v0 + (low ? 0.063125f : 0.076025f)), colour);
        };
        if (!edge) put(0, 0);
        else
            for (int i = 0; i < 9; ++i)
                if (i != 4) put(static_cast<float>(i % 3 - 1) * edge_x, static_cast<float>(i / 3 - 1) * edge_y);
    }
}

// CFont::GetTextRect. Its sides may be the wrong way round: servers draw bars to the left of the text with a text
// size smaller than the x.
Rect text_rect(size_t lines, float x, float y, const Style& s) {
    Rect r;
    if (s.align == kCentre) {
        r.x0 = x - s.wrap / 2 - s.margin_x;
        r.x1 = x + s.wrap / 2 + s.margin_x;
    } else if (s.align == kRight) {
        r.x0 = s.wrap - s.margin_x;
        r.x1 = x + s.margin_x;
    } else {
        r.x0 = x - s.margin_x;
        r.x1 = s.wrap + s.margin_x;
    }
    r.y0 = y - s.margin_y;
    r.y1 = y + s.margin_y + line_height(s) * static_cast<float>(lines);
    if (r.x1 < r.x0) std::swap(r.x0, r.x1);
    if (r.y1 < r.y0) std::swap(r.y0, r.y1);
    return r;
}

}  // namespace

void set_assets(const uint8_t (&metrics)[2][0xd2], std::vector<txd::Image> fonts, std::vector<txd::Image> hud) {
    auto p = std::make_unique<Pending>();
    memcpy(p->metrics, metrics, sizeof(p->metrics));
    p->fonts = std::move(fonts);
    p->hud = std::move(hud);
    std::lock_guard<std::mutex> lock(g_mutex);
    g_pending = std::move(p);
    g_have_assets = true;
}

bool have_assets() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_have_assets;
}

bool parse_metrics(const uint8_t* data, size_t size, uint8_t (&out)[2][0xd2]) {
    memset(out, 0, sizeof(out));
    std::string section;
    int font = -1, at = 0;
    for (size_t pos = 0; pos < size;) {
        size_t end = pos;
        while (end < size && data[end] != '\n') ++end;
        std::string line(reinterpret_cast<const char*>(data + pos), end - pos);
        pos = end + 1;
        line = line.substr(0, line.find('#'));
        const size_t open = line.find('[');
        if (open != std::string::npos) {
            const size_t close = line.find(']', open);
            section = line.substr(open + 1, close == std::string::npos ? std::string::npos : close - open - 1);
            at = 0;
            continue;
        }
        for (const char* p = line.c_str();;) {
            char* next = nullptr;
            const long v = strtol(p, &next, 10);
            if (next == p) break;
            p = next;
            if (section == "FONT_ID") font = static_cast<int>(v);
            if (font < 0 || font > 1) continue;
            const uint8_t value = static_cast<uint8_t>(std::clamp<long>(v, 0, 255));
            if (section == "PROP" && at < 208) out[font][at++] = value;
            if (section == "UNPROP") out[font][0xd1] = value;
            if (section == "REPLACEMENT_SPACE_CHAR") out[font][0xd0] = value;
        }
    }
    return out[0][33] && out[1][33];
}

void original_metrics(uint8_t (&out)[2][0xd2]) { memcpy(out, kSaWidths, sizeof(out)); }

bool russified(const uint8_t (&metrics)[2][0xd2]) {
    for (const auto& font : metrics) {
        if (font[0x60] != font[0x61] || font[0x60] != font[0x62] || font[0x60] != font[0x63]) return true;
    }
    return false;
}

bool ready() {
    std::unique_ptr<Pending> p;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        p = std::move(g_pending);
    }
    if (p) {
        memcpy(g_metrics, p->metrics, sizeof(g_metrics));
        for (auto& t : g_font_tex) overlay::free_texture(t);
        for (const txd::Image& image : p->fonts) {
            const std::string name = lower(image.name);
            const int slot = name == "font2" ? 0 : name == "font1" ? 1 : -1;
            if (slot >= 0) g_font_tex[slot] = overlay::create_texture(image, true);
        }
        for (auto& [name, t] : g_hud) overlay::free_texture(t);
        g_hud.clear();
        for (const txd::Image& image : p->hud) {
            overlay::Texture t = overlay::create_texture(image, true);
            if (t.view) g_hud[lower(image.name)] = t;
        }
        g_ready = g_font_tex[0].view && g_font_tex[1].view;
        g_russified = russified(g_metrics);
        for (FaceScale& f : g_face_scale) f = FaceScale{};
        SLOG("safont: fonts %s (%dx%d), %zu hud sprites, %s widths", g_ready ? "ready" : "missing", g_font_tex[1].width,
             g_font_tex[1].height, g_hud.size(), g_russified ? "russified" : "SA's");
    }
    return g_ready;
}

uint32_t token_colour(char letter) {
    switch (letter) {
    case 'r': return IM_COL32(180, 25, 29, 255);
    case 'g': return IM_COL32(54, 104, 44, 255);
    case 'b': return IM_COL32(50, 60, 127, 255);
    case 'y': return IM_COL32(226, 192, 99, 255);
    case 'p': return IM_COL32(168, 110, 252, 255);
    case 's':
    case 'w': return IM_COL32(225, 225, 225, 255);
    case 'l': return IM_COL32(0, 0, 0, 255);
    default: return 0;
    }
}

Rect measure(float x, float y, const std::string& text, const Style& s) {
    if (!g_ready) return Rect{x, y, x, y};
    return text_rect(break_lines(with_keys(game_codes(text, s.font)), x, s).size(), x, y, s);
}

float width(const std::string& text, const Style& s) {
    if (!g_ready) return 0;
    const std::string t = with_keys(game_codes(text, s.font));
    float sum = 0;
    for (size_t at = 0; at < t.size();) {
        if (t[at] == '~') at = token_at(t, at).next;
        else sum += letter_width(s, t[at++]);
    }
    return sum;
}

void Queue::take_room(ImDrawList* dl, size_t length) {
    // CFont::PrintString: 48 bytes of its state, the letters and their end, in steps of four.
    constexpr size_t kBuffer = 512, kState = 48;
    if (bytes_ + length >= kBuffer - kState - 4) flush(dl);
    bytes_ += (kState + length + 1 + 3) & ~size_t{3};
}

void Queue::add(ImDrawList* dl, Run run) {
    take_room(dl, run.text.size());
    runs_.push_back(std::move(run));
}

void Queue::flush(ImDrawList* dl) {
    for (const Run& r : runs_) draw_line(dl, r.text, r.x, r.y, r.style, r.colour, r.shade, r.edge_x, r.edge_y);
    runs_.clear();
    bytes_ = 0;
}

void Queue::text(ImDrawList* dl, float x, float y, const std::string& raw, const Style& s) {
    if (!g_ready || raw.empty() || raw[0] == '*') return;
    const std::vector<Line> lines = break_lines(with_keys(game_codes(raw, s.font)), x, s);
    if (s.box && (s.box_colour >> 24)) {
        const Rect r = text_rect(lines.size(), x, y, s);
        dl->AddRectFilled(ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), s.box_colour);
    }
    if (texture_ != texture_of(s.font)) flush(dl);
    texture_ = texture_of(s.font);
    uint32_t colour = s.colour;
    for (const Line& line : lines) {
        if (s.outline != 0) {
            // CFont prints the line eight times round its place. Here that is one picture, but it takes as much room.
            for (int i = 0; i < 7; ++i) take_room(dl, line.text.size());
            const uint32_t strong = with_alpha(s.back_colour, letters::edge_alpha(s.back_colour >> 24));
            add(dl, {line.text, line.x, y, s, strong, true, std::fabs(s.outline_x), std::fabs(s.outline_y)});
        } else if (s.shadow_x != 0 || s.shadow_y != 0) {
            add(dl, {line.text, line.x + s.shadow_x, y + s.shadow_y, s, s.back_colour, true, 0, 0});
        }
        add(dl, {line.text, line.x, y, s, colour, false, 0, 0});
        colour = colour_after(line.text, colour);
        y += line_height(s);
    }
}

void* hud_sprite(const std::string& name) {
    auto it = g_hud.find(lower(name));
    return it != g_hud.end() ? it->second.view : nullptr;
}

}  // namespace sampde::safont
