#include "game/links.h"

#include <windows.h>
#include <ole2.h>
#include <exdisp.h>
#include <servprov.h>
#include <shellapi.h>
#include <shldisp.h>
#include <shlguid.h>
#include <shlobj.h>

#include <thread>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::links {
namespace {

template <typename T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() {
        if (p) p->Release();
    }
    T* operator->() const { return p; }
};

VARIANT text(const std::wstring& s) {
    VARIANT v{};
    if (s.empty()) return v;
    v.vt = VT_BSTR;
    v.bstrVal = SysAllocString(s.c_str());
    return v;
}

VARIANT number(int n) {
    VARIANT v{};
    v.vt = VT_I4;
    v.lVal = n;
    return v;
}

// The window behind the icons of the desktop is Explorer's; its automation object runs in there.
bool ask_explorer(const std::wstring& what, const std::wstring& arguments, int show) {
    Com<IShellWindows> windows;
    Com<IDispatch> desktop, background, application;
    Com<IServiceProvider> services;
    Com<IShellBrowser> browser;
    Com<IShellView> view;
    Com<IShellFolderViewDual> folder;
    Com<IShellDispatch2> shell;
    VARIANT where = number(CSIDL_DESKTOP), none{};
    long window = 0;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&windows.p))) ||
        windows->FindWindowSW(&where, &none, SWC_DESKTOP, &window, SWFO_NEEDDISPATCH, &desktop.p) != S_OK || !desktop.p ||
        FAILED(desktop->QueryInterface(IID_PPV_ARGS(&services.p))) ||
        FAILED(services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser.p))) ||
        FAILED(browser->QueryActiveShellView(&view.p)) ||
        FAILED(view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&background.p))) ||
        FAILED(background->QueryInterface(IID_PPV_ARGS(&folder.p))) || FAILED(folder->get_Application(&application.p)) ||
        FAILED(application->QueryInterface(IID_PPV_ARGS(&shell.p))))
        return false;
    VARIANT file = text(what), rest = text(arguments);
    const bool ok = file.bstrVal && SUCCEEDED(shell->ShellExecute(file.bstrVal, rest, none, none, number(show)));
    VariantClear(&file);
    VariantClear(&rest);
    return ok;
}

struct Text {  // FString; the count holds the closing zero
    const wchar_t* data;
    int32_t count, most;
};
using OpenPageFn = void(__fastcall*)(const Text* address, Text* error);
OpenPageFn o_open_page = nullptr;

void __fastcall hk_open_page(const Text* address, Text* error) {
    const std::wstring page = address && address->count > 1 ? std::wstring(address->data, address->count - 1) : std::wstring();
    if (!is_page(page)) {
        o_open_page(address, error);
        return;
    }
    AllowSetForegroundWindow(ASFW_ANY);  // the browser may come to the front
    std::thread([page] {
        const bool outside = open_outside(page);
        SLOG("links: a web page of the game opens %s", outside ? "outside of it" : "as its child, there is no Explorer");
        if (!outside) ShellExecuteW(nullptr, L"open", page.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }).detach();
}

}  // namespace

bool is_page(const std::wstring& address) { return address.rfind(L"https://", 0) == 0 || address.rfind(L"http://", 0) == 0; }

bool open_outside(const std::wstring& what, const std::wstring& arguments, int show) {
    const HRESULT began = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool ok = ask_explorer(what, arguments, show);
    if (SUCCEEDED(began)) CoUninitialize();
    return ok;
}

bool install() {
    return hooks::attach("web pages the game opens", &mem::at<uint8_t>(off::kFnOpenPage), off::kSigOpenPage,
                         reinterpret_cast<void*>(&hk_open_page), reinterpret_cast<void**>(&o_open_page));
}

}  // namespace sampde::links
