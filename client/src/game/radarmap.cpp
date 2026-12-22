#include "game/radarmap.h"

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::radarmap {
namespace {

// SA draws an empty vehicle's square faint (alpha 0x40): a black one of size 2 around one of size 1 in its colour, so
// on the radar one sees a small dot. The DE's sprites ignore alpha, so here only that dot is drawn, opaque: 0.3 of the
// DE's square, 13 px on its 240 px radar at 1080p. The user: 0.33 (15 px) big, 0.16 (7 px) not seen at all, 0.25
// (11 px) to be bigger, easier to see. On the map of the menu 0.3 is 7 px, so there it has twice that.
constexpr float kScannedSquare = 0.3f, kScannedSquareOnMap = 0.6f;

using SpriteFn = void(__fastcall*)(void*, const void*, const float*, const uint8_t*, float, float, uint8_t, uint8_t,
                                   const void*, const void*);
SpriteFn o_sprite = nullptr;

void __fastcall hk_sprite(void* radar, const void* sprite, const float* at, const uint8_t* bgra, float turn, float size,
                          uint8_t a7, uint8_t a8, const void* a9, const void* a10) {
    if (bgra && bgra[0] == ((kScannedColour >> 8) & 0xFF) && bgra[1] == ((kScannedColour >> 16) & 0xFF) &&
        bgra[2] == (kScannedColour >> 24))
        size = static_cast<const uint8_t*>(radar)[off::kRadarIsMap] ? kScannedSquareOnMap : kScannedSquare;
    o_sprite(radar, sprite, at, bgra, turn, size, a7, a8, a9, a10);
}

}  // namespace

bool install() {
    // Small faint squares for SA-MP's empty vehicles, as SA draws a blip of size 1 (see offsets.h).
    const bool small = hooks::patch("radar: SA's sizes of the squares", &mem::at<uint8_t>(off::kRadarTraceSize),
                                    off::kSigRadarTraceSize, off::kRadarTraceSizeOwn, 18);
    const bool faint = hooks::patch("radar: the squares' alpha", &mem::at<uint8_t>(off::kRadarTraceAlpha),
                                    off::kSigRadarTraceAlpha, off::kRadarTraceAlphaOwn, 5);
    const bool sized = hooks::attach("radar: sprites", &mem::at<uint8_t>(off::kFnRadarSprite), off::kSigRadarSprite,
                                     reinterpret_cast<void*>(&hk_sprite), reinterpret_cast<void**>(&o_sprite));
    const bool inside = hooks::patch("radar: in interiors (area)", &mem::at<uint8_t>(off::kRadarInteriorArea),
                                     off::kSigRadarInteriorArea, "\x66\x90", 2) &&
                        hooks::patch("radar: in interiors (ped)", &mem::at<uint8_t>(off::kRadarInteriorPed),
                                     off::kSigRadarInteriorPed, "\x66\x90", 2) &&
                        hooks::patch("radar: in interiors (hud)", &mem::at<uint8_t>(off::kFnRadarInInterior),
                                     off::kSigRadarInInterior, "\xB0\x01\xC3", 3);
    bool once = true;
    for (const off::RadarOnce& p : off::kRadarOnce)
        once = hooks::patch(p.name, &mem::at<uint8_t>(p.rva), p.signature, p.own, p.size) && once;
    const auto yes = [](bool b) { return b ? "yes" : "no"; };
    SLOG("radar: squares by SA's size %s, with their alpha %s, in interiors %s, each mark once %s", yes(small), yes(faint),
         yes(inside), yes(once));
    return small && faint && sized && inside && once;
}

}  // namespace sampde::radarmap
