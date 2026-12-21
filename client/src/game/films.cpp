#include "game/films.h"

#include <vector>

#include "game/ue.h"
#include "log.h"

namespace sampde::films {
namespace {

constexpr uint64_t kWatchMs = 180000;  // after the start: the player is long in the world then
uintptr_t g_class = 0;                 // UMediaPlayer
uint64_t g_looked_at = 0;
std::vector<ue::Ref> g_players;  // found by the last look, asked every frame: a film opened again is not heard
int g_closed = 0;

void close_if_open(uintptr_t p, uint64_t since_start) {
    uint8_t closed = 1, playing = 0, none = 0;
    if (!ue::call(p, "IsClosed", &closed, 1) || closed) return;
    ue::call(p, "IsPlaying", &playing, 1);
    if (!ue::call(p, "Close", &none, 0)) return;
    ++g_closed;
    SLOG("films: closed the media player '%s'%s, %.1f s after the start of the game", ue::name_of(p).c_str(),
         playing ? ", it played" : "", static_cast<double>(since_start) / 1000.0);
}

}  // namespace

void tick(uint64_t now, uint64_t started) {
    if (!started || now < started || now - started > kWatchMs || !ue::ready()) {
        g_players.clear();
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
        if (ue::there(p)) close_if_open(p.object, now - started);
}

int closed() { return g_closed; }

}  // namespace sampde::films
