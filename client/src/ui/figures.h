#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "lang.h"

// What the F5 panel shows of the last minute, how good that is, and how it is written.
namespace sampde::netstats {

template <typename T>
class Minute {  // one a second, the last 60 of them
public:
    static constexpr int kMost = 60;
    void add(const T& value) {
        values_[static_cast<size_t>((first_ + count_) % kMost)] = value;
        if (count_ < kMost) ++count_;
        else first_ = (first_ + 1) % kMost;
    }
    void clear() { first_ = count_ = 0; }
    int count() const { return count_; }
    const T& at(int i) const { return values_[static_cast<size_t>((first_ + i) % kMost)]; }  // 0 = the oldest

private:
    std::array<T, kMost> values_ = {};
    int first_ = 0, count_ = 0;
};

struct Traffic {  // of one second
    uint32_t ping = 0;                // ms
    uint32_t received = 0, lost = 0;  // messages of the server
    uint32_t sent = 0, resent = 0;    // ours
};

// Per cent of the messages lost in the last seconds, on the worse one of the two ways.
inline float loss(const Minute<Traffic>& minute, int seconds) {
    float received = 0, lost = 0, sent = 0, resent = 0;
    for (int i = std::max(0, minute.count() - seconds); i < minute.count(); ++i) {
        const Traffic& t = minute.at(i);
        received += static_cast<float>(t.received);
        lost += static_cast<float>(t.lost);
        sent += static_cast<float>(t.sent);
        resent += static_cast<float>(t.resent);
    }
    const auto part = [](float gone, float there) { return gone > 0 ? 100 * gone / (gone + there) : 0.0f; };
    return std::max(part(lost, received), part(resent, sent));
}

enum class Grade { kGood, kFair, kPoor };
struct Verdict {
    Grade grade = Grade::kGood;
    lang::Id word = lang::Id::ping_good;
};

inline Verdict ping_is(uint32_t ms) {
    if (ms <= 80) return {Grade::kGood, lang::Id::ping_good};
    return ms <= 150 ? Verdict{Grade::kFair, lang::Id::ping_fair} : Verdict{Grade::kPoor, lang::Id::ping_high};
}

inline Verdict loss_is(float percent) {
    if (percent <= 0) return {Grade::kGood, lang::Id::loss_none};
    if (percent < 1) return {Grade::kGood, lang::Id::loss_almost_none};
    return percent < 3 ? Verdict{Grade::kFair, lang::Id::loss_noticeable} : Verdict{Grade::kPoor, lang::Id::loss_heavy};
}

// slowest: the longest frame of the last seconds, ms.
inline Verdict fps_is(float fps, float slowest) {
    if (fps < 30) return {Grade::kPoor, lang::Id::fps_low};
    if (slowest >= 60 && slowest >= 3 * 1000 / fps) return {Grade::kFair, lang::Id::fps_stutters};
    return fps < 50 ? Verdict{Grade::kFair, lang::Id::fps_fair} : Verdict{Grade::kGood, lang::Id::fps_good};
}

// 1288.5 as the language writes it: "1,288.5", "1 288,5" with a space no line breaks at
inline std::string number(double value, int decimals = 0) {
    char digits[48];
    std::snprintf(digits, sizeof(digits), "%.*f", decimals, std::max(value, 0.0));
    std::string out = digits;
    const size_t point = std::min(out.find('.'), out.size());
    if (point < out.size()) out.replace(point, 1, lang::decimal_point());
    for (size_t at = point; at > 3;) out.insert(at -= 3, lang::thousands_mark());
    return out;
}

// "AMD Ryzen 7 7700X 8-Core Processor" -> "AMD Ryzen 7 7700X", "Intel(R) Core(TM) i5-9400F CPU @ 2.90GHz" -> "Intel Core i5-9400F"
inline std::string short_name(std::string name) {
    for (const char* mark : {"(R)", "(TM)", "(r)", "(tm)"})
        for (size_t at; (at = name.find(mark)) != std::string::npos;) name.erase(at, std::char_traits<char>::length(mark));
    for (const char* rest : {" CPU", " @", " Processor", "-Core", " with "}) {
        const size_t at = name.find(rest);
        if (at == std::string::npos) continue;
        name.erase(at);
        if (*rest == '-')  // the number of the cores in front of it
            while (!name.empty() && name.back() >= '0' && name.back() <= '9') name.pop_back();
    }
    std::string out;
    for (const char c : name)
        if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

}  // namespace sampde::netstats
