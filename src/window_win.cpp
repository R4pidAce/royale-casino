#include "window_win.hpp"

#include <windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <string>

#include "WebView2.h"

namespace bj {

namespace {

constexpr wchar_t kClassName[] = L"BlackjackRoyaleWindow";
constexpr wchar_t kTitle[] = L"Royale Casino  -  \u00A9 2026 Craig Dun";

struct AppState {
    HWND hwnd = nullptr;
    ICoreWebView2Controller* controller = nullptr;
    std::wstring url;
    std::wstring error;
    bool failed = false;
};

AppState* app = nullptr;

void fail(const std::wstring& why) {
    app->failed = true;
    app->error = why;
    PostQuitMessage(1);
}

std::wstring hresultText(HRESULT hr) {
    wchar_t buf[32];
    swprintf(buf, 32, L"error 0x%08lX", static_cast<unsigned long>(hr));
    return buf;
}

void resizeBrowser() {
    if (!app || !app->controller) return;
    RECT bounds;
    GetClientRect(app->hwnd, &bounds);
    app->controller->put_Bounds(bounds);
}

// MinGW's __uuidof does not see the IDs declared in WebView2.h, so they are spelled out here.
const GUID kIidControllerHandler = {0x6c4819f3, 0xc9b7, 0x4260, {0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c}};
const GUID kIidEnvironmentHandler = {0x4e8a3389, 0xc9d8, 0x4bd2, {0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d}};
const GUID kIidController2 = {0xc979903e, 0xd4ca, 0x4228, {0x92, 0xeb, 0x47, 0xee, 0x3f, 0xa9, 0x6e, 0xab}};

// Minimal COM completion handlers (no WRL available with MinGW).
template <class Interface, class Derived, const GUID* Iid>
class HandlerBase : public Interface {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, *Iid)) {
            *ppv = static_cast<Interface*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refs_)); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG n = InterlockedDecrement(&refs_);
        if (n == 0) delete static_cast<Derived*>(this);
        return static_cast<ULONG>(n);
    }

private:
    LONG refs_ = 1;
};

class ControllerHandler final
    : public HandlerBase<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, ControllerHandler,
                         &kIidControllerHandler> {
public:
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Controller* controller) override {
        if (FAILED(hr) || !controller) {
            fail(hresultText(hr));
            return S_OK;
        }
        app->controller = controller;
        controller->AddRef();

        ICoreWebView2* webview = nullptr;
        controller->get_CoreWebView2(&webview);
        if (webview) {
            ICoreWebView2Settings* settings = nullptr;
            if (SUCCEEDED(webview->get_Settings(&settings)) && settings) {
                settings->put_AreDefaultContextMenusEnabled(FALSE);
                settings->put_AreDevToolsEnabled(FALSE);
                settings->put_IsStatusBarEnabled(FALSE);
                settings->put_IsZoomControlEnabled(FALSE);
                settings->Release();
            }
            webview->Navigate(app->url.c_str());
            webview->Release();
        }

        // Match the table colour so there is no white flash while the page loads.
        ICoreWebView2Controller2* controller2 = nullptr;
        if (SUCCEEDED(controller->QueryInterface(kIidController2, reinterpret_cast<void**>(&controller2))) &&
            controller2) {
            controller2->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{255, 10, 22, 18});
            controller2->Release();
        }

        resizeBrowser();
        controller->put_IsVisible(TRUE);
        return S_OK;
    }
};

class EnvironmentHandler final
    : public HandlerBase<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, EnvironmentHandler,
                         &kIidEnvironmentHandler> {
public:
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment* env) override {
        if (FAILED(hr) || !env) {
            fail(hresultText(hr));
            return S_OK;
        }
        auto* handler = new ControllerHandler();
        HRESULT result = env->CreateCoreWebView2Controller(app->hwnd, handler);
        handler->Release();
        if (FAILED(result)) fail(hresultText(result));
        return S_OK;
    }
};

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            resizeBrowser();
            return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = 760;
            info->ptMinTrackSize.y = 600;
            return 0;
        }
        case WM_DESTROY:
            if (app && app->controller) {
                app->controller->Close();
                app->controller->Release();
                app->controller = nullptr;
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

std::wstring exeDirectory() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path, n);
    return full.substr(0, full.find_last_of(L"\\/"));
}

std::wstring userDataFolder() {
    wchar_t base[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    return std::wstring(base) + L"\\BlackjackRoyale";
}

}  // namespace

bool runGameWindow(const std::wstring& url, std::wstring& error) {
    using CreateEnvFn = HRESULT(STDAPICALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
                                                 ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);

    HMODULE loader = LoadLibraryW((exeDirectory() + L"\\WebView2Loader.dll").c_str());
    FARPROC proc = loader ? GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions") : nullptr;
    auto createEnv = reinterpret_cast<CreateEnvFn>(reinterpret_cast<void*>(proc));
    if (!createEnv) {
        error = L"WebView2Loader.dll is missing";
        return false;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));  // IDC_ARROW
    wc.hbrBackground = CreateSolidBrush(RGB(10, 22, 18));
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    const int width = 1360, height = 900;
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int w = std::min(width, static_cast<int>(work.right - work.left));
    const int h = std::min(height, static_cast<int>(work.bottom - work.top));
    const int x = work.left + (work.right - work.left - w) / 2;
    const int y = work.top + (work.bottom - work.top - h) / 2;

    AppState state;
    state.url = url;
    app = &state;
    state.hwnd = CreateWindowExW(0, kClassName, kTitle, WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr, nullptr, instance, nullptr);
    if (!state.hwnd) {
        error = L"could not create the window";
        return false;
    }

    BOOL dark = TRUE;
    DwmSetWindowAttribute(state.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    ShowWindow(state.hwnd, SW_SHOWNORMAL);
    UpdateWindow(state.hwnd);

    const std::wstring data = userDataFolder();
    auto* handler = new EnvironmentHandler();
    HRESULT hr = createEnv(nullptr, data.empty() ? nullptr : data.c_str(), nullptr, handler);
    handler->Release();
    if (FAILED(hr)) {
        error = hresultText(hr) + L" - is the Microsoft Edge WebView2 Runtime installed?";
        DestroyWindow(state.hwnd);
        app = nullptr;
        return false;
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    const bool failed = state.failed;
    error = state.error;
    app = nullptr;
    return !failed;
}

}  // namespace bj
