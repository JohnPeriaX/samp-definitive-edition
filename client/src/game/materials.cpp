#include "game/materials.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/bones.h"
#include "game/bothsides.h"
#include "game/gamefiles.h"
#include "game/matrules.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/pakindex.h"
#include "game/pictures.h"
#include "game/sampmodels.h"
#include "game/sight.h"
#include "game/textures.h"
#include "game/ue.h"
#include "log.h"
#include "ui/rwmodel.h"
#include "ui/sprites.h"

namespace sampde::materials {
namespace {

namespace msg = net::msg;

std::atomic<rwmodel::Library*> g_library{nullptr};  // set once, by the thread that opened it
std::atomic<bool> g_started{false};
uintptr_t g_mesh_component = 0;
std::unordered_map<int, std::vector<std::vector<std::string>>> g_textures;  // SA's, by model
int g_told = 0;

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// This game's material for a texture of SA: MI_<texture>_<dictionary> where dictionaries had different textures of
// that name, else MI_<texture>.
std::string material_path(const std::string& txd, const std::string& texture) {
    const std::string path = pakindex::material(txd, texture);
    return path.empty() ? path : pakindex::object_path(path);
}

std::vector<std::string> slot_names(uintptr_t component) {
    struct {
        ue::Array<ue::Name> out;
    } p;
    std::vector<std::string> names;
    if (!ue::call(component, "GetMaterialSlotNames", &p, sizeof(p))) return names;
    for (int32_t i = 0; i < p.out.count && i < 256; ++i) names.push_back(lower(ue::text_of(p.out.data[i])));
    gamefiles::free_memory(p.out.data);
    return names;
}

const std::vector<std::vector<std::string>>* textures_of(int model) {
    rwmodel::Library* library = g_library.load();
    if (!library) return nullptr;
    auto it = g_textures.find(model);
    if (it == g_textures.end()) {
        std::vector<std::vector<std::string>> textures;
        std::string why;
        library->materials(model, textures, why);
        it = g_textures.emplace(model, std::move(textures)).first;
    }
    return it->second.empty() ? nullptr : &it->second;
}

std::vector<int> slots_of(int model, int index, const std::vector<std::string>& slots) {
    static const std::vector<std::vector<std::string>> kUnknown;
    const auto* textures = textures_of(model);
    return slots_for(textures ? *textures : kUnknown, index, slots);
}

float linear(uint32_t c) {  // SA's colours tint in gamma space, this game's in linear space
    const float v = static_cast<float>(c & 0xFF) / 255.0f;
    return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}

bool set_material(uintptr_t component, int slot, uintptr_t material) {
    struct {
        int32_t index, pad;
        uintptr_t material;
    } p{slot, 0, material};
    return ue::call(component, "SetMaterial", &p, sizeof(p));
}

uintptr_t make_dynamic(uintptr_t component, int slot, uintptr_t parent) {
    const uint16_t size = ue::params_size(component, "CreateDynamicMaterialInstance");
    if (size == 32) {
        struct {
            int32_t index, pad;
            uintptr_t source;
            ue::Name name;
            uintptr_t out;
        } p{slot, 0, parent, {}, 0};
        return ue::call(component, "CreateDynamicMaterialInstance", &p, sizeof(p)) ? p.out : 0;
    }
    if (size == 24) {
        struct {
            int32_t index, pad;
            uintptr_t source;
            uintptr_t out;
        } p{slot, 0, parent, 0};
        return ue::call(component, "CreateDynamicMaterialInstance", &p, sizeof(p)) ? p.out : 0;
    }
    return 0;
}

struct Value {  // of K2_GetVectorParameterValue and SetVectorParameterValue
    ue::Name name;
    float rgba[4] = {1, 1, 1, 1};
};
static_assert(sizeof(Value) == 24);

// Colours a material; one that darkens its picture (most of the bright ones do) goes on doing so. `twin`: with this
// colour instead of its own.
bool tint(uintptr_t dynamic, uint32_t argb, const matrules::Twin* twin = nullptr) {
    struct Base {
        ue::Ref material;
        Value value;
    };
    static std::unordered_map<uintptr_t, Base> bases;  // what each had before its first colour
    Value p;
    if (!ue::make_name("ColorMult", p.name)) return false;
    const auto it = bases.find(dynamic);
    if (it != bases.end() && ue::same(it->second.material, dynamic)) {
        p = it->second.value;
    } else {
        if (!ue::call(dynamic, "K2_GetVectorParameterValue", &p, sizeof(p))) std::fill(p.rgba, p.rgba + 4, 1.0f);
        if (twin && twin->red > 0) p.rgba[0] = twin->red, p.rgba[1] = twin->green, p.rgba[2] = twin->blue;
        if (bases.size() > 4000) bases.clear();
        bases[dynamic] = Base{ue::ref_to(dynamic), p};
    }
    const float wanted[4] = {linear(argb >> 16), linear(argb >> 8), linear(argb), static_cast<float>(argb >> 24) / 255.0f};
    for (int i = 0; i < 4; ++i) p.rgba[i] *= wanted[i];
    return ue::call(dynamic, "SetVectorParameterValue", &p, sizeof(p));
}

// What shines by itself shines at most this much, in the server's colour: ColorMult does not reach the glow.
void hold_down(uintptr_t dynamic, float most, uint32_t argb) {
    Value p;
    if (!ue::make_name("EmissiveMult", p.name) || !ue::call(dynamic, "K2_GetVectorParameterValue", &p, sizeof(p))) return;
    const float by = matrules::turned_down(p.rgba[0], p.rgba[1], p.rgba[2], most);
    const float colour[3] = {linear(argb >> 16), linear(argb >> 8), linear(argb)};
    for (int i = 0; i < 3; ++i) p.rgba[i] *= by * colour[i];
    ue::call(dynamic, "SetVectorParameterValue", &p, sizeof(p));
}

void set_number(uintptr_t dynamic, const char* parameter, float value) {
    struct {
        ue::Name name;
        float value;
    } p{{}, value};
    static_assert(sizeof(p) == 12);
    if (ue::make_name(parameter, p.name)) ue::call(dynamic, "SetScalarParameterValue", &p, sizeof(p));
}

bool set_texture(uintptr_t dynamic, const char* parameter, uintptr_t texture) {
    ue::Name name;
    if (!ue::make_name(parameter, name)) return false;
    struct {
        ue::Name name;
        uintptr_t texture;
    } p{name, texture};
    return ue::call(dynamic, "SetTextureParameterValue", &p, sizeof(p));
}

// Of a ground blended of two pictures the second one alone, where the first was.
void take_second(uintptr_t dynamic) {
    for (const char* name : {"BaseColor", "Normal", "PackedTexture"}) {
        struct {
            ue::Name name;
            uintptr_t texture;
        } p{{}, 0};
        if (!ue::make_name((std::string(name) + "2").c_str(), p.name) || !ue::call(dynamic, "K2_GetTextureParameterValue", &p, sizeof(p))) continue;
        if (p.texture) set_texture(dynamic, name, p.texture);
    }
}

// What a material is made from: the first of this game's bases above it, as "mi_env_2sided_p_base".
std::string base_of(uintptr_t material) {
    static uintptr_t instance = 0;
    if (!instance) instance = ue::find_class("MaterialInstance");
    std::string name;
    for (int i = 0; material && i < 8; ++i) {
        name = lower(ue::name_of(material));
        if (!instance || !ue::is_a(material, instance) || (name.size() > 5 && name.compare(name.size() - 5, 5, "_base") == 0)) break;
        material = mem::field<uintptr_t>(material, off::kUeMaterialParent);
    }
    return name;
}

// The material in the slot: of a mesh its own, of a component the one it shows now.
uintptr_t material_in(uintptr_t of, int slot) {
    struct {
        int32_t index, pad;
        uintptr_t material;
    } p{slot, 0, 0};
    return ue::call(of, "GetMaterial", &p, sizeof(p)) ? p.material : 0;
}

// Whether a model's own material in the slot is one seen from both sides.
bool seen_from_behind(uintptr_t mesh, int slot) {
    const uintptr_t material = material_in(mesh, slot);
    const std::string base = material ? base_of(material) : std::string();
    for (const char* kind : {"2sided", "masked", "foliage", "grass", "trans", "glass"})
        if (base.find(kind) != std::string::npos) return base.find("1sided") == std::string::npos;
    return false;
}

bool both_sides_of(uintptr_t mesh, int slot, int model) { return seen_from_behind(mesh, slot) || bothsides::drawn(model); }

uintptr_t common(const std::string& base) {  // one of this game's bases, by its place among them
    return ue::asset(pakindex::object_path("Common/Materials/" + base));
}

uint32_t less_solid(uint32_t argb, float opacity) {
    const auto alpha = static_cast<uint32_t>(std::lround(static_cast<float>(argb >> 24) * opacity));
    return (argb & 0x00FFFFFF) | std::min(alpha, 255u) << 24;
}

bool copy_parameters(uintptr_t dynamic, uintptr_t from) {
    struct {
        uintptr_t source;
        bool quick;
    } p{from, true};
    static_assert(sizeof(p) == 16);
    return ue::call(dynamic, "K2_CopyMaterialInstanceParameters", &p, sizeof(p));
}

// A material of this game made anew from the two-sided base, one for all objects that show it. Once none does, Unreal
// lets it go.
struct TwoSided {
    ue::Ref of, made;
    bool none = false;  // it is seen from both sides as it is, or has no such base
};
std::unordered_map<uintptr_t, TwoSided> g_two_sided;  // by the material it is made from

uintptr_t new_material(uintptr_t actor, uintptr_t parent) {
    static uintptr_t library = 0;
    if (!library) library = ue::default_object("KismetMaterialLibrary");
    struct {
        uintptr_t world, parent;
        ue::Name name;
        uint8_t flags, pad[7];
        uintptr_t out;
    } p{actor, parent, {}, 0, {}, 0};
    static_assert(sizeof(p) == 40);
    return library && ue::call(library, "CreateDynamicMaterialInstance", &p, sizeof(p)) ? p.out : 0;
}

uintptr_t two_sided(uintptr_t actor, uintptr_t material) {  // 0: leave it
    TwoSided& t = g_two_sided[material];
    if (ue::same(t.of, material)) {
        if (t.none) return 0;
        if (ue::there(t.made)) return t.made.object;
    }
    t = {ue::ref_to(material), {}, true};
    static uintptr_t dynamic_class = 0;
    if (!dynamic_class) dynamic_class = ue::find_class("MaterialInstanceDynamic");
    if (!dynamic_class || ue::is_a(material, dynamic_class)) return 0;  // the server's, or made here
    const char* base = matrules::from_both_sides(base_of(material));
    const uintptr_t parent = base ? common(base) : 0;
    const uintptr_t made = parent ? new_material(actor, parent) : 0;
    if (!made || !copy_parameters(made, material)) return 0;
    t.made = ue::ref_to(made);
    t.none = false;
    static int told = 0;
    if (told++ < 60) SLOG("materials: %s is seen from both sides now, on %s", ue::name_of(material).c_str(), base);
    return made;
}

// The mesh's own material again in a slot that shows one all share: the server's colour is for this object only.
void unshare(uintptr_t component, int slot) {
    const uintptr_t mesh = mem::field<uintptr_t>(component, off::kUeStaticMesh);
    const uintptr_t own = mesh ? material_in(mesh, slot) : 0;
    const auto it = own ? g_two_sided.find(own) : g_two_sided.end();
    if (it != g_two_sided.end() && it->second.made.object && material_in(component, slot) == it->second.made.object)
        set_material(component, slot, own);
}

enum class Done { yes, no, later };  // later: its picture is still being read

// What the server or a model of SA-MP's wants in a slot.
struct Look {
    std::string txd, texture;             // lower case, empty: none
    uint32_t colour = 0;                  // ARGB, 0: none
    const msg::ObjectMaterial* text = nullptr;
};

signtext::Text text_of(const msg::ObjectMaterial& m) {
    return {m.size, m.font, m.font_size, m.bold != 0, m.font_colour, m.back_colour, m.align, m.text};
}

Look look_of(const msg::ObjectMaterial& m) {
    Look look;
    if (m.type == 2) {
        look.text = &m;
        return look;
    }
    look.txd = lower(m.txd);
    look.texture = lower(m.texture);
    if (look.txd == "none" || look.texture == "none") look.txd.clear(), look.texture.clear();  // only its colour
    // SA-MP copies the received colour directly into RenderWare RGBA bytes.
    // Convert its AABBGGRR integer to the ARGB representation used by tint().
    look.colour = (m.colour & 0xFF00FF00u) | ((m.colour & 0x000000FFu) << 16) |
                  ((m.colour & 0x00FF0000u) >> 16);
    return look;
}

// This game's material for the look, empty where SA-MP's own picture has to do.
std::string own_path(const Look& look) {
    if (look.text || look.texture.empty()) return {};
    if (const matrules::Twin* twin = matrules::twin(look.txd, look.texture)) return pakindex::object_path(std::string("SanAndreas/") + twin->material);
    const std::string path = pakindex::material_for(look.txd, look.texture, pictures::is_samps(look.txd));
    return path.empty() ? path : pakindex::object_path(path);
}

pictures::State picture_of(const Look& look, std::shared_ptr<const pictures::Picture>& out) {
    if (look.text) return pictures::text(text_of(*look.text), out);
    if (look.texture.empty()) return pictures::State::none;
    return pictures::texture(look.txd, look.texture, out);
}

// What pictures became textures of Unreal, by their look. Unreal lets one go once no material uses it: then its picture
// is read or drawn again.
struct Made {
    ue::Ref texture;
    matrules::Through through = matrules::Through::nothing;
    bool plain = false;          // its finer one is being made
    std::vector<ue::Ref> shown;  // the materials that show the plain one until then
};
std::unordered_map<std::string, Made> g_made;
std::vector<std::string> g_refining;  // keys of it

std::string key_of(const Look& look) { return look.text ? "text|" + pictures::key_of(text_of(*look.text)) : look.txd + ":" + look.texture; }

Made* made_of(const Look& look) {
    const auto it = g_made.find(key_of(look));
    if (it == g_made.end()) return nullptr;
    if (ue::there(it->second.texture)) return &it->second;
    g_made.erase(it);
    return nullptr;
}

// ready without a texture: Unreal does not take it.
pictures::State texture_of(uintptr_t component, const Look& look, Made& out) {
    if (const Made* made = made_of(look)) {
        out = {made->texture, made->through};
        return pictures::State::ready;
    }
    std::shared_ptr<const pictures::Picture> picture;
    const pictures::State state = picture_of(look, picture);
    if (state != pictures::State::ready) return state;
    out = {ue::ref_to(textures::make(picture->image, component)), picture->through};
    if (!out.texture.object) return state;
    if (g_made.size() > 1000) g_made.clear(), g_refining.clear();
    const std::string key = key_of(look);
    Made& made = g_made[key] = out;
    if (look.text) {
        pictures::forget_text(text_of(*look.text));
        return state;
    }
    std::shared_ptr<const pictures::Picture> finer;
    made.plain = pictures::finer(key, picture, finer) != pictures::State::none;
    if (made.plain) g_refining.push_back(key);
    pictures::forget_texture(look.txd, look.texture);
    return state;
}

// One picture whose finer version is there, into all the materials that show it.
void take_finer() {
    for (size_t i = 0; i < g_refining.size(); ++i) {
        std::shared_ptr<const pictures::Picture> finer;
        const std::string key = g_refining[i];
        if (pictures::finer(key, nullptr, finer) == pictures::State::waiting) continue;
        g_refining.erase(g_refining.begin() + static_cast<ptrdiff_t>(i));
        pictures::forget_finer(key);
        const auto it = g_made.find(key);
        if (it == g_made.end()) return;
        Made& made = it->second;
        made.plain = false;
        const std::vector<ue::Ref> shown = std::move(made.shown);
        made.shown.clear();
        const auto any = std::find_if(shown.begin(), shown.end(), [](const ue::Ref& r) { return ue::there(r); });
        if (!finer || any == shown.end()) return;  // nothing shows it any more: read anew when something does
        const uintptr_t texture = textures::make(finer->image, any->object);
        if (!texture) return;
        made.texture = ue::ref_to(texture);
        for (const ue::Ref& r : shown)
            if (ue::there(r)) set_texture(r.object, "BaseColor", texture);
        return;
    }
}

bool waits(const Look& look) {
    std::shared_ptr<const pictures::Picture> picture;
    return own_path(look).empty() && (look.text || !look.texture.empty()) && !made_of(look) &&
           picture_of(look, picture) == pictures::State::waiting;
}

// This game's own beams of light add theirs to what is behind them, with dust drifting through. Its artists have them
// indoors only: of the lamps of the building sites they left the beams out, or solid white.
constexpr const char* kBeams = "SanAndreas/Environment/Props/MI_ws_volumetriclight";
constexpr float kBeamGlow = 0.2f;  // at its brightest, as theirs

bool shine(uintptr_t component, int slot, uint32_t argb) {
    Value glow, lit;
    if (!ue::make_name("EmissiveMult", glow.name) || !ue::make_name("ColorMult", lit.name)) return false;
    const uintptr_t material = ue::asset(pakindex::object_path(kBeams)), dynamic = material ? make_dynamic(component, slot, material) : 0;
    if (!dynamic) return false;
    const float rgb[3] = {linear(argb >> 16), linear(argb >> 8), linear(argb)}, most = std::max({rgb[0], rgb[1], rgb[2]});
    for (int i = 0; i < 3; ++i) {
        glow.rgba[i] = kBeamGlow * (most > 0 ? rgb[i] / most : 1.0f);
        lit.rgba[i] = 0;  // the sun and the lamps around do not light it
    }
    if (argb) lit.rgba[3] = static_cast<float>(argb >> 24) / 255.0f;
    return ue::call(dynamic, "SetVectorParameterValue", &glow, sizeof(glow)) && ue::call(dynamic, "SetVectorParameterValue", &lit, sizeof(lit));
}

// Puts the look into the component's slot. `bare`: the slot has no material yet and gets one in any case; `both_sides`:
// what is there is seen from both sides; `section`: what is drawn there, of a mesh made here.
Done paint(uintptr_t component, int slot, const Look& look, bool bare, bool both_sides, std::string& how,
           const runmesh::Section* section = nullptr) {
    if (section && section->beam && !look.text && look.texture == section->texture && shine(component, slot, look.colour)) {
        how = "a beam of light";
        return Done::yes;
    }
    const bool fades = section && !section->fades.empty();  // the blended bases take a corner's alpha, the others do not
    // SA-MP: any colour but 0 counts, with its opacity: 0x00FFFFFF makes it disappear.
    const bool tinted = look.colour != 0 && look.colour != 0xFFFFFFFF;
    const bool named = !look.text && !look.texture.empty();
    const matrules::Soft* soft = named ? matrules::soft(look.txd, look.texture) : nullptr;
    const matrules::Twin* twin = named ? matrules::twin(look.txd, look.texture) : nullptr;
    using matrules::Through;
    const Through through = fades || (tinted && (look.colour >> 24) < 0xF0) ? Through::glass : soft ? soft->how : Through::nothing;
    const bool clear = through == Through::glass;
    how = own_path(look);
    uintptr_t material = how.empty() ? 0 : ue::asset(how);
    if (!material && clear && !look.text && look.texture.empty()) material = material_in(component, slot);  // only the colour
    if (material) {
        const matrules::Change change = matrules::change(base_of(material), both_sides, through, look.txd, look.texture);
        const bool other = twin && (twin->red > 0 || twin->tiling != 1);
        const uintptr_t parent = change.parent ? common(change.parent) : change.any() || other ? material : 0;
        const uintptr_t dynamic = parent ? make_dynamic(component, slot, parent) : 0;
        if (dynamic && (!change.parent || copy_parameters(dynamic, material))) {
            if (change.parent) how += std::string(" on ") + change.parent;
            uint32_t colour = tinted ? look.colour : 0xFFFFFFFF;
            if (change.own_surface) set_number(dynamic, "UV Tiling", 1);
            if (change.second) take_second(dynamic);
            if (twin && twin->tiling != 1) set_number(dynamic, "UV Tiling", twin->tiling);
            if (change.glow > 0) hold_down(dynamic, change.glow, colour);
            if (soft) {
                if (soft->picture) set_texture(dynamic, "BaseColor", ue::asset(pakindex::object_path(soft->picture)));
                colour = less_solid(colour, soft->opacity);
            }
            return (colour == 0xFFFFFFFF && !(twin && twin->red > 0)) || tint(dynamic, colour, twin) ? Done::yes : Done::no;
        }
        if (!tinted) return set_material(component, slot, material) ? Done::yes : Done::no;
    }
    uintptr_t texture = 0;
    const matrules::Relief* relief = nullptr;
    bool one_sided = false;  // blended, seen from its front only
    if (!material) {
        Made made;
        const pictures::State state = texture_of(component, look, made);
        if (state == pictures::State::waiting) return Done::later;
        texture = made.texture.object;
        how = state == pictures::State::none ? "no such material" : texture ? "SA-MP's picture" : "SA-MP's picture, not taken";
        if (texture) {
            // A text's letters have soft edges, which a cut-out (masked) base takes away, and with them whole strokes
            // seen from afar: blended, as SA drew samp.dll's text pictures.
            const Through seen = look.text || !soft ? made.through : soft->how;
            const bool blended = clear || seen == Through::glass || (look.text && seen != Through::nothing);
            relief = blended || seen != Through::nothing || !named ? nullptr : matrules::relief(look.texture);
            material = common(blended                  ? "MI_Env_Trans_Base"
                              : seen == Through::net   ? "MI_Env_Masked_Fence_Base"
                              : seen == Through::cut   ? "MI_Env_Masked_Base"
                              : relief                 ? (both_sides ? "MI_Env_Detail_2sided_Base" : "MI_Env_Detail_Base")
                              : both_sides             ? "MI_Env_2sided_Base"
                                                       : "MI_Env_Base");
            // That base is seen from both sides (TwoSided), SA shows a face from its front only. A plate of SA has a
            // face for each side (as 7666, the car market's): lying on the ground, the lower one came up through the
            // clear parts of the upper one, a second text a little off the first. Its one-sided parent, with its
            // values, unless this game's own material there is seen from both sides.
            one_sided = blended && material && !both_sides;
        } else if (bare) {
            material = ue::asset(material_path({}, "white"));
        }
    }
    if (!material && !tinted) {
        // SA-MP: no texture and white change nothing (it only stops the model's night colours)
        if (!bare && !look.text && look.texture.empty()) {
            how = "nothing to change";
            return Done::yes;
        }
        return Done::no;
    }
    uintptr_t dynamic = 0;
    if (one_sided) {
        const uintptr_t front_only = common("CoreMaterials/M_Env_Trans");
        dynamic = front_only ? make_dynamic(component, slot, front_only) : 0;
        if (dynamic && !copy_parameters(dynamic, material)) dynamic = 0;
        if (dynamic) how += " on M_Env_Trans";
    }
    if (!dynamic) dynamic = make_dynamic(component, slot, material);  // 0: of the one that is there
    if (!dynamic) return Done::no;
    if (texture && !set_texture(dynamic, "BaseColor", texture)) return Done::no;
    if (relief) {
        const uintptr_t fine = ue::asset(pakindex::object_path(std::string("SanAndreas/Textures/") + relief->picture));
        if (fine) set_texture(dynamic, "Normal Detail", fine);
        set_number(dynamic, "Detail Norm Tiling", relief->tiling);
        set_number(dynamic, "Detail Norm Intensity", fine ? relief->depth : 0);
    }
    if (Made* made = texture && named ? made_of(look) : nullptr; made && made->plain) made->shown.push_back(ue::ref_to(dynamic));
    if (tinted && !tint(dynamic, look.colour)) return Done::no;
    return Done::yes;
}

void tell(const char* what, int model, int index, int slot, const Look& look, const std::string& how, Done done) {
    // A server puts the same one on dozens of objects. The others have their own room: done ones fill theirs early.
    static std::set<std::string> told_done, told_failed;
    std::set<std::string>& told = done == Done::yes ? told_done : told_failed;
    if (told.size() >= (done == Done::yes ? 200u : 100u) ||
        !told.insert(std::to_string(model) + "|" + std::to_string(slot) + "|" + (look.text ? "text" : look.txd + ":" + look.texture))
             .second)
        return;
    const char* result = done == Done::yes ? "done" : done == Done::later ? "its picture is still being read" : "failed";
    if (look.text)
        SLOG("materials: %s %d material %d -> slot %d: text size %u, %zu letters: %s", what, model, index, slot, look.text->size,
             look.text->text.size(), result);
    else
        SLOG("materials: %s %d material %d -> slot %d: %s:%s -> %s, colour %08X: %s", what, model, index, slot, look.txd.c_str(),
             look.texture.c_str(), how.c_str(), look.colour, result);
}

struct Job {
    uintptr_t actor;
    int model;
    const std::map<int, msg::ObjectMaterial>* materials;
    Result result;
    float distance = 0;
    Own* own = nullptr;  // of SA-MP's own objects
    Facing facing;
    Place place = Place::object;
    int text_sort = -1;
};

bool has_mesh(uintptr_t component) {
    return ue::is_a(component, g_mesh_component) && mem::field<uintptr_t>(component, off::kUeStaticMesh);
}

void apply_inner(Job& job) {
    job.result = Result::not_ready;
    if (!g_mesh_component) g_mesh_component = ue::find_class("StaticMeshComponent");
    const uintptr_t root = mem::field<uintptr_t>(job.actor, off::kUeRootComponent);
    if (!g_mesh_component || !root) return;
    if (!has_mesh(root)) {
        if (!ue::is_a(root, g_mesh_component)) job.result = Result::failed;  // nor will it ever
        return;
    }
    const std::vector<std::string> slots = slot_names(root);
    if (slots.empty()) return;
    for (const auto& [index, m] : *job.materials)
        if (waits(look_of(m))) job.result = Result::waiting;
    if (job.result == Result::waiting) return;  // all of them at once
    for (const auto& [index, m] : *job.materials) {
        const Look look = look_of(m);
        const std::vector<int> targets = slots_of(job.model, index, slots);
        for (const int slot : targets) {
            std::string how;
            unshare(root, slot);
            const Done done = paint(root, slot, look, false, both_sides_of(mem::field<uintptr_t>(root, off::kUeStaticMesh), slot, job.model), how);
            tell("model", job.model, index, slot, look, how, done);
        }
        if (targets.empty() && g_told < 60) {
            ++g_told;
            std::string names, textures;
            for (const std::string& n : slots) names += (names.empty() ? "" : ", ") + n;
            if (const auto* all = textures_of(job.model))
                for (const std::string& t : all->front()) textures += (textures.empty() ? "" : ", ") + (t.empty() ? std::string("-") : t);
            SLOG("materials: model %d has no slot for material %d: slots %s; the original's textures %s", job.model, index,
                 names.c_str(), textures.c_str());
        }
    }
    job.result = Result::done;
}

struct alignas(16) Transform {  // FTransform
    float rotation[4] = {0, 0, 0, 1};
    float translation[4] = {};
    float scale[4] = {1, 1, 1, 0};
};

template <typename T>
ue::Array<const T> array_of(const std::vector<T>& v) {
    return {v.data(), static_cast<int32_t>(v.size()), static_cast<int32_t>(v.size())};
}

// A new component of the actor: on its root, or, given a place, on nothing yet (to be attached by hand).
uintptr_t add_component(uintptr_t actor, uintptr_t cls, const Transform* place) {
    struct alignas(16) {
        uintptr_t cls, by_hand;
        Transform transform;
        uintptr_t unfinished, out;
    } add{cls, place ? 1u : 0u, place ? *place : Transform{}, 0, 0};
    static_assert(sizeof(add) == 80);
    return cls && ue::call(actor, "AddComponentByClass", &add, sizeof(add)) ? add.out : 0;
}

uintptr_t add_mesh(uintptr_t actor, const runmesh::Mesh& mesh, const Transform* place = nullptr) {
    static uintptr_t cls = 0;
    if (!cls) cls = ue::find_class("ProceduralMeshComponent");
    struct {
        uintptr_t out;
    } add{add_component(actor, cls, place)};
    if (!add.out) return 0;
    uint8_t no_collision = 0;  // first of all: no shapes for the physics then
    ue::call(add.out, "SetCollisionEnabled", &no_collision, sizeof(no_collision));
    for (size_t i = 0; i < mesh.sections.size(); ++i) {
        const runmesh::Section& s = mesh.sections[i];
        struct {
            int32_t index, pad;
            ue::Array<const runmesh::Vector> vertices;
            ue::Array<const int32_t> triangles;
            ue::Array<const runmesh::Vector> normals;
            ue::Array<const runmesh::Uv> uv[4];
            ue::Array<const runmesh::Colour> colours;  // none: white, as the meshes of this game without any
            ue::Array<const runmesh::Tangent> tangents;
            bool collision;
        } p{static_cast<int32_t>(i), 0, array_of(s.vertices), array_of(s.triangles), array_of(s.normals), {array_of(s.uvs)},
            array_of(s.fades), array_of(s.tangents), false};
        static_assert(sizeof(p) == 160);
        if (!ue::call(add.out, "CreateMeshSection_LinearColor", &p, sizeof(p))) return 0;
    }
    return add.out;
}

// The meshes with a texture that moves.
struct Sliding {
    ue::Ref mesh;
    std::shared_ptr<const runmesh::Mesh> shape;
    std::vector<rwmodel::Slide::Key> now;  // per section, as it is drawn
};
std::vector<Sliding> g_sliding;
size_t g_slides_next = 0;

void watch_slides(const ue::Ref& mesh, const std::shared_ptr<const runmesh::Mesh>& shape) {
    for (const runmesh::Section& s : shape->sections) {
        if (!s.slide) continue;
        g_sliding.push_back({mesh, shape, std::vector<rwmodel::Slide::Key>(shape->sections.size())});
        return;
    }
}

bool on_screen(uintptr_t component) {
    struct {
        float within;  // seconds
        bool out;
        uint8_t pad[3];
    } p{0.25f, false, {}};
    return ue::call(component, "WasRecentlyRendered", &p, sizeof(p)) && p.out;
}

// The places of a section again, as Unreal takes the rest only with them, and its texture's coordinates as they are now.
void move_texture(uintptr_t component, int index, const runmesh::Section& s, const rwmodel::Slide::Key& now) {
    static std::vector<runmesh::Uv> uvs;
    uvs.resize(s.uvs.size());
    for (size_t i = 0; i < uvs.size(); ++i)
        uvs[i] = {s.uvs[i].u * now.scale[0] + now.move[0], s.uvs[i].v * now.scale[1] + now.move[1]};
    struct {
        int32_t index, pad;
        ue::Array<const runmesh::Vector> vertices, normals;
        ue::Array<const runmesh::Uv> uv[4];
        ue::Array<const runmesh::Colour> colours;
        ue::Array<const runmesh::Tangent> tangents;
    } p{index, 0, array_of(s.vertices), {}, {array_of(std::as_const(uvs))}, array_of(s.fades), {}};
    static_assert(sizeof(p) == 136);
    ue::call(component, "UpdateMeshSection_LinearColor", &p, sizeof(p));
}

void slide_all(double seconds) {
    constexpr size_t kMostVertices = 50000;  // in one frame; the others have their turn in the next one
    size_t moved = 0;
    for (size_t left = g_sliding.size(); left > 0 && moved < kMostVertices; --left) {
        if (g_slides_next >= g_sliding.size()) g_slides_next = 0;
        Sliding& s = g_sliding[g_slides_next];
        if (!ue::there(s.mesh)) {
            g_sliding.erase(g_sliding.begin() + static_cast<std::ptrdiff_t>(g_slides_next));
            continue;
        }
        ++g_slides_next;
        if (!on_screen(s.mesh.object)) continue;
        for (size_t i = 0; i < s.shape->sections.size(); ++i) {
            const runmesh::Section& section = s.shape->sections[i];
            if (!section.slide || section.vertices.empty()) continue;
            const rwmodel::Slide::Key now = section.slide->at(seconds);
            if (now.looks_like(s.now[i])) continue;  // the lights that blink stand still most of the time
            s.now[i] = now;
            move_texture(s.mesh.object, static_cast<int>(i), section, now);
            moved += section.vertices.size();
        }
    }
}

bool slides_go_well(double seconds) {
    __try {
        slide_all(seconds);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void hide(uintptr_t component, bool hidden) {
    struct {
        bool hidden, children;
    } p{hidden, false};
    ue::call(component, "SetHiddenInGame", &p, sizeof(p));
}

void take_off_inner(Job& job) {
    Own& own = *job.own;
    if (ue::there(own.mesh)) {
        uintptr_t itself = own.mesh.object;
        ue::call(itself, "K2_DestroyComponent", &itself, sizeof(itself));
    }
    if (ue::there(own.root)) hide(own.root.object, false);
    for (const ue::Ref& part : own.parts)
        if (ue::there(part)) hide(part.object, false);
    own = {};
}

// Texts of SA-MP lie on walls and floors, or on a copy of the model in the same place: here the surfaces under them
// are this game's, a little off SA's, and come up through the letters. A text's side of the mesh is moved out along
// its normals: further on a floor, where this game's ground is rough.
constexpr float kTextOut = 1.5f, kTextUp = 6.0f;  // centimetres

// Whether faces of the section look opposite ways: a plate with the text on both faces, or a box.
bool opposite_faces(const runmesh::Section& s, size_t n) {
    std::vector<runmesh::Vector> seen;
    for (size_t v = 0; v < n; ++v) {
        const runmesh::Vector& a = s.normals[v];
        bool known = false;
        for (const runmesh::Vector& b : seen) {
            const float d = a.x * b.x + a.y * b.y + a.z * b.z;
            if (d < -0.7f) return true;
            if (d > 0.99f) known = true;
        }
        if (!known && seen.size() < 16) seen.push_back(a);
    }
    return false;
}

void push_texts(runmesh::Mesh& mesh, uint64_t sections, const Facing& facing) {
    for (size_t i = 0; i < mesh.sections.size() && i < 64; ++i) {
        if (!(sections >> i & 1)) continue;
        runmesh::Section& s = mesh.sections[i];
        const size_t count = std::min(s.vertices.size(), s.normals.size());
        // Seen from both sides (runmesh::build): the back is a copy of the front after it, its normals turned round.
        // The two go the same way, or the letters of the one show through the clear parts of the other.
        const size_t half = count / 2;
        bool twins = half > 0 && count % 2 == 0;
        for (size_t v = 0; twins && v < half; ++v) {
            const runmesh::Vector &a = s.vertices[v], &b = s.vertices[v + half];
            const runmesh::Vector &na = s.normals[v], &nb = s.normals[v + half];
            twins = a.x == b.x && a.y == b.y && a.z == b.z && na.x == -nb.x && na.y == -nb.y && na.z == -nb.z;
        }
        // A plate with the text on both faces: SA culls the face turned away, here the turned copies of both drew,
        // and the far face's letters showed through the near one's clear parts, a second text a little off the
        // first. The copies go (all at one point): each face shows from its own side, as in SA.
        const bool two_faced = twins && opposite_faces(s, half);
        if (two_faced) {
            for (size_t v = half + 1; v < count; ++v) s.vertices[v] = s.vertices[half];
        }
        // Such a plate lying down, its two faces in one place (both windings of the same corners): the face turned
        // down goes up with the other one, to the same place. Moved apart (one up, one down) the lower one's letters
        // showed through the clear parts of the upper one, a second text a few pixels off (a box's faces stay apart).
        std::vector<char> lift;
        if (two_faced) {
            lift.assign(half, 0);
            std::map<std::array<float, 3>, std::vector<size_t>> corners;
            for (size_t v = 0; v < half; ++v) corners[{s.vertices[v].x, s.vertices[v].y, s.vertices[v].z}].push_back(v);
            for (size_t v = 0; v < half; ++v) {
                const runmesh::Vector& n = s.normals[v];
                if (n.x * facing.x - n.y * facing.y + n.z * facing.z >= -0.7f) continue;
                for (const size_t u : corners[{s.vertices[v].x, s.vertices[v].y, s.vertices[v].z}]) {
                    const runmesh::Vector& m = s.normals[u];
                    if (n.x * m.x + n.y * m.y + n.z * m.z < -0.99f) {
                        lift[v] = 1;
                        break;
                    }
                }
            }
        }
        for (size_t v = 0; v < (twins ? half : count); ++v) {
            runmesh::Vector n = s.normals[v];  // SA's (x, -y, z)
            const float world_z = n.x * facing.x - n.y * facing.y + n.z * facing.z;
            float out = kTextOut;
            if (world_z > 0.7f) {
                out = kTextUp;  // on a floor
            } else if (world_z < -0.7f && twins && (!two_faced || lift[v])) {  // a sign of two sides lying: up all the same
                n = {-n.x, -n.y, -n.z};
                out = kTextUp;
            }
            const runmesh::Vector d{n.x * out, n.y * out, n.z * out};
            for (const size_t at : {v, v + half}) {
                if (at != v && (!twins || two_faced)) break;
                s.vertices[at].x += d.x;
                s.vertices[at].y += d.y;
                s.vertices[at].z += d.z;
            }
        }
    }
}

// Of a piece of land lying on this game's own ground: what is not shown goes to one point, the rest comes up.
constexpr float kLandUp = 1.5f, kLandRadius = 15.0f;  // centimetres; metres

void lay_on_ground(runmesh::Mesh& mesh, uint64_t shown, const Facing& facing) {
    for (size_t i = 0; i < mesh.sections.size() && i < 64; ++i) {
        std::vector<runmesh::Vector>& all = mesh.sections[i].vertices;
        if (!(shown >> i & 1)) {
            if (!all.empty()) std::fill(all.begin(), all.end(), runmesh::Vector(all.front()));
            continue;
        }
        for (runmesh::Vector& v : all) {
            v.x += facing.x * kLandUp;
            v.y -= facing.y * kLandUp;
            v.z += facing.z * kLandUp;
        }
    }
}

// The component of the actor of that name and class, 0 = none.
// The actor's parts besides its root that draw a mesh now.
std::vector<uintptr_t> parts_of(uintptr_t actor, uintptr_t root) {
    static uintptr_t meshes = 0;
    if (!meshes) meshes = ue::find_class("MeshComponent");
    struct {
        uintptr_t cls;
        ue::Array<uintptr_t> out;
    } got{meshes, {}};
    static_assert(sizeof(got) == 24);
    std::vector<uintptr_t> parts;
    if (!meshes || !ue::call(actor, "K2_GetComponentsByClass", &got, sizeof(got))) return parts;
    for (int32_t i = 0; i < got.out.count && i < 64; ++i) {
        const uintptr_t part = got.out.data[i];
        if (!part || part == root || (ue::is_a(part, g_mesh_component) && !has_mesh(part))) continue;
        bool visible = true;
        if (ue::params_size(part, "IsVisible") == sizeof(visible)) ue::call(part, "IsVisible", &visible, sizeof(visible));
        if (visible) parts.push_back(part);
    }
    gamefiles::free_memory(got.out.data);
    return parts;
}

uintptr_t component_named(uintptr_t actor, uintptr_t cls, const char* name) {
    struct {
        uintptr_t cls;
        ue::Array<uintptr_t> out;
    } got{cls, {}};
    static_assert(sizeof(got) == 24);
    if (!cls || !ue::call(actor, "K2_GetComponentsByClass", &got, sizeof(got))) return 0;
    uintptr_t found = 0;
    for (int32_t i = 0; i < got.out.count && i < 64 && !found; ++i)
        if (got.out.data[i] && ue::name_of(got.out.data[i]) == name) found = got.out.data[i];
    gamefiles::free_memory(got.out.data);
    return found;
}

bool attach_to(uintptr_t component, uintptr_t parent) {
    struct {
        uintptr_t parent;
        ue::Name socket;
        uint8_t location, rotation, scale;  // EAttachmentRule: 2 = SnapToTarget
        bool weld, result;
        uint8_t pad[3];
    } p{parent, {}, 2, 2, 2, false, false, {}};
    static_assert(sizeof(p) == 24);
    return ue::call(component, "K2_AttachToComponent", &p, sizeof(p)) && p.result;
}

void apply_own_inner(Job& job) {
    job.result = Result::not_ready;
    const uintptr_t root = mem::field<uintptr_t>(job.actor, off::kUeRootComponent);
    if (!root) return;
    std::shared_ptr<const runmesh::Mesh> mesh;
    const pictures::State state = pictures::mesh(job.model, mesh);
    if (state != pictures::State::ready) {
        job.result = state == pictures::State::waiting ? Result::waiting : Result::failed;
        return;
    }
    Own& own = *job.own;
    const bool land = job.place == Place::land && mesh->radius >= kLandRadius;
    uint64_t texts = 0, shown = land ? 0 : ~uint64_t{0};  // the sections with a text, and those to draw
    for (size_t i = 0; i < mesh->sections.size() && i < 64; ++i) {
        const auto it = job.materials->find(mesh->sections[i].material);
        if (it == job.materials->end()) continue;
        shown |= uint64_t{1} << i;
        if (look_of(it->second).text) texts |= uint64_t{1} << i;
    }
    bool hide_sign_glass = false;
    if (job.model == 2714 && texts) {
        const auto material = job.materials->find(1);
        if (material == job.materials->end()) {
            hide_sign_glass = true;
        } else {
            const Look wanted = look_of(material->second);
            hide_sign_glass = !wanted.text && wanted.txd == "samproadsigns" && wanted.texture == "materialtext1";
        }
    }
    // Rebuild when text placement or the visibility of the sign's glass changes.
    const bool fresh = !ue::same(own.actor, job.actor) || !ue::there(own.mesh) || (texts & ~own.pushed) != 0 ||
                       (shown & ~own.shown) != 0 || hide_sign_glass != own.sign_glass_hidden;
    std::vector<std::pair<int, Look>> looks;  // by section
    for (size_t i = 0; i < mesh->sections.size(); ++i) {
        const runmesh::Section& s = mesh->sections[i];
        const auto it = job.materials->find(s.material);
        if (it == job.materials->end() && (!fresh || land)) continue;
        Look look{s.txd, s.texture, s.colour, nullptr};
        if (it != job.materials->end()) {
            const Look wanted = look_of(it->second);
            if (wanted.text || !wanted.texture.empty()) look = wanted;
            else if (wanted.colour) look.colour = wanted.colour;
        }
        if (waits(look)) job.result = Result::waiting;
        looks.emplace_back(static_cast<int>(i), look);
    }
    if (job.result == Result::waiting) return;
    if (fresh) {
        take_off_inner(job);  // the object has another actor now
        if (!g_mesh_component) g_mesh_component = ue::find_class("StaticMeshComponent");
        const uintptr_t turning = job.place == Place::pickup ? component_named(job.actor, g_mesh_component, "PickupMesh") : 0;
        std::vector<uintptr_t> parts;
        if (job.place != Place::pickup && !has_mesh(root)) parts = parts_of(job.actor, root);
        std::shared_ptr<const runmesh::Mesh> shape = mesh;
        if (texts || land) {
            auto moved = std::make_shared<runmesh::Mesh>(*mesh);
            if (land) lay_on_ground(*moved, shown, job.facing);
            push_texts(*moved, texts, job.facing);
            // Hide the open sign's glass only when it has text and no other server texture.
            if (hide_sign_glass) {
                for (runmesh::Section& section : moved->sections) {
                    if (section.material == 1 && !section.vertices.empty())
                        std::fill(section.vertices.begin(), section.vertices.end(), section.vertices.front());
                }
            }
            shape = std::move(moved);
        }
        own.mesh = ue::ref_to(add_mesh(job.actor, *shape));
        if (own.mesh.object && job.model == 2714 && texts && job.text_sort >= 0) {
            int32_t priority = job.text_sort;
            if (!ue::call(own.mesh.object, "SetTranslucentSortPriority", &priority, sizeof(priority)))
                SLOG("materials: cannot set text sort priority for sign %d", priority);
        }
        if (own.mesh.object) watch_slides(own.mesh, shape);
        own.pushed = texts;
        own.shown = shown;
        own.sign_glass_hidden = hide_sign_glass;
        own.actor = ue::ref_to(job.actor);
        if (!own.mesh.object) {
            job.result = Result::failed;
            return;
        }
        // The object is one of the game's, of a model it has: that one is not drawn, only what hangs on it.
        // A pickup's mesh turns: SA-MP's goes with it.
        const uintptr_t drawn = turning && attach_to(own.mesh.object, turning) ? turning : root;
        own.root = ue::ref_to(drawn);
        hide(drawn, true);
        for (const uintptr_t part : parts) {
            own.parts.push_back(ue::ref_to(part));
            hide(part, true);
        }
        float far_cm = (job.distance > 0 ? job.distance : mesh->distance) * sight::kSlider * 100;
        if (far_cm > 0) ue::call(own.mesh.object, "SetCullDistance", &far_cm, sizeof(far_cm));
    }
    for (const auto& [section, look] : looks) {
        std::string how;
        const runmesh::Section& s = mesh->sections[static_cast<size_t>(section)];
        const Done done = paint(own.mesh.object, section, look, fresh, false, how, &s);  // its mesh has both sides if need be
        tell("SA-MP's model", job.model, s.material, section, look, how, done);
    }
    job.result = Result::done;
}

void from_both_sides_inner(Job& job) {
    job.result = Result::not_ready;
    if (!g_mesh_component) g_mesh_component = ue::find_class("StaticMeshComponent");
    const uintptr_t root = mem::field<uintptr_t>(job.actor, off::kUeRootComponent);
    if (!g_mesh_component || !root) return;
    std::vector<uintptr_t> meshes;
    if (has_mesh(root)) meshes.push_back(root);
    else meshes = parts_of(job.actor, root);
    for (const uintptr_t mesh : meshes) {
        int32_t slots = 0;
        if (!has_mesh(mesh) || !ue::call(mesh, "GetNumMaterials", &slots, sizeof(slots))) continue;
        for (int32_t i = 0; i < slots && i < 256; ++i) {
            const uintptr_t material = material_in(mesh, i);
            const uintptr_t made = material ? two_sided(job.actor, material) : 0;
            if (made) set_material(mesh, i, made);
        }
    }
    job.result = Result::done;
}

void seen_up_to_inner(Job& job) {
    static uintptr_t drawn = 0;
    if (!drawn) drawn = ue::find_class("PrimitiveComponent");
    struct {
        uintptr_t cls;
        ue::Array<uintptr_t> out;
    } got{drawn, {}};
    static_assert(sizeof(got) == 24);
    job.result = Result::not_ready;
    if (!drawn || !ue::call(job.actor, "K2_GetComponentsByClass", &got, sizeof(got))) return;
    for (int32_t i = 0; i < got.out.count && i < 256; ++i) {
        const uintptr_t part = got.out.data[i];
        const uint32_t at = part ? ue::property(part, "LDMaxDrawDistance") : 0;
        const float now = at ? mem::field<float>(part, at) : 0;
        if (!part || (now > 0 && now <= job.distance)) continue;
        float centimetres = job.distance;
        ue::call(part, "SetCullDistance", &centimetres, sizeof(centimetres));
    }
    gamefiles::free_memory(got.out.data);
    job.result = Result::done;
}

struct WearJob {
    uintptr_t actor;
    const Wearing* what;
    Worn* worn;
    Result result;
};

void destroy(ue::Ref& component) {
    if (ue::there(component)) {
        uintptr_t itself = component.object;
        ue::call(itself, "K2_DestroyComponent", &itself, sizeof(itself));
    }
    component = {};
}

// On a bone, where its relative place says there.
bool attach(uintptr_t component, uintptr_t skeleton, const ue::Name& bone) {
    struct {
        uintptr_t parent;
        ue::Name socket;
        uint8_t location, rotation, scale;  // EAttachmentRule::KeepRelative
        bool weld, out;
    } p{skeleton, bone, 0, 0, 0, false, false};
    static_assert(sizeof(p) == 24);
    return ue::call(component, "K2_AttachToComponent", &p, sizeof(p)) && p.out;
}

bool place_there(uintptr_t component, const rot::Worn& place) {
    // K2_SetRelativeTransform(const FTransform& NewTransform, bool bSweep, FHitResult& SweepHitResult, bool bTeleport)
    struct alignas(16) {
        Transform to;
        uint8_t rest[208 - sizeof(Transform)] = {};
    } p;
    p.to.rotation[0] = place.rotation.x, p.to.rotation[1] = place.rotation.y;
    p.to.rotation[2] = place.rotation.z, p.to.rotation[3] = place.rotation.w;
    for (int i = 0; i < 3; ++i) p.to.translation[i] = place.location[i], p.to.scale[i] = place.scale[i];
    return ue::call(component, "K2_SetRelativeTransform", &p, sizeof(p));
}

struct HangJob {
    uintptr_t body, thing;
    const char *socket, *bone;
    const rot::Worn* place;
};

void hang_inner(const HangJob& job) {
    const uintptr_t skeleton = bones::skeleton_of(job.body), root = mem::field<uintptr_t>(job.thing, off::kUeRootComponent);
    struct {
        ue::Name name;
        bool there;
    } socket{};
    static_assert(sizeof(socket) == 12);
    ue::Name bone;
    if (!skeleton || !root || !ue::make_name(job.socket, socket.name) ||
        !ue::call(skeleton, "DoesSocketExist", &socket, sizeof(socket)) || socket.there)
        return;
    const bool done = bones::named(skeleton, job.bone, bone) && attach(root, skeleton, bone) && place_there(root, *job.place);
    static int told = 0;
    if (told++ < 20)
        SLOG("materials: %s %s %s", ue::name_of(job.thing).c_str(), done ? "hangs on" : "does not go on", job.bone);
}

void wear_inner(WearJob& job) {
    job.result = Result::not_ready;
    const Wearing& w = *job.what;
    const uintptr_t skeleton = bones::skeleton_of(job.actor);
    ue::Name bone;
    if (!skeleton || !bones::named(skeleton, w.bone, bone)) return;
    Transform place;
    place.rotation[0] = w.place.rotation.x, place.rotation[1] = w.place.rotation.y;
    place.rotation[2] = w.place.rotation.z, place.rotation[3] = w.place.rotation.w;
    for (int i = 0; i < 3; ++i) place.translation[i] = w.place.location[i], place.scale[i] = w.place.scale[i];
    const std::string name = sampmodels::model_name(w.model);
    const std::string path = name.empty() ? std::string() : pakindex::mesh_path(name);
    uintptr_t made = 0;
    const char* kind = "this game's";
    if (!path.empty()) {  // this game's mesh of it
        const uintptr_t mesh = ue::asset(pakindex::object_path(path));
        static uintptr_t cls = 0;
        if (!cls) cls = ue::find_class("StaticMeshComponent");
        made = mesh ? add_component(job.actor, cls, &place) : 0;
        if (made) {
            struct {
                uintptr_t mesh;
                bool out;
            } p{mesh, false};
            uint8_t none = 0;  // first of all: no shapes for the physics then
            ue::call(made, "SetCollisionEnabled", &none, sizeof(none));
            ue::call(made, "SetStaticMesh", &p, sizeof(p));
        }
    } else {  // the original's, with its textures
        kind = "the original's";
        std::shared_ptr<const runmesh::Mesh> mesh;
        const pictures::State state = pictures::mesh(w.model, mesh);
        if (state != pictures::State::ready) {
            job.result = state == pictures::State::waiting ? Result::waiting : Result::failed;
            return;
        }
        std::vector<Look> looks;
        for (const runmesh::Section& s : mesh->sections) {
            looks.push_back({s.txd, s.texture, s.colour, nullptr});
            if (waits(looks.back())) job.result = Result::waiting;
        }
        if (job.result == Result::waiting) return;
        made = add_mesh(job.actor, *mesh, &place);
        if (made) watch_slides(ue::ref_to(made), mesh);
        for (size_t i = 0; made && i < looks.size(); ++i) {
            std::string how;
            paint(made, static_cast<int>(i), looks[i], true, false, how, &mesh->sections[i]);
        }
    }
    if (!made) {
        job.result = Result::failed;
        return;
    }
    uint8_t movable = 2;  // EComponentMobility::Movable: a static one does not go on a moving parent
    ue::call(made, "SetMobility", &movable, sizeof(movable));
    ue::Ref mesh = ue::ref_to(made);
    if (!attach(made, skeleton, bone)) {
        destroy(mesh);
        SLOG("materials: model %d does not go on bone %s", w.model, w.bone.c_str());
        job.result = Result::failed;
        return;
    }
    destroy(job.worn->mesh);  // the one on the actor before
    job.worn->mesh = mesh;
    job.worn->actor = ue::ref_to(job.actor);
    static int told = 0;
    if (told++ < 100) SLOG("materials: model %d worn on bone %s, %s mesh", w.model, w.bone.c_str(), kind);
    job.result = Result::done;
}

void take_off_worn(WearJob& job) { destroy(job.worn->mesh), job.worn->actor = {}; }

bool guarded(WearJob* job, void (*what)(WearJob&)) {
    __try {
        what(*job);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool guarded(const HangJob& job) {
    __try {
        hang_inner(job);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool guarded(Job* job, void (*what)(Job&)) {
    __try {
        what(*job);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool g_broken = false;

Result run(Job& job, void (*what)(Job&)) {
    if (g_broken) return Result::failed;
    if (!job.actor || !ue::ready() || !pakindex::ready() || !pictures::settled()) return Result::waiting;
    if (guarded(&job, what)) return job.result;
    g_broken = true;
    SLOG("materials: working with Unreal's objects failed: no more materials and no more of SA-MP's objects");
    return Result::failed;
}

}  // namespace

void start() {
    if (g_started.exchange(true)) return;
    pictures::start();
    std::thread([] {
        auto* library = new rwmodel::Library();
        if (library->open(sprites::original_game(), sprites::samp_files())) g_library = library;  // kept while the game runs
        else delete library;
    }).detach();
}

Result apply(uintptr_t actor, int model, const std::map<int, msg::ObjectMaterial>& materials) {
    Job job{actor, model, &materials, Result::not_ready};
    return run(job, &apply_inner);
}

void from_both_sides(uintptr_t actor, int model) {
    if (!bothsides::drawn(model)) return;
    Job job{actor, model, nullptr, Result::not_ready};
    run(job, &from_both_sides_inner);
}

void seen_up_to(uintptr_t actor, float centimetres) {
    Job job{actor, -1, nullptr, Result::not_ready, centimetres};
    run(job, &seen_up_to_inner);
}

Result apply_own(uintptr_t actor, int model, const std::map<int, msg::ObjectMaterial>& materials, float distance, Own& own,
                 Facing facing, Place place, int text_sort) {
    Job job{actor, model, &materials, Result::not_ready, distance, &own, facing, place, text_sort};
    return run(job, &apply_own_inner);
}

namespace {

constexpr float kGeometryCm = 6.0f, kGeometryPart = 0.02f;  // apart by more than this, or this part of its size
std::unordered_map<int, Geometry> g_geometry;

struct GeometryJob {
    uintptr_t actor;
    int model;
    Geometry result;
};

void geometry_inner(GeometryJob& job) {
    job.result = Geometry::waiting;
    if (!g_mesh_component) g_mesh_component = ue::find_class("StaticMeshComponent");
    const uintptr_t root = mem::field<uintptr_t>(job.actor, off::kUeRootComponent);
    if (!g_mesh_component || !root) return;
    if (!ue::is_a(root, g_mesh_component)) {  // an actor of several parts (a Blueprint)
        job.result = Geometry::parts;
        return;
    }
    const uintptr_t asset = mem::field<uintptr_t>(root, off::kUeStaticMesh);
    if (!asset) {  // not loaded yet, or a Blueprint's root that has only its parts
        if (!parts_of(job.actor, root).empty()) job.result = Geometry::parts;
        return;
    }
    std::shared_ptr<const runmesh::Mesh> mesh;
    const pictures::State state = pictures::mesh(job.model, mesh);
    if (state == pictures::State::waiting) return;
    job.result = Geometry::same;  // unless it is known to be otherwise
    if (state == pictures::State::none || !mesh) return;
    struct {
        float min[3], max[3];
        uint8_t valid, pad[3];
    } box{};
    static_assert(sizeof(box) == 28);
    if (ue::params_size(asset, "GetBoundingBox") == sizeof(box)) {
        if (!ue::call(asset, "GetBoundingBox", &box, sizeof(box))) return;
    } else {
        struct {
            float origin[3], extent[3], radius;
        } b{};
        static_assert(sizeof(b) == 28);
        if (ue::params_size(asset, "GetBounds") != sizeof(b) || !ue::call(asset, "GetBounds", &b, sizeof(b))) return;
        for (int i = 0; i < 3; ++i) {
            box.min[i] = b.origin[i] - b.extent[i];
            box.max[i] = b.origin[i] + b.extent[i];
        }
        box.valid = 1;
    }
    if (!box.valid) return;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    bool any = false;
    for (const runmesh::Section& s : mesh->sections) {
        for (const runmesh::Vector& v : s.vertices) {
            const float c[3] = {v.x, v.y, v.z};
            for (int i = 0; i < 3; ++i) {
                lo[i] = std::min(lo[i], c[i]);
                hi[i] = std::max(hi[i], c[i]);
            }
            any = true;
        }
    }
    if (!any) return;
    float off_by = 0, size = 0;
    for (int i = 0; i < 3; ++i) {
        off_by = std::max({off_by, std::fabs(lo[i] - box.min[i]), std::fabs(hi[i] - box.max[i])});
        size = std::max(size, hi[i] - lo[i]);
    }
    const bool beam = std::any_of(mesh->sections.begin(), mesh->sections.end(), [](const runmesh::Section& s) { return s.beam; });
    const bool differs = beam || off_by > std::max(kGeometryCm, size * kGeometryPart);
    job.result = differs ? Geometry::differs : Geometry::same;
    if (!differs) pictures::forget_mesh(job.model);  // not wanted then, unless a text comes
    static int told = 0;
    if (differs && told++ < 300)
        SLOG("materials: model %d (%s): this game's mesh is off SA's by %.0f cm (size %.0f cm)%s: SA's is drawn", job.model,
             mesh->name.c_str(), off_by, size, beam ? ", a beam of light" : "");
}

bool guarded(GeometryJob* job) {
    __try {
        geometry_inner(*job);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

Geometry geometry(uintptr_t actor, int model) {
    const auto it = g_geometry.find(model);
    if (it != g_geometry.end()) return it->second;
    if (g_broken) return Geometry::same;
    if (!actor || !ue::ready() || !pakindex::ready() || !pictures::settled()) return Geometry::waiting;
    GeometryJob job{actor, model, Geometry::waiting};
    if (!guarded(&job)) job.result = Geometry::same;
    if (job.result != Geometry::waiting) g_geometry[model] = job.result;
    return job.result;
}

bool known_to_differ(int model) {
    const auto it = g_geometry.find(model);
    return it != g_geometry.end() && it->second == Geometry::differs;
}

bool pickup_size(uintptr_t actor, float scale) {
    if (g_broken || !actor || !ue::ready()) return false;
    if (!g_mesh_component) g_mesh_component = ue::find_class("StaticMeshComponent");
    const uintptr_t part = component_named(actor, g_mesh_component, "PickupMesh");
    if (!part) return false;
    struct {
        float x, y, z;
    } now{}, wanted{scale, scale, scale};
    ue::call(part, "K2_GetComponentScale", &now, sizeof(now));
    if (std::fabs(now.x - scale) < 0.001f && std::fabs(now.z - scale) < 0.001f) return true;
    static int told = 0;
    if (told < 6 && ++told) SLOG("materials: %s shows its pickup at %.2f, SA at %.2f", ue::name_of(actor).c_str(), now.x, scale);
    return ue::call(part, "SetWorldScale3D", &wanted, sizeof(wanted));
}

Result wear(uintptr_t actor, const Wearing& what, Worn& worn) {
    if (g_broken) return Result::failed;
    if (!actor || !ue::ready() || !pakindex::ready() || !pictures::settled()) return Result::waiting;
    WearJob job{actor, &what, &worn, Result::not_ready};
    if (guarded(&job, &wear_inner)) return job.result;
    g_broken = true;
    SLOG("materials: working with Unreal's objects failed: no more materials and no more of SA-MP's objects");
    return Result::failed;
}

void take_off(Worn& worn) {
    if (!worn.mesh.object || g_broken || !ue::ready()) return;
    WearJob job{worn.actor.object, nullptr, &worn, Result::not_ready};
    if (!guarded(&job, &take_off_worn)) SLOG("materials: a worn mesh did not come off");
}

bool put(Worn& worn, const rot::Worn& place) {
    return !g_broken && ue::ready() && ue::there(worn.mesh) && place_there(worn.mesh.object, place);
}

void hang_elsewhere(uintptr_t body, uintptr_t thing, const char* socket, const char* bone, const rot::Worn& place) {
    if (g_broken || !body || !thing || !ue::ready()) return;
    if (!guarded({body, thing, socket, bone, &place})) SLOG("materials: working with Unreal's objects failed on %s", socket);
}

bool where(const Worn& worn, rot::Quat& turn, float (&centimetres)[3]) {
    if (g_broken || !ue::ready() || !ue::there(worn.mesh)) return false;
    const auto* world = reinterpret_cast<const Transform*>(worn.mesh.object + off::kUeComponentToWorld);
    turn = {world->rotation[3], world->rotation[0], world->rotation[1], world->rotation[2]};
    std::copy(world->translation, world->translation + 3, centimetres);
    return true;
}

bool takes_finer() {
    __try {
        take_finer();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void refine() {
    static bool failed = false;
    if (failed || g_refining.empty() || !ue::ready() || takes_finer()) return;
    failed = true;
    SLOG("materials: a finer picture failed with an exception: the plain ones stay");
}

void slide(double seconds) {
    static bool failed = false;
    if (failed || g_sliding.empty() || slides_go_well(seconds)) return;
    failed = true;
    g_sliding.clear();
    SLOG("materials: the textures that move failed with an exception: they stay where they are");
}

void take_off(Own& own) {
    if (!own.mesh.object || g_broken || !ue::ready()) return;
    Job job{own.actor.object, 0, nullptr, Result::not_ready, 0, &own};
    if (!guarded(&job, &take_off_inner)) SLOG("materials: a mesh of SA-MP's did not come off its actor");
}

uintptr_t dress(uintptr_t component, uintptr_t parent, const std::vector<std::pair<const char*, uintptr_t>>& textures) {
    const uintptr_t dynamic = make_dynamic(component, 0, parent);
    for (const auto& [parameter, texture] : textures)
        if (dynamic && texture) set_texture(dynamic, parameter, texture);
    return dynamic;
}

bool hang(uintptr_t actor, const runmesh::Mesh& mesh, const float (&at)[3], Backdrop& out) {
    out = {};
    if (g_broken || !ue::ready() || !actor) return false;
    Transform place;
    std::copy(at, at + 3, place.translation);
    const uintptr_t component = add_mesh(actor, mesh, &place);
    if (!component) return false;
    out.mesh = ue::ref_to(component);
    uint8_t no_shadow = 0;
    ue::call(component, "SetCastShadow", &no_shadow, sizeof(no_shadow));
    return true;
}

// With the material Unreal shows its own windows in: no light changes it, it is seen from both sides.
bool shine(Backdrop& what, const pictures::Picture& picture, float brightness) {
    if (g_broken || !ue::ready() || !ue::there(what.mesh)) return false;
    if (!ue::there(what.paint)) {
        const uintptr_t window = ue::asset("/Engine/EngineMaterials/Widget3DPassThrough_Opaque.Widget3DPassThrough_Opaque");
        const uintptr_t dynamic = window ? make_dynamic(what.mesh.object, 0, window) : 0;
        Value tint;
        std::fill(tint.rgba, tint.rgba + 3, brightness);
        if (!dynamic || !ue::make_name("TintColorAndOpacity", tint.name) || !ue::call(dynamic, "SetVectorParameterValue", &tint, sizeof(tint)))
            return false;
        what.paint = ue::ref_to(dynamic);
    }
    const uintptr_t texture = textures::make(picture.image, what.mesh.object);
    return texture && set_texture(what.paint.object, "SlateUI", texture);
}

void take_off(Backdrop& what) {
    if (!g_broken && ue::ready() && ue::there(what.mesh)) {
        uintptr_t itself = what.mesh.object;
        ue::call(itself, "K2_DestroyComponent", &itself, sizeof(itself));
    }
    what = {};
}

}  // namespace sampde::materials
