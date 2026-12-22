#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Cooked packages of Unreal 4.26 as this game has them: a .uasset with the names, imports and exports, a .uexp with what
// the exports are. Enough to find an object, its tagged properties, and the start of its binary part.
namespace sampde::upackage {

using Bytes = std::vector<uint8_t>;

struct Import {
    std::string cls, name;
    int32_t outer = 0;
};
struct Export {
    std::string cls, name;  // cls: empty when the class is one of this package
    uint64_t at = 0, size = 0;  // in the .uexp
};

struct Package {
    std::vector<std::string> names;
    std::vector<Import> imports;
    std::vector<Export> exports;

    bool read(const Bytes& uasset);  // false: not such a package
    std::string name(int32_t index, int32_t number) const;
    // An object as the exports name it: the package it is in, "/Game/..."; empty: none, or one of this package.
    std::string package_of(int32_t object) const;
    std::string class_of(int32_t object) const;  // of an import; empty: none
    const Export* find(const char* cls) const;   // the first export of that class
};

// The bytes of an export one after another; past the end everything is zero and `ok` false.
struct Reader {
    const Package* package = nullptr;
    const uint8_t* p = nullptr;
    const uint8_t* end = nullptr;
    bool ok = true;

    Reader(const Package& of, const Bytes& uexp, const Export& e) : package(&of), p(uexp.data()), end(uexp.data()) {
        ok = e.at <= uexp.size() && e.size <= uexp.size() - e.at;
        if (ok) p += e.at, end = p + e.size;
    }
    Reader(const Package& of, const uint8_t* from, const uint8_t* to) : package(&of), p(from), end(to) {}

    bool has(uint64_t n) {
        if (ok && static_cast<uint64_t>(end - p) >= n) return true;
        ok = false;
        return false;
    }
    template <typename T>
    T get() {
        T v{};
        if (!has(sizeof(T))) return v;
        std::memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return v;
    }
    void skip(uint64_t n) {
        if (has(n)) p += n;
    }
    int32_t i32() { return get<int32_t>(); }
    float f32() { return get<float>(); }
    bool flag() { return get<uint32_t>() != 0; }
    std::string name() {
        const int32_t index = i32(), number = i32();
        return ok ? package->name(index, number) : std::string();
    }
    std::string text() {  // an FString; of one in UTF-16 nothing is kept
        const int32_t n = i32();
        std::string s;
        if (n > 0 && has(static_cast<uint64_t>(n))) s.assign(reinterpret_cast<const char*>(p), static_cast<size_t>(n) - 1);
        skip(n >= 0 ? static_cast<uint64_t>(n) : static_cast<uint64_t>(-static_cast<int64_t>(n)) * 2);
        return s;
    }
    // A count of things of that size, none when there cannot be as many.
    uint32_t count(uint64_t each) {
        const int32_t n = i32();
        if (n < 0 || !has(static_cast<uint64_t>(n) * each)) ok = false;
        return ok ? static_cast<uint32_t>(n) : 0;
    }
};

struct Property {
    std::string name, type, kind;  // kind: of a struct or an enum, or of what is in an array
    bool on = false;               // the value of a BoolProperty
    const uint8_t* data = nullptr;
    size_t size = 0;

    Reader read(const Package& p) const { return Reader(p, data, data + size); }
};

// The next tagged property, `false` at the end of them (the reader is then behind the end mark) or when it is broken.
bool next(Reader& r, Property& out);

}  // namespace sampde::upackage
