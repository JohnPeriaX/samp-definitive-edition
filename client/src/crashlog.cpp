#include "crashlog.h"

#include <dbghelp.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "lang.h"
#include "log.h"
#include "version.h"

namespace sampde::crashlog {
namespace {

using lang::Id;
using lang::tr;

struct Image {
    uintptr_t begin = 0, end = 0;
    bool has(uintptr_t a) const { return a >= begin && a < end; }
};

Image g_exe, g_self;
std::wstring g_dir, g_self_path;
std::string g_exe_name = "SanAndreas.exe";
DWORD g_main_thread = 0, g_reporter_thread = 0;
ULONGLONG g_start_ms = 0;

constexpr int kMaxReports = 8;  // a game
constexpr int kFrames = 40;
constexpr size_t kKeepReports = 30, kKeepDumps = 5;
std::atomic<int> g_reports{0};
std::atomic<uintptr_t> g_last{0};
std::atomic<bool> g_dumped{false};  // one minidump a game: they are large

// What the crashing thread hands to the reporter thread, which may allocate, load and write files.
struct Request {
    EXCEPTION_RECORD record;
    CONTEXT context;
    EXCEPTION_POINTERS pointers;
    DWORD thread;
    bool caught;
};
Request g_request;
HANDLE g_ask = nullptr, g_done = nullptr;
SRWLOCK g_one_at_a_time = SRWLOCK_INIT;

SRWLOCK g_text_lock = SRWLOCK_INIT;  // guards the next two
std::string g_state;
std::string g_new_report;

Image image_of(HMODULE module) {
    const uintptr_t base = reinterpret_cast<uintptr_t>(module);
    if (!base) return {};
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    return {base, base + nt->OptionalHeader.SizeOfImage};
}

DWORD stamp_of(const Image& image) {
    if (!image.begin) return 0;
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.begin);
    return reinterpret_cast<const IMAGE_NT_HEADERS*>(image.begin + dos->e_lfanew)->FileHeader.TimeDateStamp;
}

bool interesting(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
    case 0xC0000374:  // the heap is broken
        return true;
    default: return false;
    }
}

// --- the crashing thread: nothing that allocates or loads -----------------------------------------------------

struct ScopeTable {  // of __C_specific_handler
    DWORD count;
    struct Record {
        DWORD begin, end, filter, target;
    } records[1];
};

// Whether an __except of our own code is around this place, so that the game goes on. The same search Windows
// makes next: the scope tables of the functions on the stack.
bool caught_by_us(const CONTEXT* start) {
    __try {
        CONTEXT c = *start;
        for (int frame = 0; frame < 96 && c.Rip; ++frame) {
            DWORD64 base = 0;
            const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
            if (!f) {  // a leaf function: the return address is on top of the stack
                c.Rip = *reinterpret_cast<const DWORD64*>(c.Rsp);
                c.Rsp += 8;
                continue;
            }
            const DWORD64 pc = c.Rip;
            void* data = nullptr;
            DWORD64 establisher = 0;
            const PEXCEPTION_ROUTINE handler = RtlVirtualUnwind(UNW_FLAG_EHANDLER, base, pc, f, &c, &data, &establisher, nullptr);
            if (!handler || !data || !g_self.has(pc)) continue;
            const auto* table = static_cast<const ScopeTable*>(data);
            if (table->count < 1 || table->count > 32) continue;  // not a scope table: C++ handlers keep other data
            const DWORD rva = static_cast<DWORD>(pc - base);
            for (DWORD i = 0; i < table->count; ++i) {
                const ScopeTable::Record& r = table->records[i];
                if (r.target && rva >= r.begin && rva < r.end) return true;  // target 0 = __finally
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

// The return addresses on the stack, the place of the fault first. False: the stack is broken further down.
int walk(const CONTEXT* start, DWORD64 (&out)[kFrames]) {
    int n = 0;
    __try {
        CONTEXT c = *start;
        out[n++] = c.Rip;
        while (n < kFrames) {
            DWORD64 base = 0;
            if (const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr)) {
                void* data = nullptr;
                DWORD64 establisher = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &establisher, nullptr);
            } else {
                c.Rip = *reinterpret_cast<const DWORD64*>(c.Rsp);
                c.Rsp += 8;
            }
            if (!c.Rip) break;
            out[n++] = c.Rip;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}

LONG CALLBACK on_exception(EXCEPTION_POINTERS* info) {
    const EXCEPTION_RECORD* r = info->ExceptionRecord;
    if (!interesting(r->ExceptionCode)) return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t at = reinterpret_cast<uintptr_t>(r->ExceptionAddress);
    if (!g_exe.has(at) && !g_self.has(at) && at > 0x10000) return EXCEPTION_CONTINUE_SEARCH;
    if (GetCurrentThreadId() == g_reporter_thread) return EXCEPTION_CONTINUE_SEARCH;
    if (g_last.exchange(at) == at || g_reports.fetch_add(1) >= kMaxReports) return EXCEPTION_CONTINUE_SEARCH;

    const bool caught = caught_by_us(info->ContextRecord);
    const bool exe = g_exe.has(at), self = g_self.has(at);
    SLOG("crash: %#lx at %s%#llx, %s", r->ExceptionCode, exe ? "exe+" : self ? "mod+" : "",
         static_cast<unsigned long long>(at - (exe ? g_exe.begin : self ? g_self.begin : 0)),
         caught ? "the client catches it, the game goes on" : "nothing of the client catches it");
    if (!g_ask) return EXCEPTION_CONTINUE_SEARCH;

    AcquireSRWLockExclusive(&g_one_at_a_time);
    g_request.record = *r;
    g_request.record.ExceptionRecord = nullptr;
    g_request.context = *info->ContextRecord;
    g_request.pointers = {&g_request.record, &g_request.context};
    g_request.thread = GetCurrentThreadId();
    g_request.caught = caught;
    SetEvent(g_ask);
    WaitForSingleObject(g_done, 15000);
    ReleaseSRWLockExclusive(&g_one_at_a_time);
    return EXCEPTION_CONTINUE_SEARCH;
}

// --- the reporter thread ------------------------------------------------------------------------------------

// dbghelp, loaded by the reporter thread: names of our functions from version.pdb, and the minidump.
struct Help {
    HMODULE dll = nullptr;
    decltype(&SymSetOptions) set_options = nullptr;
    decltype(&SymInitializeW) initialize = nullptr;
    decltype(&SymLoadModuleExW) load_module = nullptr;
    decltype(&SymFromAddrW) from_address = nullptr;
    decltype(&SymGetLineFromAddrW64) line = nullptr;
    decltype(&MiniDumpWriteDump) dump = nullptr;
    bool symbols = false, tried = false;
    const HANDLE id = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x53414D50));  // any value of our own

    template <typename T>
    void get(T& to, const char* name) {
        to = reinterpret_cast<T>(GetProcAddress(dll, name));
    }

    void load() {
        dll = LoadLibraryW(L"dbghelp.dll");
        if (!dll) return;
        get(set_options, "SymSetOptions");
        get(initialize, "SymInitializeW");
        get(load_module, "SymLoadModuleExW");
        get(from_address, "SymFromAddrW");
        get(line, "SymGetLineFromAddrW64");
        get(dump, "MiniDumpWriteDump");
    }

    // At the first report: version.pdb lies next to version.dll.
    void open_symbols() {
        if (tried) return;
        tried = true;
        if (!set_options || !initialize || !load_module || !from_address || !line) return;
        set_options(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
        const std::wstring dir = g_self_path.substr(0, g_self_path.find_last_of(L'\\'));
        symbols = initialize(id, dir.c_str(), FALSE) &&
                  load_module(id, nullptr, g_self_path.c_str(), nullptr, g_self.begin, static_cast<DWORD>(g_self.end - g_self.begin),
                              nullptr, 0) != 0;
    }

    // "function (file.cpp:123)" for an address in our DLL, empty without the PDB.
    std::string name(uintptr_t a) {
        open_symbols();
        if (!symbols) return {};
        alignas(SYMBOL_INFOW) char buffer[sizeof(SYMBOL_INFOW) + 512 * sizeof(wchar_t)] = {};
        auto* s = reinterpret_cast<SYMBOL_INFOW*>(buffer);
        s->SizeOfStruct = sizeof(SYMBOL_INFOW);
        s->MaxNameLen = 512;
        DWORD64 displacement = 0;
        if (!from_address(id, a, &displacement, s)) return {};
        std::string out = log::utf8(s->Name);
        IMAGEHLP_LINEW64 where = {};
        where.SizeOfStruct = sizeof(where);
        DWORD column = 0;
        if (line(id, a, &column, &where) && where.FileName) {
            const wchar_t* file = wcsrchr(where.FileName, L'\\');
            char number[16];
            snprintf(number, sizeof(number), ":%lu", where.LineNumber);
            out += " (" + log::utf8(file ? file + 1 : where.FileName) + number + ")";
        }
        return out;
    }
} g_help;

void add(std::string& out, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) out.append(buf, std::min(static_cast<size_t>(n), sizeof(buf) - 1));
}

// "SanAndreas.exe+0x10eb7f8" and the like.
std::string place(uintptr_t a) {
    uintptr_t base = 0;
    std::string module = "?";
    if (g_exe.has(a)) {
        base = g_exe.begin;
        module = g_exe_name;
    } else if (g_self.has(a)) {
        base = g_self.begin;
        module = "version.dll";
    } else {
        HMODULE m = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(a), &m)) {
            wchar_t path[MAX_PATH] = {};
            GetModuleFileNameW(m, path, MAX_PATH);
            const wchar_t* file = wcsrchr(path, L'\\');
            module = log::utf8(file ? file + 1 : path);
            base = reinterpret_cast<uintptr_t>(m);
        }
    }
    char text[64];
    snprintf(text, sizeof(text), "+%#llx", static_cast<unsigned long long>(a - base));
    return module + text;
}

// What a frame is: the name of our function, or where the function of the game starts.
std::string what(uintptr_t a) {
    if (g_self.has(a)) {
        std::string name = g_help.name(a);
        if (!name.empty()) return name;
    }
    DWORD64 base = 0;
    if (const PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(a, &base, nullptr)) {
        char at[32];
        snprintf(at, sizeof(at), "+%#lx", f->BeginAddress);
        return tr(Id::crash_function, {{"address", at}});
    }
    return {};
}

const char* name_of(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return tr(Id::crash_access);
    case EXCEPTION_ILLEGAL_INSTRUCTION: return tr(Id::crash_illegal);
    case EXCEPTION_PRIV_INSTRUCTION: return tr(Id::crash_privileged);
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return tr(Id::crash_divide);
    case EXCEPTION_IN_PAGE_ERROR: return tr(Id::crash_page);
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return tr(Id::crash_bounds);
    case 0xC0000374: return tr(Id::crash_heap);
    default: return tr(Id::crash_exception);
    }
}

// A copy of a text another thread may be writing, without waiting forever for a thread that crashed holding it.
bool read_text(const std::string& from, std::string& to) {
    for (int i = 0; i < 50; ++i) {
        if (TryAcquireSRWLockShared(&g_text_lock)) {
            to = from;
            ReleaseSRWLockShared(&g_text_lock);
            return true;
        }
        Sleep(10);
    }
    return false;
}

void trim(const wchar_t* pattern, size_t keep) {
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW d;
    const HANDLE h = FindFirstFileW((g_dir + L"\\" + pattern).c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        names.push_back(d.cFileName);
    } while (FindNextFileW(h, &d));
    FindClose(h);
    if (names.size() <= keep) return;
    std::sort(names.begin(), names.end());  // the time is in the name
    for (size_t i = 0; i + keep < names.size(); ++i) DeleteFileW((g_dir + L"\\" + names[i]).c_str());
}

bool write_file(const std::wstring& path, const std::string& text, bool append) {
    const HANDLE f = CreateFileW(path.c_str(), append ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                 append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    CloseHandle(f);
    return ok;
}

void report(Request& q) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stem[64];
    swprintf_s(stem, L"crash-%04u%02u%02u-%02u%02u%02u-%lu", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
               GetCurrentProcessId());
    CreateDirectoryW(g_dir.c_str(), nullptr);
    const std::wstring base = g_dir + L"\\" + stem;
    const EXCEPTION_RECORD& r = q.record;
    const CONTEXT& c = q.context;
    const uintptr_t at = reinterpret_cast<uintptr_t>(r.ExceptionAddress);
    const ULONGLONG ran = GetTickCount64() - g_start_ms;

    const auto print = [](const char* fmt, auto... values) {
        std::string out;
        add(out, fmt, values...);
        return out;
    };
    std::string text;
    text.reserve(16384);
    const auto line_of = [&text](const std::string& one) { text += one + "\r\n"; };
    line_of(tr(Id::crash_title, {{"version", SAMPDE_VERSION}, {"built", __DATE__ " " __TIME__}}));
    line_of(tr(Id::crash_time, {{"date", print("%02u.%02u.%04u", t.wDay, t.wMonth, t.wYear)},
                                {"time", print("%02u:%02u:%02u", t.wHour, t.wMinute, t.wSecond)},
                                {"seconds", print("%llu.%llu", ran / 1000, ran % 1000 / 100)}}));
    line_of(tr(q.caught ? Id::crash_caught : Id::crash_not_caught));
    std::string state;
    if (read_text(g_state, state) && !state.empty()) line_of(tr(Id::crash_session, {{"session", state}}));
    line_of(tr(Id::crash_stamps, {{"game", print("%08lX", stamp_of(g_exe))}, {"client", print("%08lX", stamp_of(g_self))}}));

    text += "\r\n" + tr(Id::crash_error, {{"code", print("0x%08lX", r.ExceptionCode)}, {"name", name_of(r.ExceptionCode)}});
    if ((r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        r.NumberParameters >= 2) {
        const ULONG_PTR kind = r.ExceptionInformation[0];
        text += ": " + tr(kind == 0 ? Id::crash_reading : kind == 8 ? Id::crash_running : Id::crash_writing,
                          {{"address", print("%#llx", static_cast<unsigned long long>(r.ExceptionInformation[1]))}});
    }
    const std::string here = what(at);
    line_of("\r\n" + tr(Id::crash_where, {{"place", place(at) + (here.empty() ? "" : "  " + here)}}));
    line_of(tr(q.thread == g_main_thread ? Id::crash_main_thread : Id::crash_thread, {{"number", std::to_string(q.thread)}}));

    DWORD64 frames[kFrames] = {};
    const int count = walk(&c, frames);
    std::string line = "crash: stack:";
    line_of(std::string("\r\n") + tr(Id::crash_stack));
    for (int i = 0; i < count; ++i) {
        const uintptr_t a = static_cast<uintptr_t>(frames[i]);
        const std::string where = place(a), name = what(a);
        add(text, "  %2d  %-28s %s\r\n", i, where.c_str(), name.c_str());
        line += " " + where;
    }
    SLOG("%s", line.c_str());

    line_of(std::string("\r\n") + tr(Id::crash_registers));
    const struct {
        const char* name;
        DWORD64 value;
    } registers[] = {{"rax", c.Rax}, {"rbx", c.Rbx}, {"rcx", c.Rcx}, {"rdx", c.Rdx}, {"rsi", c.Rsi}, {"rdi", c.Rdi},
                     {"rbp", c.Rbp}, {"rsp", c.Rsp}, {"r8", c.R8},   {"r9", c.R9},   {"r10", c.R10}, {"r11", c.R11},
                     {"r12", c.R12}, {"r13", c.R13}, {"r14", c.R14}, {"r15", c.R15}, {"rip", c.Rip}, {"flags", c.EFlags}};
    for (size_t i = 0; i < std::size(registers); ++i)
        add(text, "  %-5s %016llx%s", registers[i].name, static_cast<unsigned long long>(registers[i].value),
            i % 4 == 3 || i + 1 == std::size(registers) ? "\r\n" : "");

    std::string recent;
    if (log::recent(recent) && !recent.empty()) {
        line_of(std::string("\r\n") + tr(Id::crash_log));
        text += recent;
    }

    const std::wstring report_path = base + L".txt";
    const bool written = write_file(report_path, text, false);
    std::string file = log::utf8(stem) + ".txt";
    SLOG("crash: report %s", written ? ("samp-de-crashes\\" + file).c_str() : "not written");

    // A minidump only for a crash that ends the game: a caught one has its report.
    if (written && !q.caught && g_help.dump && !g_dumped.exchange(true)) {
        const std::wstring dump_path = base + L".dmp";
        const HANDLE f = CreateFileW(dump_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION exception = {q.thread, &q.pointers, FALSE};
            const auto type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo |
                                                         MiniDumpWithUnloadedModules);
            const bool ok = g_help.dump(GetCurrentProcess(), GetCurrentProcessId(), f, type, &exception, nullptr, nullptr);
            CloseHandle(f);
            if (!ok) DeleteFileW(dump_path.c_str());
            const std::string end = ok ? tr(Id::crash_dump, {{"file", log::utf8(stem) + ".dmp"}}) : tr(Id::crash_no_dump);
            write_file(report_path, "\r\n" + end + "\r\n", true);
        }
    }
    trim(L"crash-*.txt", kKeepReports);
    trim(L"crash-*.dmp", kKeepDumps);

    if (written) {
        AcquireSRWLockExclusive(&g_text_lock);
        g_new_report = "samp-de-crashes\\" + file;
        ReleaseSRWLockExclusive(&g_text_lock);
    }
}

DWORD WINAPI reporter(void*) {
    g_help.load();
    for (;;) {
        WaitForSingleObject(g_ask, INFINITE);
        report(g_request);
        SetEvent(g_done);
    }
}

}  // namespace

void install(HMODULE exe, HMODULE self, const std::wstring& dir) {
    g_exe = image_of(exe);
    g_self = image_of(self);
    g_dir = dir + L"\\samp-de-crashes";
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(self, path, MAX_PATH);
    g_self_path = path;
    if (GetModuleFileNameW(exe, path, MAX_PATH)) {
        const wchar_t* file = wcsrchr(path, L'\\');
        g_exe_name = log::utf8(file ? file + 1 : path);
    }
    g_main_thread = GetCurrentThreadId();
    g_start_ms = GetTickCount64();
    g_ask = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (g_ask && g_done) {
        if (const HANDLE thread = CreateThread(nullptr, 0, &reporter, nullptr, 0, &g_reporter_thread)) CloseHandle(thread);
        else g_ask = nullptr;
    }
    AddVectoredExceptionHandler(1, &on_exception);
}

void set_state(const std::string& text) {
    AcquireSRWLockExclusive(&g_text_lock);
    g_state = text;
    ReleaseSRWLockExclusive(&g_text_lock);
}

bool take_report(std::string& name) {
    AcquireSRWLockExclusive(&g_text_lock);
    name.swap(g_new_report);
    g_new_report.clear();
    ReleaseSRWLockExclusive(&g_text_lock);
    return !name.empty();
}

}  // namespace sampde::crashlog
