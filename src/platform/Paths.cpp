#include "platform/Paths.h"

#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX   // 避免 windows.h 的 min / max 巨集弄壞 std::min / std::max
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace platform {

namespace {

fs::path executablePath() {
#ifdef _WIN32
    // 用 W（寬字元）版本，路徑有中文也不會壞掉
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return fs::path(buffer);
        }
        buffer.resize(buffer.size() * 2);   // 路徑太長，放大緩衝區再試一次
    }
#elif defined(__linux__)
    std::error_code ec;
    fs::path path = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path() : path;
#else
    return {};
#endif
}

}  // namespace

std::string executableDirectory() {
    const fs::path exe = executablePath();
    return exe.empty() ? std::string() : exe.parent_path().u8string();
}

std::string samplesDirectory() {
    const std::string exeDir = executableDirectory();
    if (!exeDir.empty()) {
        const fs::path candidate = fs::u8path(exeDir) / "assets" / "samples";
        std::error_code ec;
        if (fs::is_directory(candidate, ec)) {
            return candidate.u8string();
        }
    }
    return "assets/samples";
}

}  // namespace platform
