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
#include "log.h"
#include "net/samp.h"
#include "settings.h"
#include "ui/chat.h"
#include "userfiles.h"

namespace sampde::commands {
namespace {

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
        chat::say("Сначала нужно появиться в мире");
        return;
    }
    const uintptr_t car = ped::vehicle(me);
    const ped::Vec3 at = car ? car::position(car) : ped::position(me);
    const float angle = car ? car_heading(car) : degrees(ped::heading(me));
    char line[512];
    const wchar_t* file = L"savedpositions.txt";
    const char* done = "-> Место пешком записано";
    if (raw) {
        snprintf(line, sizeof(line), "%.4f,%.4f,%.4f,%.4f // %s\r\n", at.x, at.y, at.z, angle, comment.c_str());
        file = L"rawpositions.txt";
        done = "-> Координаты записаны";
    } else if (car) {
        int colour1 = -1, colour2 = -1;
        vehicles::colours(vehicles::id_of(car), colour1, colour2);
        snprintf(line, sizeof(line), "AddStaticVehicle(%d,%.4f,%.4f,%.4f,%.4f,%d,%d); // %s\r\n", car::model(car), at.x,
                 at.y, at.z, angle, colour1, colour2, comment.c_str());
        done = "-> Место в машине записано";
    } else {
        const int skin = mem::field<int16_t>(me, off::kEntityModel);
        snprintf(line, sizeof(line), "AddPlayerClass(%d,%.4f,%.4f,%.4f,%.4f,0,0,0,0,0,0); // %s\r\n", skin, at.x, at.y,
                 at.z, angle, comment.c_str());
    }
    if (append(file, line)) chat::say("%s", done);
    else chat::say("Не получилось записать в папку SAMP в документах");
}

void quit(net::Session* session) {
    SLOG("commands: /q, the game closes");
    if (session) session->stop();  // the server hears that we leave
    // Like SA-MP: the game ends at once, not the long way of its own exit.
    TerminateProcess(GetCurrentProcess(), 0);
}

// A setting given as a number: shown without one, changed with one.
void numeric(const char* command, Key key, const std::string& args, int least, int most, const char* what,
             bool zero_allowed = false) {
    int value = 0;
    if (!number(args, value)) {
        chat::say("%s: сейчас %d. Использование: %s %d..%d%s", what, settings::get(key), command, least, most,
                  zero_allowed ? ", 0 - без ограничения" : "");
        return;
    }
    if ((value < least || value > most) && !(zero_allowed && value == 0)) {
        chat::say("%s: нужно число от %d до %d%s", what, least, most, zero_allowed ? " или 0" : "");
        return;
    }
    settings::set(key, value);
    if (zero_allowed && value == 0) chat::say("%s: без ограничения", what);
    else chat::say("%s: %d", what, value);
}

void toggle(Key key, const char* on, const char* off) { chat::say("%s", settings::toggle(key) ? on : off); }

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
        if (me) chat::say("Интерьер: %d", ped::area(me));
    } else if (name == "fpslimit") {
        numeric("/fpslimit", Key::FpsLimit, args, 20, 500, "Ограничение FPS", true);
    } else if (name == "pagesize") {
        numeric("/pagesize", Key::ChatLines, args, 10, 20, "Строк в чате");
    } else if (name == "fontsize") {
        numeric("/fontsize", Key::FontStep, args, -3, 5, "Размер текста");
    } else if (name == "timestamp") {
        toggle(Key::Timestamp, "Время в чате включено", "Время в чате выключено");
    } else if (name == "nametagstatus") {
        toggle(Key::PausedSign, "Песочные часы у свернувших игру включены", "Песочные часы у свернувших игру выключены");
    } else if (name == "dl") {
        toggle(Key::VehicleLabels, "Данные машин включены", "Данные машин выключены");
    } else if (name == "mem") {
        PROCESS_MEMORY_COUNTERS_EX m = {};
        m.cb = sizeof(m);
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)))
            chat::say("Память игры: %llu МБ, в работе %llu МБ", static_cast<unsigned long long>(m.PrivateUsage >> 20),
                      static_cast<unsigned long long>(m.WorkingSetSize >> 20));
    } else if (name == "rcon") {
        if (args.empty()) chat::say("Использование: /rcon команда, например /rcon login пароль");
        else if (session) session->send_rcon(args);
    } else if (name == "headmove" || name == "audiomsg" || name == "logurls" || name == "ctd" || name == "hudscalefix" ||
               name == "testdw") {
        chat::say("/%s здесь пока ничего не делает", name.c_str());
    } else {
        return false;
    }
    return true;
}

}  // namespace sampde::commands
