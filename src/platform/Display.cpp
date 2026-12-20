#include "platform/Display.h"

#include <cstdlib>
#include <filesystem>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace platform {

void makeDpiAware() {
#ifdef _WIN32
    // SetProcessDpiAwarenessContext 是 Windows 10（1703）才有的；舊版退回 SetProcessDPIAware
    using SetContextFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        if (auto setContext = reinterpret_cast<SetContextFn>(
                reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")))) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = ((HANDLE)-4)
            if (setContext(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)))) {
                return;
            }
        }
    }
    SetProcessDPIAware();
#endif
}

float systemUiScale() {
#ifdef _WIN32
    // GetDpiForSystem 是 Windows 10（1607）才有的，用 GetProcAddress 找，舊版 Windows 也能開
    using GetDpiForSystemFn = UINT(WINAPI*)();
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        if (auto getDpi = reinterpret_cast<GetDpiForSystemFn>(
                reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForSystem")))) {
            const UINT dpi = getDpi();
            if (dpi > 0) {
                return static_cast<float>(dpi) / 96.f;   // 96 DPI = 100%
            }
        }
    }
    HDC screen = GetDC(nullptr);
    const int dpi = screen != nullptr ? GetDeviceCaps(screen, LOGPIXELSX) : 96;
    if (screen != nullptr) {
        ReleaseDC(nullptr, screen);
    }
    return static_cast<float>(dpi > 0 ? dpi : 96) / 96.f;
#else
    return 1.f;
#endif
}

std::string settingsPath() {
#ifdef _WIN32
    const wchar_t* appData = _wgetenv(L"APPDATA");
    if (appData == nullptr) {
        return "settings.json";
    }
    return (fs::path(appData) / L"16-Step Drum Machine" / L"settings.json").u8string();
#else
    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        return "settings.json";
    }
    return (fs::path(home) / ".config" / "16-step-drum-machine" / "settings.json").u8string();
#endif
}

}  // namespace platform
