#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// What lies at an http or https address, piece by piece as it comes: a file, or a radio station that never ends.
namespace sampde::sound {

// The pieces of an address. Of http and https alone: a server names it.
struct Address {
    bool secure = false;
    std::string host, path;  // path: with the question behind it, "/" at least
    uint16_t port = 0;
};
bool parse(std::string_view url, Address& out);

// The address an answer or a list names, `base` being where that came from: a whole one, "//host/x", "/x", or "x" beside it.
// Empty when it is none of http.
std::string resolve(std::string_view base, std::string_view named);

// The words of an answer: the state (200, 302 …; "ICY 200 OK" too) and the lines behind it.
struct Answer {
    int state = 0;
    std::vector<std::pair<std::string, std::string>> lines;  // the names in small letters
    std::string_view line(std::string_view name) const;
};
bool parse(std::string_view head, Answer& out);

class Download {
public:
    explicit Download(const std::atomic<bool>& stop);  // stop: set by another thread, seen within the network's next answer
    ~Download();
    Download(const Download&) = delete;
    Download& operator=(const Download&) = delete;

    bool open(const std::string& url);  // follows where it is sent on
    size_t read(uint8_t* to, size_t most);  // 0: the end, or stopped
    const Answer& answer() const { return answer_; }
    const std::string& address() const { return address_; }  // where it lies after all
    const std::string& error() const { return error_; }

private:
    struct Http;
    bool open_http(const std::string& url);
    bool open_socket(const Address& address);
    void close();

    const std::atomic<bool>& stop_;
    std::unique_ptr<Http> http_;
    uintptr_t socket_ = ~uintptr_t{0};
    std::string early_;  // of the body, come along with the head
    Answer answer_;
    std::string error_, address_;
};

}  // namespace sampde::sound
