#pragma once

// The characters of the story as skins. SA-MP gives them the ids GTA SA's peds.ide leaves empty (1..289) and its slots
// for special characters (290..299), all with a walk of their own. Not here: 300..311, the police of 0.3.7, which are in
// SA-MP's SAMP.ide.
namespace sampde::skinlist {

struct Skin {
    int id;
    const char* name;  // of its files
    const char* walk;  // its animation group
};

inline constexpr int kFirstSlot = 290;  // the special characters' slots, up to 299

inline constexpr Skin kStory[] = {
    {1, "truth", "man"},      {2, "maccer", "man"},    {3, "andre", "man"},      {4, "bbthin", "man"},
    {5, "bb", "fatman"},      {6, "emmet", "man"},     {8, "janitor", "man"},    {42, "jethro", "man"},
    {65, "kendl", "woman"},   {86, "ryder3", "man"},   {119, "sindaco", "man"},  {149, "smokev", "man"},
    {208, "suzie", "man"},    {265, "tenpen", "man"},  {266, "pulaski", "man"},  {267, "hern", "man"},
    {268, "dwayne", "man"},   {269, "smoke", "man"},   {270, "sweet", "man"},    {271, "ryder2", "man"},
    {272, "forelli", "man"},  {273, "tbone", "man"},   {289, "zero", "man"},     {290, "rose", "man"},
    {291, "paul", "man"},     {292, "cesar", "man"},   {293, "ogloc", "man"},    {294, "wuzimu", "man"},
    {295, "torino", "man"},   {296, "jizzy", "man"},   {297, "maddogg", "man"},  {298, "cat", "man"},
    {299, "claude", "man"},
};

// Skins SA-MP has and this game has no body for, as the nearest one it has: the police of 0.3.7 as this game's police
// (the women as the men of the same force), the desert sheriff as the country sheriff, and those of the story as the ped
// that looks most like them. 74 is no skin of SA-MP either: there it is CJ.
struct Like {
    int id, as;
};
inline constexpr Like kLike[] = {
    {5, 4}, {208, 118}, {299, 125},                              // bb -> bbthin, suzie -> triadb, claude -> vmaff2
    {74, 0},
    {288, 283},                                                  // dsher -> csher
    {300, 280}, {301, 281}, {302, 282}, {303, 280}, {304, 280},  // lapdna sfpdna lvpdna lapdpc lapdpd
    {305, 282}, {306, 280}, {307, 282}, {308, 274}, {309, 282},  // lvpdpc wfyclpd vbfycpd wfyclem wfycllv
    {310, 283}, {311, 283},                                      // csherna dsherna
};
constexpr int like(int id) {  // -1: there is none
    for (const Like& l : kLike)
        if (l.id == id) return l.as;
    return -1;
}

}  // namespace sampde::skinlist
