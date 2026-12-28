#include "game/vehicleasset.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "config.h"
#include "log.h"
#include "sound/download.h"

namespace sampde::vehicleasset {
namespace {
struct Job { State status = State::waiting; std::wstring path; std::string hash; uint32_t size = 0; };
std::mutex mutex;
std::map<int, std::shared_ptr<Job>> jobs;
std::atomic<bool> stop{false};
std::atomic<uint64_t> download_serial{0};

bool digest(const std::wstring& path, uint32_t size, const std::string& expected) {
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD object_size = 0, written = 0; std::vector<uint8_t> object; uint8_t sum[32] = {};
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
        BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size), &written, 0) >= 0;
    if (ok) { object.resize(object_size); ok = BCryptCreateHash(alg, &hash, object.data(), object_size, nullptr, 0, 0) >= 0; }
    std::ifstream f(std::filesystem::path(path), std::ios::binary); uint64_t total = 0; char buf[65536];
    while (ok && f) { f.read(buf, sizeof(buf)); const auto n = f.gcount(); if (!n) break; total += n;
        if (total > size || BCryptHashData(hash, reinterpret_cast<PUCHAR>(buf), static_cast<ULONG>(n), 0) < 0) ok = false; }
    if (!f.eof()) ok = false;
    if (ok) ok = total == size && BCryptFinishHash(hash, sum, sizeof(sum), 0) >= 0;
    if (hash) BCryptDestroyHash(hash); if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    static const char hex[] = "0123456789abcdef"; std::string actual;
    for (auto b : sum) { actual += hex[b >> 4]; actual += hex[b & 15]; }
    return ok && actual == expected;
}
void run(int id, std::string url, uint32_t size, std::string sha, std::shared_ptr<Job> job) {
    wchar_t folder[MAX_PATH] = {}; const DWORD n = GetModuleFileNameW(nullptr, folder, MAX_PATH);
    bool ok = n && n < MAX_PATH;
    std::filesystem::path path;
    if (ok) {
        path = std::filesystem::path(folder).parent_path() / L"samp-de-asset-cache";
        std::error_code ec; std::filesystem::create_directories(path, ec); ok = !ec;
        path /= std::wstring(sha.begin(), sha.end()) + L".pak";
    }
    if (ok && !digest(path.wstring(), size, sha)) {
        const auto temp = path.wstring() + L"." + std::to_wstring(id) + L"." +
            std::to_wstring(download_serial.fetch_add(1, std::memory_order_relaxed)) + L".part";
        sound::Download download(stop); ok = download.open(url);
        std::ofstream out(std::filesystem::path(temp), std::ios::binary | std::ios::trunc);
        ok = ok && out.good(); uint64_t total = 0; uint8_t data[65536];
        while (ok) { const size_t got = download.read(data, sizeof(data)); if (!got) break; total += got;
            if (total > size) { ok = false; break; } out.write(reinterpret_cast<const char*>(data), got); ok = out.good(); }
        out.close(); ok = ok && total == size && digest(temp, size, sha);
        if (ok) ok = MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok) DeleteFileW(temp.c_str());
    }
    { std::lock_guard<std::mutex> lock(mutex); job->path = path.wstring(); job->status = ok ? State::ready : State::failed; }
    SLOG("vehicle asset: model %d download %s", id, ok ? "verified" : "failed");
}
}
void request(int id, const std::string& url, uint32_t size, const std::string& hash) {
    if (size == 0 || size > 512u * 1024 * 1024 || hash.size() != 64 || url.size() > 512 ||
        !std::all_of(hash.begin(), hash.end(), [](unsigned char c) { return std::isxdigit(c) != 0; })) return;
    std::string address = url;
    const std::string marker = "{server}";
    const size_t position = address.find(marker);
    if (position != std::string::npos) {
        std::string host = config().host;
        if (host.empty() || host.find_first_of("/\\@?# \t\r\n") != std::string::npos ||
            address.find(marker, position + marker.size()) != std::string::npos) return;
        if (host.find(':') != std::string::npos && host.front() != '[') host = "[" + host + "]";
        address.replace(position, marker.size(), host);
    }
    std::string sha = hash; std::transform(sha.begin(), sha.end(), sha.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::lock_guard<std::mutex> lock(mutex);
    auto previous = jobs.find(id);
    if (previous != jobs.end() && previous->second->hash == sha && previous->second->size == size &&
        previous->second->status != State::failed) return;
    if (previous == jobs.end() && jobs.size() >= 8) return;
    auto job = std::make_shared<Job>(); job->hash = sha; job->size = size; jobs[id] = job;
    std::thread(run, id, address, size, sha, job).detach();
}
void reset() {
    std::lock_guard<std::mutex> lock(mutex);
    jobs.clear();
}
bool verify(int id) {
    std::shared_ptr<Job> job;
    std::wstring path;
    std::string hash;
    uint32_t size = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = jobs.find(id);
        if (it == jobs.end() || it->second->status != State::ready) return false;
        job = it->second;
        path = job->path;
        hash = job->hash;
        size = job->size;
    }
    if (digest(path, size, hash)) return true;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = jobs.find(id);
        if (it != jobs.end() && it->second == job) job->status = State::failed;
    }
    SLOG("vehicle asset: model %d cached file failed verification", id);
    return false;
}
State state(int id, std::wstring& path) {
    std::lock_guard<std::mutex> lock(mutex); auto it = jobs.find(id);
    if (it == jobs.end()) return State::missing;
    path = it->second->path; return it->second->status;
}
}
