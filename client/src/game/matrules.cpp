#include "game/matrules.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <vector>

#include "game/glasspictures.h"
#include "game/twinpictures.h"

namespace sampde::matrules {
namespace {

// Found by laying every texture of SA beside the material this game has of that name.
constexpr Soft kSoft[] = {
    {"ab_curtain_shwr", 0.63f, nullptr},
    {"autoarrow_lae2", 1.0f, nullptr},
    {"blob1_lawn", 1.0f, nullptr},
    {"bobo_law", 0.67f, nullptr},
    {"crack_intkb:ws_corr_plastic", 0.52f, nullptr},
    {"crackfact_sfse:ws_corr_plastic", 0.52f, nullptr},
    {"crackfactdem_sfs:ws_corr_plastic", 0.52f, nullptr},
    {"desn2_alphabits:heliconcrete", 0.67f, nullptr},
    {"factory_sfse:ws_solarin", 0.9f, nullptr},
    {"genintintfastc:dinerfloor01_128", 0.67f, nullptr},
    {"lastat4_m", 1.0f, nullptr},
    {"lodscaffolding_sfx:ws_scaffoldscreen", 0.6f, nullptr},
    {"mp_apt1_win", 0.37f, nullptr},
    {"mp_cj_light", 1.0f, "SanAndreas/Textures/gta_int/Misc/T_mp_CJ_Light_BC"},  // the cone of light under a lamp
    {"newhubgrg1_sfse:ws_corr_plastic", 0.52f, nullptr},
    {"sancorn7", 0.62f, nullptr},
    {"shopping_acc:cj_gen_glass2", 1.0f, "SanAndreas/Textures/gta3/Tilables/T_CJ_GEN_GLASS2_industrialext_BC"},
    {"shopping_freezers:cj_gen_glass2", 1.0f, "SanAndreas/Textures/gta3/Tilables/T_CJ_GEN_GLASS2_industrialext_BC"},
    {"sl_hiriserail2", 0.8f, nullptr},
    {"stuffdirtcol", 1.0f, nullptr},
    {"vgnfence1_256", 0.84f, nullptr},
    {"wlinebits_law", 1.0f, nullptr},
    {"ws_skidmarks", 1.0f, nullptr},
    {"ws_smoked", 1.0f, nullptr},
};

// Pictures of gratings, fences and floors of bars, whichever dictionary they are in.
constexpr const char* kNets[] = {
    "chromegrill8", "fencekb_64h", "fire_esc_fence", "grating3", "metalfence3", "metalflooring", "metalflooring4",
    "metalflooring44-2", "metalgrid15-2", "pd_jail_door01", "pd_jail_door02", "pd_jail_door_top01", "safetymesh",
    "upt_fence_mesh", "vegasfence01_64", "vgnbarb1_256na", "ws_ irongate", "ws_ irongate_white", "ws_ irongate_yello",
};
constexpr Soft kPane{"", 1.0f, nullptr}, kNet{"", 1.0f, nullptr, Through::net};

// Laid on walls as decals here, though nothing of their picture is clear.
constexpr const char* kWhole[] = {
    "dirtywhite", "gun_target1", "gun_target2", "gun_target3", "gun_xtra1", "gun_xtra2", "gun_xtra4", "ja_marketsgnlae2",
    "mp_gun_man", "mp_gun_man1", "mp_gun_man2", "mp_gun_man3", "mp_gun_targets", "mp_sawmill", "tradecentre1",
    "was_scrpyd_sign_alv", "ws_gayflag1",
};
// Ground this game blends of two pictures, where SA's of that name is the second.
constexpr const char* kSecond[] = {
    "ce_ground03:dirttracksgrass256", "desgrassbrn_grn", "forestfloor_sones256", "forestfloorgrass", "grasstype4_forestblend",
    "grasstype4_mudblend",
};

// As this game's own materials have it, by what is in the names of its pictures.
constexpr Relief kWood{"gta_int/Tileables/T_AH_rywood_N", 6, 1}, kStone{"gta3/Tilables/T_Heliconcrete_N", 3, 1},
    kCloth{"Detail/T_Detail_Cloth_N", 9, 1}, kCarpet{"Detail/T_Detail_Carpet_N", 5, 3}, kMetal{"Detail/T_Detail_Metal_N", 6, 2};
constexpr struct {
    const char* part;
    const Relief* relief;
} kReliefs[] = {
    {"carpark", &kStone}, {"carp", &kCarpet},  {"rug", &kCarpet},   {"curtain", &kCloth}, {"cloth", &kCloth},   {"fabric", &kCloth},
    {"canvas", &kCloth},  {"wood", &kWood},    {"plank", &kWood},   {"timber", &kWood},   {"bark", &kWood},     {"conc", &kStone},
    {"cement", &kStone},  {"stone", &kStone},  {"brick", &kStone},  {"plaster", &kStone}, {"stucco", &kStone},  {"tarmac", &kStone},
    {"asph", &kStone},    {"pave", &kStone},   {"runway", &kStone}, {"road", &kStone},    {"rock", &kStone},    {"metal", &kMetal},
    {"steel", &kMetal},   {"alum", &kMetal},   {"wall", &kStone},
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
    const auto before = [](const char* a, const std::string& b) { return b.compare(a) > 0; };
    const auto pane = std::lower_bound(std::begin(kGlass), std::end(kGlass), pair, before);
    if (pane != std::end(kGlass) && pair == *pane) return &kPane;
    const auto net = std::lower_bound(std::begin(kNets), std::end(kNets), texture, before);
    return net != std::end(kNets) && texture == *net ? &kNet : nullptr;
}

const Twin* twin(const std::string& dictionary, const std::string& texture) {
    const std::string pair = dictionary + ":" + texture;
    const auto it = std::lower_bound(std::begin(kTwins), std::end(kTwins), pair, [](const Twin& a, const std::string& b) { return b.compare(a.pair) > 0; });
    return it != std::end(kTwins) && pair == it->pair ? &*it : nullptr;
}

const Relief* relief(const std::string& texture) {
    for (const auto& known : kReliefs)
        if (has(texture, known.part)) return known.relief;
    return nullptr;
}

Through through(const uint8_t* bgra, int width, int height, size_t pitch) {
    const auto alpha = [&](int x, int y) { return static_cast<int>(bgra[static_cast<size_t>(y) * pitch + static_cast<size_t>(x) * 4 + 3]); };
    constexpr int kSolid = 250, kSome = 26, kMost = 230;  // of 255
    constexpr int kAround = 2, kEven = 77;                // pixels each way, and how much the alpha may differ there
    size_t clear = 0, soft = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const int a = alpha(x, y);
            clear += a < kSolid;
            if (a <= kSome || a >= kMost) continue;
            int least = 255, most = 0;
            for (int v = std::max(0, y - kAround); v <= std::min(height - 1, y + kAround); ++v)
                for (int u = std::max(0, x - kAround); u <= std::min(width - 1, x + kAround); ++u) {
                    least = std::min(least, alpha(u, v));
                    most = std::max(most, alpha(u, v));
                }
            soft += most - least < kEven;
        }
    if (!clear) return Through::nothing;
    const size_t all = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (soft * 4 > all) return Through::glass;
    // As it is seen from afar: half clear nearly everywhere?
    constexpr int kCells = 16;
    if (std::min(width, height) < kCells * 2) return Through::cut;
    int half = 0;
    for (int cy = 0; cy < kCells; ++cy)
        for (int cx = 0; cx < kCells; ++cx) {
            const int x0 = cx * width / kCells, x1 = (cx + 1) * width / kCells, y0 = cy * height / kCells, y1 = (cy + 1) * height / kCells;
            long long sum = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) sum += alpha(x, y);
            const auto mean = static_cast<int>(sum / ((x1 - x0) * (y1 - y0)));
            half += mean > 38 && mean < 217;
        }
    return half * 10 >= kCells * kCells * 6 ? Through::net : Through::cut;
}

Change change(const std::string& base, bool both_sides, Through through, const std::string& dictionary, const std::string& texture) {
    Change c;
    const bool packed = has(base, "_p_base");  // roughness, metal and the like in one picture
    const bool blended = has(base, "trans") || has(base, "glass") || has(base, "additive") || has(base, "water") || has(base, "alpha");
    if (through == Through::glass && !blended) {
        // Its light comes from around it, not from itself.
        c.parent = both_sides ? "MI_Env_Trans_Base" : "CoreMaterials/M_Env_Trans";
        return c;
    }
    if (through == Through::net && has(base, "masked")) {
        if (!has(base, "fence")) c.parent = packed ? "MI_Env_Masked_Fence_P_Base" : "MI_Env_Masked_Fence_Base";
        return c;
    }
    if (has(base, "neon")) c.glow = kNeonGlow;
    else if (has(base, "emissive")) c.glow = kGlow;
    if (blended) return c;
    const auto begins = [&base](const char* with) { return base.rfind(with, 0) == 0; };
    const auto among = [](const auto& names, const std::string& name) {
        return std::any_of(std::begin(names), std::end(names), [&name](const char* n) { return name == n; });
    };
    const bool decal = has(base, "decal"), whole = !decal || among(kWhole, texture);
    if (begins("mi_terrain") || begins("m_terrain") || begins("mi_env_road") || has(base, "character") || (decal && whole && !has(base, "vehicle"))) {
        c.own_surface = true;
        c.second = among(kSecond, texture) || among(kSecond, dictionary + ":" + texture);
        c.parent = both_sides ? (packed ? "MI_Env_2sided_P_Base" : "MI_Env_2sided_Base") : packed ? "MI_Env_P_Base" : "MI_Env_Base";
    } else if ((decal && !has(base, "vehicle")) || begins("mi_foliage") || begins("mi_grass")) {
        c.own_surface = true;  // nor moved by the wind, nor laid on the wall behind
        c.parent = packed ? "MI_Env_Masked_P_Base" : "MI_Env_Masked_Base";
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
