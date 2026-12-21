#include "game/films.h"

#include <map>
#include <utility>
#include <vector>

#include "game/ue.h"
#include "log.h"

namespace sampde::films {
namespace {

constexpr uint64_t kWatchMs = 180000;  // after the start: the player is long in the world then
constexpr int kCloses = 3;             // a player playing again after this many is the game's own: left alone
constexpr int kTold = 20;
uintptr_t g_class = 0;                 // UMediaPlayer
uint64_t g_looked_at = 0;
std::vector<ue::Ref> g_players;  // found by the last look, asked every frame: a film opened again is not heard
std::map<std::pair<uintptr_t, int32_t>, int> g_closes;  // by player
int g_closed = 0;

// Only a player that plays: the game keeps others open and opens them again at once when closed (0.49 closed a few
// every frame for the 3 minutes and told so each time).
void close_if_playing(const ue::Ref& p, uint64_t since_start) {
    int& closes = g_closes[{p.object, p.index}];
    uint8_t playing = 0, none = 0;
    if (closes >= kCloses || !ue::call(p.object, "IsPlaying", &playing, 1) || !playing) return;
    if (!ue::call(p.object, "Close", &none, 0)) return;
    ++closes;
    if (++g_closed <= kTold || closes == kCloses)
        SLOG("films: closed the media player '%s', it played, %.1f s after the start of the game%s",
             ue::name_of(p.object).c_str(), static_cast<double>(since_start) / 1000.0,
             closes == kCloses ? "; it plays again each time: left alone now" : "");
}

}  // namespace

void tick(uint64_t now, uint64_t started) {
    if (!started || now < started || now - started > kWatchMs || !ue::ready()) {
        g_players.clear();
        g_closes.clear();
        return;
    }
    const uint64_t every = now - started < 60000 ? 1000 : 5000;
    if (!g_looked_at || now - g_looked_at >= every) {
        g_looked_at = now;
        if (!g_class) g_class = ue::find_class("MediaPlayer");
        g_players.clear();
        if (g_class) {
            ue::for_each_object([](uintptr_t o) {
                if (ue::class_of(o) == g_class) g_players.push_back(ue::ref_to(o));
            });
        }
    }
    for (const ue::Ref& p : g_players)
        if (ue::there(p)) close_if_playing(p, now - started);
}

int closed() { return g_closed; }

}  // namespace sampde::films
