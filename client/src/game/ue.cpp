#include "game/ue.h"

#include <windows.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

#include "hooks.h"
#include "log.h"

namespace sampde::ue {
namespace {

std::unordered_map<int32_t, std::string> g_names;
std::unordered_map<std::string, ByClass<uintptr_t>> g_functions;  // by name
bool g_broken = false;

using ProcessEvent = void(__fastcall*)(uintptr_t object, uintptr_t function, void* params);

bool guarded(ProcessEvent fn, uintptr_t object, uintptr_t function, void* params) {
    __try {
        fn(object, function, params);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

bool ready() { return !g_broken && mem::at<uintptr_t>(off::kUeObjects) && mem::at<int32_t>(off::kUeObjectCount) > 0; }

std::string language() {
    static const bool known = hooks::check("FInternationalization::Get", &mem::at<uint8_t>(off::kFnInternationalization),
                                           off::kSigInternationalization);
    const uintptr_t all = known ? mem::fn<uintptr_t (*)()>(off::kFnInternationalization)() : 0;
    const uintptr_t culture = all ? mem::field<uintptr_t>(all, off::kLanguageNow) : 0;
    if (!culture) return {};
    const String name = mem::field<String>(culture, off::kLanguageName);
    std::string out;
    for (int32_t i = 0; name.data && i < std::min(name.count, 32) && name.data[i]; ++i) out += static_cast<char>(name.data[i]);
    return out;
}

const std::string& name_text(int32_t index) {
    const auto it = g_names.find(index);
    if (it != g_names.end()) return it->second;
    std::string text;
    const uint32_t block = static_cast<uint32_t>(index) >> 16;
    const uintptr_t offset = (static_cast<uint32_t>(index) & 0xffff) * 2;
    const uintptr_t memory = block < off::kUeNameBlocks ? mem::at<uintptr_t>(off::kUeNamePool + 8 * block) : 0;
    if (memory) {
        const uint16_t header = mem::field<uint16_t>(memory, offset);
        const int length = header >> 6;
        const uintptr_t chars = memory + offset + 2;
        for (int i = 0; i < length; ++i)
            text.push_back(header & 1 ? static_cast<char>(reinterpret_cast<const wchar_t*>(chars)[i])
                                      : reinterpret_cast<const char*>(chars)[i]);
    }
    return g_names.emplace(index, std::move(text)).first->second;
}

bool is_a(uintptr_t object, uintptr_t cls) {
    for (uintptr_t c = object ? class_of(object) : 0; c; c = mem::field<uintptr_t>(c, off::kUeSuper))
        if (c == cls) return true;
    return false;
}

uintptr_t find_class(const char* name) {
    uintptr_t found = 0;
    for_each_object([&](uintptr_t o) {
        if (!found && name_of(o) == name && name_of(class_of(o)) == "Class") found = o;
    });
    return found;
}

bool actor_position(uintptr_t actor, float out[3]) {
    const uintptr_t root = mem::field<uintptr_t>(actor, off::kUeRootComponent);
    if (!root) return false;
    const float* t = reinterpret_cast<const float*>(root + off::kUeComponentToWorld + off::kUeTranslation);
    out[0] = t[0] / 100.0f;  // Unreal's centimetres, its y the other way
    out[1] = -t[1] / 100.0f;
    out[2] = t[2] / 100.0f;
    return true;
}

uint32_t property(uintptr_t object, const char* name) {
    static std::unordered_map<std::string, ByClass<uint32_t>> known;
    const uintptr_t cls = class_of(object);
    return known[name].get(cls, [&]() -> uint32_t {
        for (uintptr_t c = cls; c; c = mem::field<uintptr_t>(c, off::kUeSuper)) {
            int n = 0;
            for (uintptr_t f = mem::field<uintptr_t>(c, off::kUeProperties); f && n < 4000; f = mem::field<uintptr_t>(f, off::kUePropertyNext), ++n)
                if (name_text(mem::field<int32_t>(f, off::kUePropertyName)) == name) return mem::field<uint32_t>(f, off::kUePropertyAt);
        }
        return 0;
    });
}

uintptr_t function_of(uintptr_t cls, const char* name) {
    return g_functions[name].get(cls, [&]() -> uintptr_t {
        for (uintptr_t c = cls; c; c = mem::field<uintptr_t>(c, off::kUeSuper)) {
            int n = 0;
            for (uintptr_t f = mem::field<uintptr_t>(c, off::kUeChildren); f && n < 4000; f = mem::field<uintptr_t>(f, off::kUeNext), ++n)
                if (name_of(f) == name && name_of(class_of(f)) == "Function") return f;
        }
        return 0;
    });
}

// Unreal counts to the end of the last parameter, the C++ struct of them also has the padding after it, up to its
// alignment: 153 and 160 when a bool comes last.
bool size_fits(uint16_t size, uint16_t params_size) {
    bool fits = size == params_size;
    for (uint16_t to = 2; to <= 16 && !fits; to *= 2) fits = static_cast<uint16_t>((size + to - 1) / to * to) == params_size;
    return fits;
}

bool call(uintptr_t object, const char* function, void* params, uint16_t params_size) {
    if (g_broken || !object) return false;
    const uintptr_t fn = function_of(class_of(object), function);
    if (!fn) return false;
    const uint16_t size = mem::field<uint16_t>(fn, off::kUeFunctionParamsSize);
    if (!size_fits(size, params_size)) {
        static std::set<std::string> told;
        if (told.size() < 40 && told.insert(function).second)
            SLOG("ue: %s takes %u bytes, not %u: not called", function, size, params_size);
        return false;
    }
    const uintptr_t vtable = mem::field<uintptr_t>(object, 0);
    const auto process_event = reinterpret_cast<ProcessEvent>(mem::field<uintptr_t>(vtable, off::kVtProcessEvent));
    if (!guarded(process_event, object, fn, params)) {
        g_broken = true;
        SLOG("ue: %s on %s faulted: no more calls of Unreal's functions", function, name_of(object).c_str());
        return false;
    }
    return true;
}

uint16_t params_size(uintptr_t object, const char* function) {
    const uintptr_t fn = object && !g_broken ? function_of(class_of(object), function) : 0;
    return fn ? mem::field<uint16_t>(fn, off::kUeFunctionParamsSize) : 0;
}

bool takes(uintptr_t object, const char* function, uint16_t size) {
    const uint16_t runtime = params_size(object, function);
    return runtime && size_fits(runtime, size);
}

int32_t index_of(uintptr_t object) { return object ? mem::field<int32_t>(object, 0xC) : -1; }  // UObjectBase

bool alive(uintptr_t object, int32_t index) {
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    if (!object || !chunks || index < 0 || index >= mem::at<int32_t>(off::kUeObjectCount)) return false;
    const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[index >> 16];
    if (!chunk) return false;
    const uintptr_t item = chunk + static_cast<uintptr_t>(index & 0xffff) * off::kUeObjectItemSize;
    return mem::field<uintptr_t>(item, 0) == object && !(mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying);
}

uintptr_t pointed_at(uintptr_t weak) {
    const int32_t index = mem::field<int32_t>(weak, 0), serial = mem::field<int32_t>(weak, 4);
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    if (!serial || !chunks || index < 0 || index >= mem::at<int32_t>(off::kUeObjectCount)) return 0;
    const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[index >> 16];
    if (!chunk) return 0;
    const uintptr_t item = chunk + static_cast<uintptr_t>(index & 0xffff) * off::kUeObjectItemSize;
    const bool same = mem::field<int32_t>(item, off::kUeItemSerial) == serial;
    return same && !(mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying) ? mem::field<uintptr_t>(item, 0) : 0;
}

Ref ref_to(uintptr_t object) {
    return object ? Ref{object, index_of(object), mem::field<Name>(object, off::kUeName)} : Ref{};
}

bool there(const Ref& ref) { return alive(ref.object, ref.index) && mem::field<Name>(ref.object, off::kUeName) == ref.name; }

uintptr_t default_object(const char* cls) {
    static std::map<std::string, uintptr_t> found;
    const std::string want = std::string("Default__") + cls;
    const auto it = found.find(want);
    if (it != found.end()) return it->second;
    uintptr_t object = 0;
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    const int32_t count = mem::at<int32_t>(off::kUeObjectCount);
    for (int32_t i = 0; chunks && i < count && !object; ++i) {
        const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[i >> 16];
        if (!chunk) {
            i |= 0xffff;
            continue;
        }
        const uintptr_t item = chunk + static_cast<uintptr_t>(i & 0xffff) * off::kUeObjectItemSize;
        const uintptr_t o = mem::field<uintptr_t>(item, 0);
        if (o && !(mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying) && name_of(o) == want) object = o;
    }
    if (object) found.emplace(want, object);  // a class default object stays as long as the game runs
    return object;
}

bool make_name(const std::string& text, Name& out) {
    static std::unordered_map<std::string, Name> made;
    const auto it = made.find(text);
    if (it != made.end()) {
        out = it->second;
        return true;
    }
    const uintptr_t library = default_object("KismetStringLibrary");
    if (!library) return false;
    const std::wstring wide(text.begin(), text.end());
    struct {
        String in;
        Name out;
    } p;
    p.in.data = wide.c_str();
    p.in.count = p.in.room = static_cast<int32_t>(wide.size()) + 1;
    if (!call(library, "Conv_StringToName", &p, sizeof(p))) return false;
    made.emplace(text, p.out);
    out = p.out;
    return true;
}

std::string text_of(const Name& name) {
    std::string s = name_text(name.index);
    if (name.number) s += "_" + std::to_string(name.number - 1);
    return s;
}

uintptr_t load_object(const std::string& path) {
    const uintptr_t library = default_object("KismetSystemLibrary");
    Name name;
    if (!library || !make_name(path, name)) return 0;
    struct SoftObjectPtr {  // TPersistentObjectPtr<FSoftObjectPath>
        int32_t weak_index = -1, weak_serial = 0;
        int32_t tag = 0, pad = 0;
        Name path;
        String sub_path;
    };
    static_assert(sizeof(SoftObjectPtr) == 40);
    struct {
        SoftObjectPtr asset;
        uintptr_t out = 0;
    } p;
    p.asset.path = name;
    if (!call(library, "LoadAsset_Blocking", &p, sizeof(p))) return 0;
    return p.out;
}

uintptr_t asset(const std::string& path) {
    static std::unordered_map<std::string, Ref> loaded;  // object 0: there is none
    const auto it = loaded.find(path);
    if (it != loaded.end() && (!it->second.object || there(it->second))) return it->second.object;
    const uintptr_t object = load_object(path);
    loaded[path] = ref_to(object);
    return object;
}

bool console(uintptr_t world, const std::wstring& command) {
    const uintptr_t library = default_object("KismetSystemLibrary");
    if (!library || !world) return false;
    struct {
        uintptr_t world;
        String command;
        uintptr_t player;
    } p{world, {command.c_str(), static_cast<int32_t>(command.size() + 1), static_cast<int32_t>(command.size() + 1)}, 0};
    static_assert(sizeof(p) == 32);
    return call(library, "ExecuteConsoleCommand", &p, sizeof(p));
}

}  // namespace sampde::ue
