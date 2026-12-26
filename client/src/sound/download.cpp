#include "sound/download.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <cstring>

namespace sampde::sound {
namespace {

constexpr wchar_t kAgent[] = L"SA-MP/0.3";  // what samp.dll tells the servers of its music
constexpr int kWaitMs = 10000;
constexpr size_t kMostHead = 16 * 1024;
constexpr int kMostTurns = 5;

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view trimmed(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
    return text;
}

// The address goes into a request as it is: nothing in it may end the line or begin another.
std::string escaped(std::string_view path) {
    static constexpr char kDigits[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : path) {
        const uint8_t b = static_cast<uint8_t>(c);
        if (b > ' ' && b < 0x7F) out += c;
        else out += '%', out += kDigits[b >> 4], out += kDigits[b & 15];
    }
    return out;
}

bool host_letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || std::strchr("-._[:]", c);
}

std::wstring wide(std::string_view text) {
    std::wstring out;
    for (const char c : text) out += static_cast<wchar_t>(static_cast<unsigned char>(c));
    return out;
}

}  // namespace

bool parse(std::string_view url, Address& out) {
    out = Address();
    if (std::any_of(url.begin(), url.end(), [](char c) { return static_cast<uint8_t>(c) < ' ' || c == 0x7F; })) return false;
    const size_t colon = url.find("://");
    if (colon == std::string_view::npos) return false;
    const std::string scheme = lower(url.substr(0, colon));
    if (scheme != "http" && scheme != "https") return false;
    out.secure = scheme == "https";
    url.remove_prefix(colon + 3);
    if (const size_t fragment = url.find('#'); fragment != std::string_view::npos) url = url.substr(0, fragment);
    const size_t slash = url.find_first_of("/?");
    std::string_view place = url.substr(0, slash);
    out.path = slash == std::string_view::npos ? "/" : (url[slash] == '?' ? "/" : "") + escaped(url.substr(slash));
    if (const size_t at = place.rfind('@'); at != std::string_view::npos) place.remove_prefix(at + 1);
    out.port = out.secure ? 443 : 80;
    const size_t bracket = place.rfind(']'), port = place.rfind(':');
    if (port != std::string_view::npos && (bracket == std::string_view::npos || port > bracket)) {
        const std::string_view digits = place.substr(port + 1);
        int number = 0;
        const auto read = std::from_chars(digits.data(), digits.data() + digits.size(), number);
        if (read.ec != std::errc() || read.ptr != digits.data() + digits.size() || number <= 0 || number > 65535) return false;
        out.port = static_cast<uint16_t>(number);
        place = place.substr(0, port);
    }
    out.host = std::string(place);
    return !out.host.empty() && std::all_of(out.host.begin(), out.host.end(), host_letter);
}

std::string resolve(std::string_view base, std::string_view named) {
    Address a;
    if (const size_t colon = named.find(':'); colon != std::string_view::npos && colon < named.find_first_of("/?#"))
        return parse(named, a) ? std::string(named) : std::string();  // whole, or of another kind (mms:, C:)
    if (named.empty() || !parse(base, a)) return {};
    const std::string scheme = a.secure ? "https:" : "http:";
    if (named.substr(0, 2) == "//") return scheme + std::string(named);
    std::string root = scheme + "//" + a.host;
    if (a.port != (a.secure ? 443 : 80)) root += ":" + std::to_string(a.port);
    if (named[0] == '/') return root + std::string(named);
    const std::string path = a.path.substr(0, a.path.find('?'));
    if (named[0] == '?') return root + path + std::string(named);
    // Beside it; "./" and "../" as they are meant.
    std::string folder = path.substr(0, path.rfind('/') + 1);
    while (named.substr(0, 2) == "./" || named.substr(0, 3) == "../") {
        const bool up = named[1] == '.';
        named.remove_prefix(up ? 3 : 2);
        if (up && folder.size() > 1) folder.erase(folder.rfind('/', folder.size() - 2) + 1);
    }
    return root + folder + std::string(named);
}

std::string_view Answer::line(std::string_view name) const {
    for (const auto& [key, value] : lines)
        if (key == name) return value;
    return {};
}

bool parse(std::string_view head, Answer& out) {
    out = Answer();
    size_t end = head.find('\n');
    const std::string_view first = head.substr(0, end);
    const size_t space = first.find(' ');
    if (space == std::string_view::npos || (first.substr(0, 5) != "HTTP/" && first.substr(0, 3) != "ICY")) return false;
    out.state = std::atoi(std::string(first.substr(space + 1, 3)).c_str());
    while (end != std::string_view::npos) {
        head.remove_prefix(end + 1);
        end = head.find('\n');
        const std::string_view line = trimmed(head.substr(0, end));
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos || !colon) continue;
        out.lines.emplace_back(lower(trimmed(line.substr(0, colon))), std::string(trimmed(line.substr(colon + 1))));
    }
    return out.state > 0;
}

struct Download::Http {
    HINTERNET session = nullptr, connection = nullptr, request = nullptr;
    ~Http() {
        for (HINTERNET h : {request, connection, session})
            if (h) WinHttpCloseHandle(h);
    }
};

Download::Download(const std::atomic<bool>& stop) : stop_(stop) {}

Download::~Download() { close(); }

void Download::close() {
    http_.reset();
    if (socket_ != ~uintptr_t{0}) closesocket(static_cast<SOCKET>(socket_));
    socket_ = ~uintptr_t{0};
    early_.clear();
}

bool Download::open_http(const std::string& url) {
    Address a;
    if (!parse(url, a)) {
        error_ = "no http address";
        return false;
    }
    auto h = std::make_unique<Http>();
    const auto failed = [&](const char* what) {
        const DWORD code = GetLastError();
        error_ = std::string(what) + " " + std::to_string(code);
        // SHOUTcast answers "ICY 200 OK", which is no HTTP for Windows.
        return code == ERROR_WINHTTP_INVALID_SERVER_RESPONSE && !a.secure && open_socket(a);
    };
    h->session = WinHttpOpen(kAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h->session) return failed("no session");
    WinHttpSetTimeouts(h->session, kWaitMs, kWaitMs, kWaitMs, kWaitMs);
    std::wstring host = wide(a.host);
    if (host.size() > 2 && host.front() == L'[') host = host.substr(1, host.size() - 2);
    h->connection = WinHttpConnect(h->session, host.c_str(), a.port, 0);
    if (!h->connection) return failed("no connection");
    h->request = WinHttpOpenRequest(h->connection, L"GET", wide(a.path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                    a.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!h->request) return failed("no request");
    // Sent on: by our own hand, or SHOUTcast behind another address is not seen for what it is.
    DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(h->request, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof(never));
    // Whoever is asked gets nothing of the player's: no sign-in of Windows, no cookies.
    DWORD none = WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(h->request, WINHTTP_OPTION_DISABLE_FEATURE, &none, sizeof(none));
    static constexpr wchar_t kLines[] = L"Icy-MetaData: 1\r\n";
    if (!WinHttpSendRequest(h->request, kLines, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) return failed("not sent");
    if (!WinHttpReceiveResponse(h->request, nullptr)) return failed("no answer");
    DWORD bytes = 0;
    WinHttpQueryHeaders(h->request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &bytes, WINHTTP_NO_HEADER_INDEX);
    std::wstring head(bytes / sizeof(wchar_t) + 1, L'\0');
    if (!WinHttpQueryHeaders(h->request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, head.data(), &bytes, WINHTTP_NO_HEADER_INDEX))
        return failed("no head");
    std::string text;
    for (size_t i = 0; i < bytes / sizeof(wchar_t); ++i) text += static_cast<char>(head[i] < 256 ? head[i] : L'?');
    if (!parse(text, answer_)) {
        error_ = "an answer that is no HTTP";
        return false;
    }
    http_ = std::move(h);
    return true;
}

bool Download::open_socket(const Address& a) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) return false;
    addrinfo hints = {}, *found = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(a.host.c_str(), std::to_string(a.port).c_str(), &hints, &found)) {
        error_ = "no such host";
        return false;
    }
    SOCKET s = INVALID_SOCKET;
    for (const addrinfo* i = found; i && s == INVALID_SOCKET && !stop_; i = i->ai_next) {
        s = socket(i->ai_family, i->ai_socktype, i->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        u_long on = 1, off = 0;
        ioctlsocket(s, FIONBIO, &on);
        connect(s, i->ai_addr, static_cast<int>(i->ai_addrlen));
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(s, &ready);
        timeval wait = {kWaitMs / 1000, 0};
        if (select(0, nullptr, &ready, nullptr, &wait) != 1) {
            closesocket(s);
            s = INVALID_SOCKET;
            continue;
        }
        ioctlsocket(s, FIONBIO, &off);
    }
    freeaddrinfo(found);
    if (s == INVALID_SOCKET) {
        error_ = "nobody answers there";
        return false;
    }
    socket_ = static_cast<uintptr_t>(s);
    const DWORD wait = kWaitMs;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&wait), sizeof(wait));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&wait), sizeof(wait));
    const std::string ask = "GET " + a.path + " HTTP/1.0\r\nHost: " + a.host + (a.port == 80 ? "" : ":" + std::to_string(a.port)) +
                            "\r\nUser-Agent: SA-MP/0.3\r\nAccept: */*\r\nIcy-MetaData: 1\r\nConnection: close\r\n\r\n";
    if (send(s, ask.data(), static_cast<int>(ask.size()), 0) != static_cast<int>(ask.size())) {
        error_ = "not sent";
        return false;
    }
    std::string head;
    size_t end = std::string::npos;
    while (end == std::string::npos && head.size() < kMostHead && !stop_) {
        char piece[1024];
        const int n = recv(s, piece, sizeof(piece), 0);
        if (n <= 0) break;
        head.append(piece, static_cast<size_t>(n));
        end = head.find("\r\n\r\n");
    }
    if (end == std::string::npos || !parse(std::string_view(head).substr(0, end), answer_)) {
        error_ = "an answer that is no HTTP";
        return false;
    }
    early_ = head.substr(end + 4);
    return true;
}

bool Download::open(const std::string& url) {
    std::string at = url;
    for (int turn = 0; turn < kMostTurns && !stop_; ++turn) {
        close();
        if (!open_http(at)) return false;
        address_ = at;
        const std::string on(answer_.line("location"));
        if (answer_.state < 300 || answer_.state >= 400 || on.empty()) {
            if (answer_.state >= 200 && answer_.state < 300) return true;
            error_ = "the answer " + std::to_string(answer_.state);
            return false;
        }
        at = resolve(at, on);
    }
    error_ = "sent on too often";
    return false;
}

size_t Download::read(uint8_t* to, size_t most) {
    if (stop_ || !most) return 0;
    if (!early_.empty()) {
        const size_t n = std::min(most, early_.size());
        memcpy(to, early_.data(), n);
        early_.erase(0, n);
        return n;
    }
    if (socket_ != ~uintptr_t{0}) {
        const int n = recv(static_cast<SOCKET>(socket_), reinterpret_cast<char*>(to), static_cast<int>(std::min<size_t>(most, 1 << 20)), 0);
        return n > 0 ? static_cast<size_t>(n) : 0;
    }
    if (!http_) return 0;
    // What has come so far, not all that was asked for: a station sends no faster than it plays.
    DWORD here = 0, n = 0;
    if (!WinHttpQueryDataAvailable(http_->request, &here) || !here) return 0;
    if (!WinHttpReadData(http_->request, to, static_cast<DWORD>(std::min<size_t>(most, here)), &n)) return 0;
    return n;
}

}  // namespace sampde::sound
