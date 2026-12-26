#pragma once

#include <cctype>
#include <string>
#include <string_view>

// The releases of SA-MP 0.3.7, R1 to R5. They join with the same number (4057) and speak the same protocol; what differs
// is the text that comes with it, GetPlayerVersion for the scripts of a server. Some servers let only the newer ones in.
namespace sampde::net {

constexpr int kLastRelease = 5;
constexpr int kUsualRelease = 2;  // what this client has always been for the servers

// The release in "R5", "r5", "5", "0.3.7-R5", "037R5" or "0.3.7-R3-1"; 1 for "0.3.7" alone, as the first one calls
// itself. 0: none of them.
inline int release_of(std::string_view text) {
    std::string s;
    for (const char c : text)
        if (!std::isspace(static_cast<unsigned char>(c)) && c != '.') s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool whole = s.compare(0, 3, "037") == 0;
    if (whole) s.erase(0, 3);
    if (whole && s.empty()) return 1;
    if (!s.empty() && s[0] == '-') s.erase(0, 1);
    if (!s.empty() && s[0] == 'r') s.erase(0, 1);
    if (s == "3-1" || s == "31") return 3;  // it says "0.3.7-R3" too
    return s.size() == 1 && s[0] >= '1' && s[0] <= '0' + kLastRelease ? s[0] - '0' : 0;
}

// As the samp.dll of that release says it.
inline std::string version_name(int release) { return release <= 1 ? "0.3.7" : "0.3.7-R" + std::to_string(release); }

}  // namespace sampde::net
