#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>

#include "game/memory.h"
#include "game/offsets.h"

// Unreal's own objects in this game (UE 4.26): its object array and name pool read in place, and calls of the
// functions Blueprints may call, by name, through ProcessEvent. Game thread only.
namespace sampde::ue {

bool ready();  // the object array is there and no call has failed

const std::string& name_text(int32_t index);  // a name of the pool, without its number
inline uintptr_t class_of(uintptr_t object) { return mem::field<uintptr_t>(object, off::kUeClass); }
inline uintptr_t outer_of(uintptr_t object) { return mem::field<uintptr_t>(object, off::kUeOuter); }
inline const std::string& name_of(uintptr_t object) { return name_text(mem::field<int32_t>(object, off::kUeName)); }
bool is_a(uintptr_t object, uintptr_t cls);
uintptr_t find_class(const char* name);  // the UClass of that name, 0 = none; walks every object, so keep it

// fn(object) for every object that is alive: not pending kill, not a class default, not being destroyed.
template <typename Fn>
void for_each_object(Fn&& fn) {
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    const int32_t count = mem::at<int32_t>(off::kUeObjectCount);
    if (!chunks) return;
    for (int32_t i = 0; i < count; ++i) {
        const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[i >> 16];
        if (!chunk) {
            i |= 0xffff;
            continue;
        }
        const uintptr_t item = chunk + static_cast<uintptr_t>(i & 0xffff) * off::kUeObjectItemSize;
        const uintptr_t object = mem::field<uintptr_t>(item, 0);
        if (!object || (mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying)) continue;
        if (mem::field<uint32_t>(object, off::kUeObjectFlags) & off::kUeObjectNotLive) continue;
        fn(object);
    }
}

// Where an actor is: its root component, in the game's metres. False: it has no root.
bool actor_position(uintptr_t actor, float out[3]);

uint32_t property(uintptr_t object, const char* name);  // where a property of its class lies in it, 0: it has none
uintptr_t function_of(uintptr_t cls, const char* name);  // the UFunction, also of the classes above; 0 = none
// ProcessEvent of that function with these parameters, if the function has exactly params_size bytes of them.
// A fault turns all calls off.
bool call(uintptr_t object, const char* function, void* params, uint16_t params_size);
uint16_t params_size(uintptr_t object, const char* function);  // 0: no such function
// The function is there and `params_size` is the size of the C++ struct of its parameters: what call() takes.
bool takes(uintptr_t object, const char* function, uint16_t params_size);

// Unreal's own types as functions take and give them.
struct Name {
    int32_t index = 0, number = 0;
    bool operator==(const Name& o) const { return index == o.index && number == o.number; }
};
struct String {  // an FString Unreal only reads: it copies it
    const wchar_t* data = nullptr;
    int32_t count = 0, room = 0;
};
template <typename T>
struct Array {  // a TArray Unreal made: gamefiles::free_memory(data) when done
    T* data = nullptr;
    int32_t count = 0, room = 0;
};

// An object's slot in the object array, and whether that slot still holds that address, alive. Never enough by itself
// for a pointer kept across frames: Unreal gives the memory and the slot of an object that is gone to a new one.
int32_t index_of(uintptr_t object);
bool alive(uintptr_t object, int32_t index);
uintptr_t pointed_at(uintptr_t weak);  // what an FWeakObjectPtr of the game's leads to, 0: that is gone

// A pointer to keep across frames: the new object has another name ("GTASMActor_123").
struct Ref {
    uintptr_t object = 0;
    int32_t index = -1;
    Name name;
};
Ref ref_to(uintptr_t object);
bool there(const Ref& ref);                           // it still is, alive
inline bool same(const Ref& ref, uintptr_t object) { return object && ref.object == object && there(ref); }

// What is remembered of classes. Those of Blueprints go with the maps that use them, and another may get the address.
template <typename T>
class ByClass {
public:
    // find(): it, for a class not seen yet.
    template <typename Fn>
    T get(uintptr_t cls, Fn&& find) {
        const Name name = mem::field<Name>(cls, off::kUeName);
        const auto it = known_.find(cls);
        if (it != known_.end() && it->second.first == name) return it->second.second;
        const T value = find();
        known_[cls] = {name, value};
        return value;
    }

private:
    std::unordered_map<uintptr_t, std::pair<Name, T>> known_;
};

std::string language();                               // the one the game's texts are in: "en", "pt-BR"; "" = not known
uintptr_t default_object(const char* cls);           // Default__<cls>, e.g. of KismetSystemLibrary; 0 = none
bool make_name(const std::string& text, Name& out);  // FName of a text (KismetStringLibrary.Conv_StringToName)
std::string text_of(const Name& name);               // with its number, as Unreal writes it
// The asset at "/Game/<package>.<name>", loaded if it is not (KismetSystemLibrary.LoadAsset_Blocking); 0 = none.
uintptr_t load_object(const std::string& path);
// The same, asked for again and again: Unreal lets go of one that nothing uses any more, then it is loaded anew.
uintptr_t asset(const std::string& path);
// Runs a console command, e.g. "r.DepthOfFieldQuality 0" (KismetSystemLibrary.ExecuteConsoleCommand); `world`: any
// object in the world, an actor.
bool console(uintptr_t world, const std::wstring& command);

}  // namespace sampde::ue
