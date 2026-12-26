#pragma once

// San Andreas has 23 weathers and keeps their colours by time of day and weather, one time after the other. A server may
// set a weather past the last one, and gets the colours of an early one at the next time of day: the strange skies of the
// weathers 23 to 45. No rain, clouds, fog or wind belong to them. This game keeps the colours of its sky elsewhere and
// reads whatever comes behind them: it crashed.
namespace sampde::sky {

constexpr int kWeathers = 23, kTimes = 8;
constexpr float kTimeBegins[kTimes + 1] = {0, 5, 6, 7, 12, 19, 20, 22, 24};  // hours
constexpr int kNoEffects = 22;  // WEATHER_EXTRACOLOURS_2: a weather the games' effects know nothing of

constexpr bool odd(int weather) { return weather >= kWeathers; }

struct Look {
    int weather = 0;  // whose colours
    int later = 0;    // so many times of day further on
};
constexpr Look look_of(int weather) { return {weather % kWeathers, weather / kWeathers}; }

constexpr int time_later(int time, int later) { return (time + later) % kTimes; }

// The hour as far into its time of day as this one is into its own, so many times later.
constexpr float hour_later(float hour, int later) {
    int t = 0;
    while (t < kTimes - 1 && hour >= kTimeBegins[t + 1]) ++t;
    const float part = (hour - kTimeBegins[t]) / (kTimeBegins[t + 1] - kTimeBegins[t]);
    t = time_later(t, later);
    return kTimeBegins[t] + part * (kTimeBegins[t + 1] - kTimeBegins[t]);
}

}  // namespace sampde::sky
