#include "app/App.h"

#include "gui/Theme.h"
#include "platform/FileDialog.h"
#include "platform/Paths.h"

#include <SFML/Window/Event.hpp>
#include <SFML/Window/VideoMode.hpp>
#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

constexpr unsigned int kPreferredWidth  = 1280;
constexpr unsigned int kPreferredHeight = 790;
// 畫面更新率越高，播放引擎計時越準（120 FPS → 每格誤差最多約 8 毫秒）
constexpr unsigned int kFrameRate = 120;
constexpr const char*  kAppTitle  = "16-Step Drum Machine";

const platform::FileType kProjectFileType{"Drum machine project", "json"};

// 視窗大小：最多佔螢幕的 90% / 85%，小螢幕筆電也放得下
sf::VideoMode windowMode() {
    const sf::Vector2u desktop = sf::VideoMode::getDesktopMode().size;
    const unsigned int width   = std::min(kPreferredWidth, desktop.x * 9 / 10);
    const unsigned int height  = std::min(kPreferredHeight, desktop.y * 85 / 100);
    return sf::VideoMode({std::max(width, 640u), std::max(height, 480u)});
}

std::string fileNameOf(const std::string& utf8Path) {
    return std::filesystem::u8path(utf8Path).filename().u8string();
}

}  // namespace

App::App()
    : window(windowMode(), kAppTitle),
      samplesDir(platform::samplesDirectory()),
      project(samplesDir),
      engine(project) {
    window.setFramerateLimit(kFrameRate);

    if (!ImGui::SFML::Init(window, /*loadDefaultFont=*/false)) {
        throw std::runtime_error("ImGui-SFML initialisation failed");
    }
    imguiReady = true;

    ImGui::GetIO().IniFilename = nullptr;   // 版面是固定的，不需要存 imgui.ini
    theme::apply();
    theme::loadFonts();
    if (!ImGui::SFML::UpdateFontTexture()) {
        throw std::runtime_error("ImGui-SFML font texture creation failed");
    }
    updateWindowTitle();
}

App::~App() {
    engine.stop();
    if (imguiReady) {
        ImGui::SFML::Shutdown();
    }
}

int App::run() {
    frameClock.restart();
    while (window.isOpen()) {
        processEvents();
        if (!window.isOpen()) {
            break;
        }

        const sf::Time elapsed = frameClock.restart();
        ImGui::SFML::Update(window, elapsed);
        engine.update(elapsed.asSeconds());   // 播放引擎：時間到了就播下一格

        MainScreen::FileAction action = screen.draw(ImGui::GetIO().DisplaySize, project, engine);
        if (action == MainScreen::FileAction::None) {
            action = pendingAction;   // 快捷鍵要求的動作
        }
        pendingAction = MainScreen::FileAction::None;

        window.clear(sf::Color(26, 26, 31));
        ImGui::SFML::Render(window);
        window.display();

        // 畫面顯示完才處理檔案動作（開檔 / 存檔視窗會停住程式，等使用者選好）
        handleFileAction(action);
    }
    return 0;
}

void App::processEvents() {
    using Key = sf::Keyboard::Key;
    using FileAction = MainScreen::FileAction;

    while (const std::optional event = window.pollEvent()) {
        ImGui::SFML::ProcessEvent(window, *event);

        if (event->is<sf::Event::Closed>()) {
            window.close();
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (key->control) {
                if (MainScreen::isPopupOpen()) {
                    continue;   // 選單或對話框開著時不處理檔案快捷鍵
                }
                if (key->code == Key::N) {
                    screen.askNewProject();
                } else if (key->code == Key::O) {
                    pendingAction = FileAction::Open;
                } else if (key->code == Key::S) {
                    pendingAction = key->shift ? FileAction::SaveAs : FileAction::Save;
                }
            } else if (key->code == Key::Space && !ImGui::GetIO().WantCaptureKeyboard) {
                // 空白鍵：播放 / 停止。正在輸入文字（例如改 Pattern 名稱）時不算
                engine.togglePlay();
            }
        }
    }
}

// ---- 檔案動作 ---------------------------------------------------------------

void App::handleFileAction(MainScreen::FileAction action) {
    using FileAction = MainScreen::FileAction;
    switch (action) {
        case FileAction::None:
            return;
        case FileAction::NewProject:
            newProject();
            break;
        case FileAction::Open:
            openProject();
            break;
        case FileAction::Save:
            saveProject();
            break;
        case FileAction::SaveAs:
            saveProjectAs();
            break;
        case FileAction::Quit:
            window.close();
            return;
    }
    // 對話框開著的那段時間不要算進播放時間，不然播放引擎會以為程式卡住很久
    frameClock.restart();
}

void App::newProject() {
    engine.stop();
    project = Project(samplesDir);   // engine 記住的是 project 這個變數的位址，換內容不影響
    currentFile.clear();
    updateWindowTitle();
}

void App::openProject() {
    if (!platform::fileDialogsAvailable()) {
        screen.showMessage("Not available", "Open / save dialogs are only available on Windows.");
        return;
    }
    const std::optional<std::string> path =
        platform::showOpenDialog(window.getNativeHandle(), kProjectFileType);
    if (!path) {
        return;   // 使用者按了取消
    }
    try {
        std::vector<std::string> missing;
        Project loaded = exporter.loadFromFile(*path, samplesDir, &missing);
        engine.stop();
        project     = std::move(loaded);
        currentFile = *path;
        updateWindowTitle();

        if (!missing.empty()) {
            std::string text = "These sound files could not be found, so their tracks are silent:\n";
            for (const std::string& file : missing) {
                text += "\n  " + file;
            }
            screen.showMessage("Some sounds are missing", text);
        }
    } catch (const ProjectFileError& e) {
        screen.showMessage("Could not open the project", e.what());
    }
}

void App::saveProject() {
    if (currentFile.empty()) {
        saveProjectAs();   // 還沒存過：先問要存在哪裡
    } else {
        saveProjectTo(currentFile);
    }
}

void App::saveProjectAs() {
    if (!platform::fileDialogsAvailable()) {
        screen.showMessage("Not available", "Open / save dialogs are only available on Windows.");
        return;
    }
    const std::string suggested = currentFile.empty() ? "my beat.json" : fileNameOf(currentFile);
    const std::optional<std::string> path =
        platform::showSaveDialog(window.getNativeHandle(), kProjectFileType, suggested);
    if (path) {
        saveProjectTo(*path);
    }
}

void App::saveProjectTo(const std::string& path) {
    try {
        exporter.saveToFile(project, path);
        currentFile = path;
        updateWindowTitle();
    } catch (const ProjectFileError& e) {
        screen.showMessage("Could not save the project", e.what());
    }
}

void App::updateWindowTitle() {
    std::string title = kAppTitle;
    if (!currentFile.empty()) {
        title += " - " + fileNameOf(currentFile);
    }
    window.setTitle(sf::String::fromUtf8(title.begin(), title.end()));   // 檔名有中文也能正確顯示
}
