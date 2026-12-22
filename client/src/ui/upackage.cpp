#include "ui/upackage.h"

namespace sampde::upackage {
namespace {

constexpr uint32_t kTag = 0x9E2A83C1;
constexpr uint32_t kFilterEditorOnly = 0x80000000;  // a package flag: cooked, without what only the editor needs
constexpr int32_t kMost = 200000;                   // names, imports, exports

struct Raw {
    const uint8_t* base;
    size_t size, at = 0;
    bool ok = true;

    bool has(size_t n) {
        if (ok && at <= size && size - at >= n) return true;
        ok = false;
        return false;
    }
    template <typename T>
    T get() {
        T v{};
        if (!has(sizeof(T))) return v;
        std::memcpy(&v, base + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    int32_t i32() { return get<int32_t>(); }
    void skip(size_t n) {
        if (has(n)) at += n;
    }
    void go(int32_t to) {
        if (to < 0 || static_cast<size_t>(to) > size) ok = false;
        else at = static_cast<size_t>(to);
    }
    std::string text() {
        const int32_t n = i32();
        std::string s;
        if (n > 0 && has(static_cast<size_t>(n))) {
            s.assign(reinterpret_cast<const char*>(base + at), static_cast<size_t>(n) - 1);
            at += static_cast<size_t>(n);
        } else if (n < 0 && n > -(1 << 20) && has(static_cast<size_t>(-n) * 2)) {
            for (int32_t i = 0; i < -n - 1; ++i) s.push_back(base[at + 2 * i + 1] ? '?' : static_cast<char>(base[at + 2 * i]));
            at += static_cast<size_t>(-n) * 2;
        } else if (n != 0) {
            ok = false;
        }
        return s;
    }
};

}  // namespace

bool Package::read(const Bytes& uasset) {
    names.clear();
    imports.clear();
    exports.clear();
    Raw r{uasset.data(), uasset.size()};
    if (r.get<uint32_t>() != kTag) return false;
    r.skip(16);  // the versions of the file: legacy, UE3, UE4, licensee
    const int32_t versions = r.i32();
    if (versions < 0 || versions > 1000) return false;
    r.skip(static_cast<size_t>(versions) * 20);
    const int32_t header = r.i32();
    r.text();  // the folder in the editor
    if (!(r.get<uint32_t>() & kFilterEditorOnly)) return false;
    const int32_t name_count = r.i32(), name_at = r.i32();
    r.skip(8);  // text to translate
    const int32_t export_count = r.i32(), export_at = r.i32(), import_count = r.i32(), import_at = r.i32();
    const auto fits = [](int32_t n) { return n >= 0 && n <= kMost; };
    if (!r.ok || !fits(name_count) || !fits(import_count) || !fits(export_count)) return false;

    r.go(name_at);
    names.reserve(static_cast<size_t>(name_count));
    for (int32_t i = 0; i < name_count && r.ok; ++i) {
        names.push_back(r.text());
        r.skip(4);  // its hashes
    }
    r.go(import_at);
    for (int32_t i = 0; i < import_count && r.ok; ++i) {
        r.skip(8);  // the package of its class
        Import m;
        const int32_t cls = r.i32(), cls_number = r.i32();
        m.cls = name(cls, cls_number);
        m.outer = r.i32();
        const int32_t own = r.i32(), own_number = r.i32();
        m.name = name(own, own_number);
        imports.push_back(std::move(m));
    }
    r.go(export_at);
    for (int32_t i = 0; i < export_count && r.ok; ++i) {
        const int32_t cls = r.i32();
        r.skip(12);  // super, template, outer
        const int32_t own = r.i32(), own_number = r.i32();
        r.skip(4);  // flags
        const int64_t size = r.get<int64_t>(), at = r.get<int64_t>();
        r.skip(12 + 16 + 4 + 8 + 4 + 16);
        if (size < 0 || at < header) return false;
        Export e;
        if (cls < 0 && static_cast<size_t>(-cls) <= imports.size()) e.cls = imports[static_cast<size_t>(-cls) - 1].name;
        e.name = name(own, own_number);
        e.at = static_cast<uint64_t>(at - header);
        e.size = static_cast<uint64_t>(size);
        exports.push_back(std::move(e));
    }
    return r.ok;
}

std::string Package::name(int32_t index, int32_t number) const {
    if (index < 0 || static_cast<size_t>(index) >= names.size()) return {};
    const std::string& s = names[static_cast<size_t>(index)];
    return number > 0 ? s + "_" + std::to_string(number - 1) : s;
}

std::string Package::package_of(int32_t object) const {
    if (object >= 0 || static_cast<size_t>(-static_cast<int64_t>(object)) > imports.size()) return {};
    const Import* m = &imports[static_cast<size_t>(-object) - 1];
    for (int depth = 0; m->outer < 0 && depth < 8; ++depth) {
        if (static_cast<size_t>(-static_cast<int64_t>(m->outer)) > imports.size()) return {};
        m = &imports[static_cast<size_t>(-m->outer) - 1];
    }
    return m->name;
}

std::string Package::class_of(int32_t object) const {
    return object < 0 && static_cast<size_t>(-static_cast<int64_t>(object)) <= imports.size() ? imports[static_cast<size_t>(-object) - 1].cls
                                                                                              : std::string();
}

const Export* Package::find(const char* cls) const {
    for (const Export& e : exports)
        if (e.cls == cls) return &e;
    return nullptr;
}

bool next(Reader& r, Property& out) {
    out = Property{};
    out.name = r.name();
    if (!r.ok || out.name.empty() || out.name == "None") return false;
    out.type = r.name();
    const int32_t size = r.i32();
    r.i32();  // its place in an array of the class
    if (out.type == "StructProperty") {
        out.kind = r.name();
        r.skip(16);
    } else if (out.type == "BoolProperty") {
        out.on = r.get<uint8_t>() != 0;
    } else if (out.type == "ByteProperty" || out.type == "EnumProperty" || out.type == "ArrayProperty" || out.type == "SetProperty") {
        out.kind = r.name();
    } else if (out.type == "MapProperty") {
        out.kind = r.name();
        r.name();
    }
    if (r.get<uint8_t>()) r.skip(16);
    if (size < 0 || !r.has(static_cast<uint64_t>(size))) {
        r.ok = false;
        return false;
    }
    out.data = r.p;
    out.size = static_cast<size_t>(size);
    r.p += size;
    return true;
}

}  // namespace sampde::upackage
