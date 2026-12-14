#include "platform/WavPicker.h"

#include "platform/FileDialog.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace platform {

bool wavPickerAvailable() { return fileDialogsAvailable(); }

std::optional<std::string> pickWavFile() {
#ifdef _WIN32
    // 按下按鈕的當下，作用中的視窗就是我們的主視窗。
    // 把它當父視窗，檔案視窗開著時主視窗就不能點，也會置中在主視窗上。
    const sf::WindowHandle owner = GetActiveWindow();
#else
    const sf::WindowHandle owner{};
#endif
    return showOpenDialog(owner, FileType{"WAV audio", "wav"});
}

}  // namespace platform
