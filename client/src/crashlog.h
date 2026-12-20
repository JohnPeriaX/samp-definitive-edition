#pragma once

#include <windows.h>

#include <string>

// Reports of crashes. An access violation and the like in the game or in our DLL is written down as
// samp-de-crashes\crash-<time>-<process>.txt next to the logs: what failed and where, the call stack with the
// names of our functions, the registers, the session and the last lines of the log. A crash that no code of ours
// catches also leaves a minidump (.dmp) for the debugger. The exception then goes its usual way.
namespace sampde::crashlog {

void install(HMODULE exe, HMODULE self, const std::wstring& dir);

void set_state(const std::string& text);  // a line about the session for the reports, UTF-8; any thread
bool take_report(std::string& name);      // a report was written since the last call: its file, UTF-8

}  // namespace sampde::crashlog
