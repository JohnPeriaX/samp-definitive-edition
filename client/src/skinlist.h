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

}  // namespace sampde::skinlist
