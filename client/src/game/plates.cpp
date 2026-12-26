#include "game/plates.h"

#include <windows.h>

#include <map>

#include "game/materials.h"
#include "game/pakindex.h"
#include "game/textures.h"
#include "log.h"
#include "ui/platetext.h"

namespace sampde::plates {
namespace {

constexpr float kScale = 28.0f;  // GetLicensePlateScale's own when a vehicle has none
constexpr size_t kKept = 300;

bool g_broken = false;

ue::String string_of(const std::wstring& text) {
    const auto count = static_cast<int32_t>(text.size() + 1);
    return {text.c_str(), text.empty() ? 0 : count, text.empty() ? 0 : count};
}

bool write(uintptr_t actor, const std::wstring& text) {  // the blueprint's own: nothing happens when it stands there already
    ue::String p = string_of(text);
    return ue::call(actor, "SetLicensePlate", &p, sizeof(p));
}

// The picture with these letters in the cells of A, B, C ...; Unreal lets it go once no plate wears it.
uintptr_t picture_of(const std::wstring& letters, uintptr_t actor) {
    static std::map<std::wstring, ue::Ref> made;
    const auto it = made.find(letters);
    if (it != made.end() && ue::there(it->second)) return it->second.object;
    txd::Image image;
    const uintptr_t texture = platetext::draw(letters, image) ? textures::make(image, actor) : 0;
    if (made.size() > kKept) made.clear();
    if (texture) made[letters] = ue::ref_to(texture);
    return texture;
}

// The quads the blueprint has made, once more: narrower, or with a picture of ours.
void write_again(uintptr_t actor, const Line& line) {
    const uint32_t at = ue::property(actor, "Plates");
    const uintptr_t builder = ue::asset(pakindex::object_path("Common/Data/DA_LicensePlateText"));
    const uintptr_t material = ue::asset(pakindex::object_path("Common/Materials/Vehicle/MI_LicensePlate"));
    if (!at || !builder || !material) return;
    const auto list = mem::field<ue::Array<uintptr_t>>(actor, at);
    if (!list.data || list.count < 1 || list.count > 8) return;  // a vehicle without plates
    uintptr_t picture = 0;
    if (!line.games && !(picture = picture_of(line.letters, actor))) return;
    struct {
        float x = kScale, y = kScale;
    } scale;
    ue::call(actor, "GetLicensePlateScale", &scale, sizeof(scale));
    const std::wstring& text = line.games ? line.text : line.stand_ins;
    for (int32_t i = 0; i < list.count; ++i) {
        const uintptr_t component = list.data[i];
        if (!component) continue;
        const uintptr_t worn = picture ? materials::dress(component, material,
                                                          {{"BaseColor", picture}, {"Normal", ue::asset("/Engine/EngineMaterials/BaseFlattenNormalMap.BaseFlattenNormalMap")}})
                                       : material;
        struct {
            uintptr_t component, material;
            ue::String text;
            float x, y;
            bool centred, from_the_left;
            uint8_t pad[2];
            float line_scale;
        } p{component, worn ? worn : material, string_of(text), scale.x * line.squeeze, scale.y * (picture ? platetext::kTaller : 1), true, false, {}, 1};
        static_assert(sizeof(p) == 48);
        ue::call(builder, "ConstructText", &p, sizeof(p));
    }
}

struct Job {
    uintptr_t actor;
    const Line* line;
    Shown* shown;
    bool ok;
};

void put_inner(Job& job) {
    // The blueprint leaves a plate alone that says the same already: letters of ours stand there for others.
    if (job.shown->made && ue::same(job.shown->actor, job.actor)) write(job.actor, {});
    if (!write(job.actor, job.line->games ? job.line->text : job.line->stand_ins)) return;
    if (!job.line->games || job.line->squeeze != 1) write_again(job.actor, *job.line);
    job.shown->made = !job.line->games;
    job.shown->actor = ue::ref_to(job.actor);
    job.ok = true;
}

bool guarded(Job* job) {
    __try {
        put_inner(*job);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

bool put(uintptr_t actor, const std::string& server_text, Shown& shown) {
    if (g_broken || !actor || !ue::ready() || !ue::takes(actor, "SetLicensePlate", sizeof(ue::String))) return false;
    const Line line = line_of(server_text);
    Job job{actor, &line, &shown, false};
    if (!guarded(&job)) {
        g_broken = true;
        SLOG("plates: a number failed with an exception, they are off");
    }
    return job.ok;
}

}  // namespace sampde::plates
