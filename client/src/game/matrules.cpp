#include "game/matrules.h"

#include <algorithm>

namespace sampde::matrules {
namespace {

// Found by laying every texture of SA beside the material this game has of that name.
constexpr Soft kSoft[] = {
    {"ab_curtain_shwr", 0.63f, nullptr},
    {"bobo_law", 0.67f, nullptr},
    {"crackfact_sfse:ws_corr_plastic", 0.52f, nullptr},
    {"crackfactdem_sfs:ws_corr_plastic", 0.52f, nullptr},
    {"desn2_alphabits:heliconcrete", 0.67f, nullptr},
    {"factory_sfse:ws_solarin", 0.9f, nullptr},
    {"genintintfastc:dinerfloor01_128", 0.67f, nullptr},
    {"lodscaffolding_sfx:ws_scaffoldscreen", 0.6f, nullptr},
    {"mp_apt1_win", 0.37f, nullptr},
    {"mp_cj_light", 1.0f, "SanAndreas/Textures/gta_int/Misc/T_mp_CJ_Light_BC"},  // the cone of light under a lamp
    {"newhubgrg1_sfse:ws_corr_plastic", 0.52f, nullptr},
    {"sancorn7", 0.62f, nullptr},
    {"shopping_acc:cj_gen_glass2", 1.0f, "SanAndreas/Textures/gta3/Tilables/T_CJ_GEN_GLASS2_industrialext_BC"},
    {"shopping_freezers:cj_gen_glass2", 1.0f, "SanAndreas/Textures/gta3/Tilables/T_CJ_GEN_GLASS2_industrialext_BC"},
    {"sl_hiriserail2", 0.8f, nullptr},
    {"vgnfence1_256", 0.84f, nullptr},
};

// This game's bulbs, shop windows and signs shine five to fifty times as bright as their picture, for the dark rooms
// and nights they stand in. On a wall of the server's that is a white hole with a halo.
constexpr float kGlow = 1.2f;
constexpr float kNeonGlow = 3.0f;

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

}  // namespace

const Soft* soft(const std::string& dictionary, const std::string& texture) {
    const std::string pair = dictionary + ":" + texture;
    for (const Soft& s : kSoft)
        if (texture == s.pair || pair == s.pair) return &s;
    return nullptr;
}

Change change(const std::string& base, bool both_sides, bool see_through) {
    Change c;
    const bool packed = has(base, "_p_base");  // roughness, metal and the like in one picture
    const bool blended = has(base, "trans") || has(base, "glass") || has(base, "additive") || has(base, "water") ||
                         has(base, "decal") || has(base, "alpha");
    if (see_through && !blended) {
        // Its light comes from around it, not from itself.
        c.parent = both_sides ? "MI_Env_Trans_Base" : "CoreMaterials/M_Env_Trans";
        return c;
    }
    if (has(base, "neon")) c.glow = kNeonGlow;
    else if (has(base, "emissive")) c.glow = kGlow;
    if (blended) return c;
    if (base.rfind("mi_terrain_worldtile", 0) == 0) {
        c.own_surface = true;
        c.parent = both_sides ? (packed ? "MI_Env_2sided_P_Base" : "MI_Env_2sided_Base") : packed ? "MI_Env_P_Base" : "MI_Env_Base";
    } else if (both_sides && (base == "mi_env_p_base" || base == "mi_env_detail_p_base")) {
        c.parent = "MI_Env_2sided_P_Base";
    } else if (both_sides && base == "mi_env_base") {
        c.parent = "MI_Env_2sided_Base";
    } else if (both_sides && base == "mi_emissive_p_base") {
        c.parent = "MI_Emissive_2Sided_P_Base";
    } else if (both_sides && base == "mi_emissive_base") {
        c.parent = "MI_Emissive_2Sided_Base";
    }
    return c;
}

const char* from_both_sides(const std::string& base) {
    constexpr const char* kPairs[][2] = {
        {"mi_env_p_base", "MI_Env_2sided_P_Base"},
        {"mi_env_base", "MI_Env_2sided_Base"},
        {"mi_env_detail_p_base", "MI_Env_Detail_2sided_P_Base"},
        {"mi_env_detail_base", "MI_Env_Detail_2sided_Base"},
        {"mi_emissive_p_base", "MI_Emissive_2Sided_P_Base"},
        {"mi_emissive_base", "MI_Emissive_2Sided_Base"},
    };
    for (const auto& pair : kPairs)
        if (base == pair[0]) return pair[1];
    return nullptr;
}

float turned_down(float r, float g, float b, float most) {
    const float now = std::max({r, g, b});
    return most > 0 && now > most ? most / now : 1.0f;
}

}  // namespace sampde::matrules
