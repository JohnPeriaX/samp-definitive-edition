#pragma once

#include <algorithm>

// When another player's shots are heard and seen. Two things tell of them: the fire key in the packets of where the
// player is, by which the gun in its ped's hands fires here, and a packet for every bullet. In SA-MP the first gives
// the sound and the second the bullet; the two run by different clocks, so a shot was heard at one moment and flew at
// another, and now and then one was heard that nobody had fired. Here the bullet brings its sound along. The gun
// itself is heard only when no bullet comes: a server may keep them back, and a sniper's miss is told to nobody.
// All times in milliseconds. No game code in here.
namespace sampde::gunvoice {

constexpr double kNever = -1e12;
constexpr double kWaits = 150;       // so long a shot of the gun waits for its bullet; those of a burst are 50 off at most
constexpr double kSameBurst = 500;   // a shot of the gun so soon after a bullet belongs to it
constexpr int kAloneMost = 2;        // after so many shots without a bullet none is expected any more
constexpr double kLatest = 60;       // so long a bullet is held back at most to even out a burst
constexpr double kPause = 2.5;       // of the time between two shots: longer, and another burst has begun
constexpr double kSooner = 0.95;     // each a little sooner than expected, so that what the network held up is made good

struct Gun {
    // Its voice.
    double bullet = kNever;  // when the last one came
    bool tells = false;      // the server passes this player's bullets on
    int alone = 0;           // shots of the gun without one since
    double held = kNever;    // a shot of the gun that waits for its bullet, since then
    int held_type = 0;
    // Its rhythm.
    int type = -1;
    double came = kNever;   // the last bullet
    double shown = kNever;  // when that one was, or is to be, shown
    double every = 0;       // between two of the burst, as they come
};

enum class Own { Heard, Silent };

// The gun in the ped's hands fires by the keys. always_told: every shot of this weapon makes a packet.
inline Own by_keys(Gun& g, int type, bool always_told, double now) {
    if (now - g.bullet < kSameBurst) return Own::Silent;
    if (++g.alone > kAloneMost) return Own::Heard;
    if (g.tells && always_told) return Own::Silent;
    if (g.held == kNever) g.held = now, g.held_type = type;
    return Own::Silent;
}

// A bullet has come: it is heard, whatever waited for it is not.
inline void by_bullet(Gun& g, double now) {
    g.bullet = now;
    g.tells = true;
    g.alone = 0;
    g.held = kNever;
}

// Every frame. True: the shot that waited has got no bullet, it is to be heard now (held_type).
inline bool overdue(Gun& g, double now) {
    if (g.held == kNever || now - g.held < kWaits) return false;
    g.held = kNever;
    return true;
}

// When the bullet that has just come is to be shown. The first of a burst at once; the packets of the others come up to
// 50 ms too early or too late, and a machine gun stuttered. cycle: how fast this weapon fires.
inline double due(Gun& g, int type, double cycle, double now) {
    const double gap = now - g.came;
    const bool another = type != g.type || gap > kPause * std::max(cycle, g.every);
    g.came = now;
    g.type = type;
    if (another) {
        g.every = cycle;
        return g.shown = now;
    }
    g.every += (gap - g.every) * 0.25;
    return g.shown = std::clamp(g.shown + kSooner * std::min(cycle, g.every), now, now + kLatest);
}

}  // namespace sampde::gunvoice
