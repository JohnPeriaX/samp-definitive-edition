#include "game/mapmark.h"

#include <cstring>

#include "debuglog.h"
#include "game/blip.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::mapmark {
namespace {

// The page with the map is a blueprint. It puts the mark where the left button came down and up again within 0.75 s
// and 5 points. The second of two quick clicks is a double click for Windows: that page takes it for a jump on the map
// in a build for testers, does nothing here, and forgets the click before it, so of several clicks every other one was
// lost. Now it gets clicks only, and a hand that flicks the mouse a little further is not dragging the map yet.
constexpr char kPage[] = "UI_MenuRadar_C";
constexpr float kPagesReach = 5.0f, kReach = 14.0f;

constexpr ULONGLONG kTellMs = 200;  // servers count the messages: no more than five a second

using PutMarkFn = int32_t(__fastcall*)(void*, const ped::Vec3*);
PutMarkFn o_put_mark = nullptr;

bool g_menu = false;
ue::Ref g_page;
ped::Vec3 g_at;
bool g_put = false;
ULONGLONG g_told_at = 0;

int32_t __fastcall hk_put_mark(void* unused, const ped::Vec3* at) {
    const int32_t handle = o_put_mark(unused, at);
    uint8_t* mark = blip::own_mark();  // near another blip it is where that one is
    const ped::Vec3 p = mark ? blip::place(mark) : *at;
    const float ground = mem::fn<float(__fastcall*)(float, float)>(off::kFnGroundZ)(p.x, p.y);
    g_at = {p.x, p.y, ground + 2.0f};  // as samp.dll tells it (0x715f4)
    g_put = true;
    DLOG("mapmark: the player's mark at %.1f %.1f, the ground at %.1f", p.x, p.y, ground);
    return handle;
}

void widen_the_click() {
    if (ue::there(g_page)) return;
    uintptr_t page = 0;
    ue::for_each_object([&](uintptr_t o) {
        if (!page && ue::name_of(o) == kPage && ue::name_of(ue::class_of(o)) == "WidgetBlueprintGeneratedClass") page = o;
    });
    if (!page) return;
    g_page = ue::ref_to(page);
    bool done = false;
    int n = 0;
    for (uintptr_t f = mem::field<uintptr_t>(page, off::kUeChildren); f && n < 1000; f = mem::field<uintptr_t>(f, off::kUeNext), ++n) {
        if (ue::name_of(f) != "OnMouseButtonUp") continue;
        const auto& code = mem::field<ue::Array<uint8_t>>(f, off::kUeScript);
        done = code.data && detail::swap_constant(code.data, code.count, kPagesReach, kReach);
        break;
    }
    SLOG("mapmark: a click on the map may move %.0f points: %s", kReach, done ? "yes" : "no");
}

}  // namespace

namespace detail {

bool swap_constant(uint8_t* code, int size, float from, float to) {
    uint8_t want[5] = {0x1E};  // EX_FloatConst
    memcpy(want + 1, &from, 4);
    uint8_t* found = nullptr;
    for (int i = 0; i + 5 <= size; ++i) {
        if (memcmp(code + i, want, 5) != 0) continue;
        if (found) return false;
        found = code + i;
    }
    if (found) memcpy(found + 1, &to, 4);
    return found != nullptr;
}

}  // namespace detail

void update(bool menu) {
    if (menu && !g_menu && ue::ready()) widen_the_click();
    g_menu = menu;
}

bool mend(MSG& msg) {
    if (!g_menu || msg.message != WM_LBUTTONDBLCLK) return false;
    msg.message = WM_LBUTTONDOWN;
    return true;
}

bool put(ped::Vec3& at) {
    const ULONGLONG now = GetTickCount64();
    if (!g_put || now - g_told_at < kTellMs) return false;
    g_put = false;
    g_told_at = now;
    at = g_at;
    return true;
}

bool install() {
    return hooks::check("CWorld::FindGroundZForCoord", &mem::at<uint8_t>(off::kFnGroundZ), off::kSigGroundZ) &&
           hooks::attach("the player's mark on the map", &mem::at<uint8_t>(off::kFnPutMark), off::kSigPutMark,
                         reinterpret_cast<void*>(&hk_put_mark), reinterpret_cast<void**>(&o_put_mark));
}

}  // namespace sampde::mapmark
