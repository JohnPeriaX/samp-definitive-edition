#pragma once

#include <string>

namespace sampde::log {

// Opens (truncates) the log file. Safe to call once, before any write().
void open(const wchar_t* path);

// printf-style line with a timestamp and thread id; thread-safe, flushed immediately.
void write(const char* fmt, ...);

// UTF-16 -> UTF-8 for logging wide game strings. len < 0 means null-terminated.
std::string utf8(const wchar_t* text, int len = -1);

// The last lines written, for a crash report. False when another thread keeps the log busy.
bool recent(std::string& out);

}  // namespace sampde::log

#define SLOG(...) ::sampde::log::write(__VA_ARGS__)
