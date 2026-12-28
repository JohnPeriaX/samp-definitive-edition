#pragma once
#include <cstdint>
#include <string>
namespace sampde::vehicleasset {
enum class State { missing, waiting, ready, failed };
void request(int id, const std::string& url, uint32_t size, const std::string& sha256);
State state(int id, std::wstring& path);
bool verify(int id);
void reset();
}
