#pragma once

#include <windows.h>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// A .pak of Unreal's (UE 4.26, version 11) read directly: its index, and its files, whole or in part, unpacked with the
// game's own Oodle. Reading works from any thread, also from several at once.
namespace sampde::gamepak {

using Bytes = std::vector<uint8_t>;

class Pak {
public:
    // The .pak, and the game's oo2core_8_win64.dll its files are packed with.
    Pak(std::wstring path, std::wstring oodle) : path_(std::move(path)), oodle_path_(std::move(oodle)) {}
    Pak(const Pak&) = delete;
    Pak& operator=(const Pak&) = delete;
    ~Pak();

    std::string open();  // empty: open; else what is wrong

    // Files go by their whole names, "Gameface/Content/...", in upper or lower case. Empty: read; else what is wrong.
    bool has(const std::string& name) const { return entry_of(name) >= 0; }
    std::string read(const std::string& name, Bytes& out) const;
    // `size` bytes from `from` on, fewer where the file ends earlier. Only the blocks they are in are unpacked.
    std::string read(const std::string& name, uint64_t from, uint64_t size, Bytes& out) const;

    // The 20 bytes the .pak says of its index: another index, another number.
    static bool index_hash(const std::wstring& path, uint8_t (&out)[20]);

private:
    using Unpack = int64_t (*)(const uint8_t*, int64_t, uint8_t*, int64_t, int, int, int, void*, int64_t, void*, void*,
                               void*, int64_t, int);
    int32_t entry_of(const std::string& name) const;
    bool read_at(uint64_t offset, uint64_t size, Bytes& out) const;
    std::string load_oodle();

    std::wstring path_, oodle_path_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
    HMODULE oodle_ = nullptr;
    Unpack unpack_ = nullptr;
    std::string no_oodle_;                 // why there is none
    std::array<std::string, 6> methods_;  // by the number an entry has; 0: not compressed
    Bytes entries_;
    std::vector<std::pair<uint64_t, int32_t>> files_;  // the hash of each name and where its entry is, in order
};

}  // namespace sampde::gamepak
