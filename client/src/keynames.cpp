#include "keynames.h"

#include <map>

namespace sampde::keynames {

const char* of(const std::string& action) {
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
    const auto it = keys.find(action);
    return it != keys.end() ? it->second : nullptr;
}

std::string insert(const std::string& text) {
    std::string out;
    size_t at = 0;
    while (true) {
        const size_t open = text.find("~k~~", at);
        const size_t close = open == std::string::npos ? open : text.find('~', open + 4);
        if (close == std::string::npos) break;
        const char* key = of(text.substr(open + 4, close - open - 4));
        out.append(text, at, (key ? open : close + 1) - at);
        if (key) out += key;
        at = close + 1;
    }
    out.append(text, at, std::string::npos);
    return out;
}

}  // namespace sampde::keynames
