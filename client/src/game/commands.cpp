#include "game/commands.h"

#include <windows.h>
#include <psapi.h>

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "game/car.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/rotation.h"
#include "game/vehicles.h"
#include "lang.h"
#include "log.h"
#include "net/samp.h"
#include "settings.h"
#include "ui/chat.h"
#include "userfiles.h"

namespace sampde::commands {
namespace {

using lang::Id;
using lang::tr;
using settings::Key;

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string trim(const std::string& text) {
    const size_t a = text.find_first_not_of(' '), b = text.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
}

// A whole number, or false.
bool number(const std::string& text, int& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    const long value = strtol(text.c_str(), &end, 10);
    if (*end) return false;
    out = static_cast<int>(value);
    return true;
}

float degrees(float radians) {
    float d = radians * 57.2957795f;
    while (d < 0) d += 360.0f;
    while (d >= 360.0f) d -= 360.0f;
    return d;
}

// Like the heading of a ped: 0 = north, counter-clockwise.
float car_heading(uintptr_t car) {
    const rot::Basis b = rot::to_basis(car::rotation(car));
    return degrees(std::atan2(-b.forward.x, b.forward.y));
}

bool append(const wchar_t* name, const std::string& line) {
    const std::wstring dir = user_dir();
    if (dir.empty()) return false;
    const HANDLE f = CreateFileW((dir + L"\\" + name).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, line.data(), static_cast<DWORD>(line.size()), &written, nullptr) && written == line.size();
    CloseHandle(f);
    return ok;
}

// /save and /rs, in the formats of SA-MP, so the lines go into a game mode as they are.
void save(const std::string& comment, bool raw) {
    const uintptr_t me = ped::local();
    if (!me) {
        chat::say(tr(Id::say_not_in_world));
        return;
    }
    const uintptr_t car = ped::vehicle(me);
    const ped::Vec3 at = car ? car::position(car) : ped::position(me);
    const float angle = car ? car_heading(car) : degrees(ped::heading(me));
    char line[512];
    const wchar_t* file = L"savedpositions.txt";
    Id done = Id::say_saved_on_foot;
    if (raw) {
        snprintf(line, sizeof(line), "%.4f,%.4f,%.4f,%.4f // %s\r\n", at.x, at.y, at.z, angle, comment.c_str());
        file = L"rawpositions.txt";
        done = Id::say_saved_raw;
    } else if (car) {
        int colour1 = -1, colour2 = -1;
        vehicles::colours(vehicles::id_of(car), colour1, colour2);
        snprintf(line, sizeof(line), "AddStaticVehicle(%d,%.4f,%.4f,%.4f,%.4f,%d,%d); // %s\r\n", car::model(car), at.x,
                 at.y, at.z, angle, colour1, colour2, comment.c_str());
        done = Id::say_saved_in_vehicle;
    } else {
        const int skin = mem::field<int16_t>(me, off::kEntityModel);
        snprintf(line, sizeof(line), "AddPlayerClass(%d,%.4f,%.4f,%.4f,%.4f,0,0,0,0,0,0); // %s\r\n", skin, at.x, at.y,
                 at.z, angle, comment.c_str());
    }
    chat::say(tr(append(file, line) ? done : Id::say_save_failed));
}

void quit(net::Session* session) {
    SLOG("commands: /q, the game closes");
    if (session) session->stop();  // the server hears that we leave
    // Like SA-MP: the game ends at once, not the long way of its own exit.
    TerminateProcess(GetCurrentProcess(), 0);
}

// A setting given as a number: shown without one, changed with one. limit: 0 stands for none.
void numeric(const char* command, Key key, const std::string& args, int least, int most, Id name, bool limit = false) {
    const std::string setting = tr(name), from = std::to_string(least), to = std::to_string(most);
    int value = 0;
    if (!number(args, value)) {
        chat::say(tr(limit ? Id::say_limit_now : Id::say_number_now, {{"setting", setting}, {"now", std::to_string(settings::get(key))},
                                                                      {"command", command}, {"least", from}, {"most", to}}));
        return;
    }
    const bool none = limit && value == 0;
    if ((value < least || value > most) && !none) {
        chat::say(tr(limit ? Id::say_limit_wrong : Id::say_number_wrong, {{"setting", setting}, {"least", from}, {"most", to}}));
        return;
    }
    settings::set(key, value);
    chat::say(tr(none ? Id::say_no_limit : Id::say_number_set, {{"setting", setting}, {"now", std::to_string(value)}}));
}

void toggle(Key key, Id on, Id off) { chat::say(tr(settings::toggle(key) ? on : off)); }

}  // namespace

bool run(const std::string& text, net::Session* session) {
    if (text.size() < 2 || text[0] != '/') return false;
    const size_t space = text.find(' ');
    const std::string name = lower(text.substr(1, space == std::string::npos ? std::string::npos : space - 1));
    const std::string args = space == std::string::npos ? std::string() : trim(text.substr(space + 1));

    if (name == "q" || name == "quit") {
        quit(session);
    } else if (name == "save" || name == "rs") {
        save(args, name == "rs");
    } else if (name == "interior") {
        const uintptr_t me = ped::local();
        if (me) chat::say(tr(Id::say_interior, {{"number", std::to_string(ped::area(me))}}));
    } else if (name == "fpslimit") {
        numeric("/fpslimit", Key::FpsLimit, args, 20, 500, Id::setting_fps_limit, true);
    } else if (name == "pagesize") {
        numeric("/pagesize", Key::ChatLines, args, 10, 20, Id::setting_chat_lines);
    } else if (name == "fontsize") {
        numeric("/fontsize", Key::FontStep, args, -3, 5, Id::setting_font_size);
    } else if (name == "timestamp") {
        toggle(Key::Timestamp, Id::say_timestamp_on, Id::say_timestamp_off);
    } else if (name == "nametagstatus") {
        toggle(Key::PausedSign, Id::say_paused_sign_on, Id::say_paused_sign_off);
    } else if (name == "dl") {
        toggle(Key::VehicleLabels, Id::say_vehicle_data_on, Id::say_vehicle_data_off);
    } else if (name == "mem") {
        PROCESS_MEMORY_COUNTERS_EX m = {};
        m.cb = sizeof(m);
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)))
            chat::say(tr(Id::say_memory, {{"all", std::to_string(m.PrivateUsage >> 20)}, {"now", std::to_string(m.WorkingSetSize >> 20)}}));
    } else if (name == "rcon") {
        if (args.empty()) chat::say(tr(Id::say_rcon_usage));
        else if (session) session->send_rcon(args);
    } else if (name == "headmove") {
        toggle(Key::HeadMove, Id::say_heads_on, Id::say_heads_off);
    } else if (name == "ctd") {
        toggle(Key::CameraTarget, Id::say_camera_target_on, Id::say_camera_target_off);
    } else if (name == "audiomsg") {
        toggle(Key::MusicMessages, Id::say_music_on, Id::say_music_off);
    } else if (name == "fpsboost") {
        toggle(Key::FpsBoost, Id::say_fps_boost_on, Id::say_fps_boost_off);
    } else if (name == "testdw") {
        chat::say(tr(Id::say_nothing_yet, {{"command", name}}));
    } else {
        return false;
    }
    return true;
}

}  // namespace sampde::commands
