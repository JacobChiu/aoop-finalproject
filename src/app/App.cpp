#include "app/App.h"

#include "core/Lang.h"
#include "export/MidiExporter.h"
#include "export/SampleCollector.h"
#include "export/WavExporter.h"

#include "gui/Theme.h"
#include "platform/FileDialog.h"
#include "platform/Display.h"
#include "platform/Paths.h"

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>
#include <SFML/Window/VideoMode.hpp>
#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <sstream>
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
const platform::FileType kMidiFileType{"MIDI file", "mid"};
const platform::FileType kWavFileType{"WAV audio", "wav"};

// 視窗大小：最多佔螢幕的 90% / 85%，小螢幕筆電也放得下
sf::VideoMode windowMode() {
    const sf::Vector2u desktop = sf::VideoMode::getDesktopMode().size;
    const unsigned int width   = std::min(kPreferredWidth, desktop.x * 9 / 10);
    const unsigned int height  = std::min(kPreferredHeight, desktop.y * 85 / 100);
    return sf::VideoMode({std::max(width, 640u), std::max(height, 480u)});
}

// SFML 的按鍵 → 鍵盤上的字（只處理字母和上排數字；其他鍵回傳 0）
char keyToChar(sf::Keyboard::Key code) {
    using Key = sf::Keyboard::Key;
    if (code >= Key::A && code <= Key::Z) {
        return static_cast<char>('A' + (static_cast<int>(code) - static_cast<int>(Key::A)));
    }
    if (code >= Key::Num0 && code <= Key::Num9) {
        return static_cast<char>('0' + (static_cast<int>(code) - static_cast<int>(Key::Num0)));
    }
    return 0;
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
    window.setKeyRepeatEnabled(false);   // 按住不放不要一直重複敲打擊墊

    if (!ImGui::SFML::Init(window, /*loadDefaultFont=*/false)) {
        throw std::runtime_error("ImGui-SFML initialisation failed");
    }
    imguiReady = true;

    ImGui::GetIO().IniFilename = nullptr;   // 版面是固定的，不需要存 imgui.ini
    theme::apply();

    // 使用者設定：語言、介面大小。視窗建立之後 SFML 已經把程式設成 DPI aware，這時才拿得到真正的縮放比例
    settings = Settings::load(platform::settingsPath());
    lang::setLanguage(settings.language == "en" ? lang::Language::English : lang::Language::Chinese);
    systemScale = platform::systemUiScale();
    applyUiScale(/*resizeWindow=*/true);
    engine.getMetronome().load(samplesDir);   // 節拍器的聲音（metronome_hi / lo.wav）
    snapshotter.setIncludeSelection(false);   // 只是點選別的 Pattern 不算修改
    history.reset(takeSnapshot());
    updateWindowTitle();
}

App::~App() {
    engine.stop();
    if (imguiReady) {
        ImGui::SFML::Shutdown();
    }
}

void App::applyUiScale(bool resizeWindow) {
    const float previous = uiScale;
    uiScale              = settings.effectiveScale(systemScale, fitScale);
    screen.setUiScale(settings.uiScalePercent, systemScale, uiScale);
    theme::loadFonts(uiScale);
    if (!ImGui::SFML::UpdateFontTexture()) {
        throw std::runtime_error("ImGui-SFML font texture creation failed");
    }
    if (!resizeWindow) {
        return;
    }
    // 視窗跟著放大，裡面的版面（邏輯大小）不變；太大就縮到螢幕放得下
    const sf::Vector2u desktop = sf::VideoMode::getDesktopMode().size;
    sf::Vector2f       logical = sf::Vector2f(window.getSize()) / previous;
    logical.y = std::max(logical.y, screen.minimumHeight());   // 至少放得下整個版面
    const unsigned int width =
        std::min(static_cast<unsigned int>(logical.x * uiScale), desktop.x * 95 / 100);
    const unsigned int height =
        std::min(static_cast<unsigned int>(logical.y * uiScale), desktop.y * 90 / 100);
    window.setSize({std::max(width, 640u), std::max(height, 480u)});
    window.setPosition({static_cast<int>(desktop.x - window.getSize().x) / 2,
                        static_cast<int>(desktop.y - window.getSize().y) / 2});
}

void App::saveSettings() { settings.save(platform::settingsPath()); }

int App::run() {
    frameClock.restart();
    while (window.isOpen()) {
        processEvents();
        if (!window.isOpen()) {
            break;
        }

        const sf::Time elapsed = frameClock.restart();
        if (uiScale == 1.f) {
            ImGui::SFML::Update(window, elapsed);
        } else {
            // 介面放大：ImGui 看到的是「邏輯」大小和滑鼠位置（像素 ÷ 倍數），算圖時再乘回去
            const sf::Vector2i mouse = sf::Mouse::getPosition(window);
            ImGui::SFML::Update(sf::Vector2i(static_cast<int>(static_cast<float>(mouse.x) / uiScale),
                                             static_cast<int>(static_cast<float>(mouse.y) / uiScale)),
                                sf::Vector2f(window.getSize()) / uiScale, elapsed);
        }
        ImGui::GetIO().DisplayFramebufferScale = ImVec2(uiScale, uiScale);
        engine.update(elapsed.asSeconds());   // 播放引擎：時間到了就播下一格
        pads.update(elapsed.asSeconds());     // 打擊墊燈慢慢變暗

        screen.setUndoAvailable(history.canUndo(), history.canRedo());
        MainScreen::MenuAction action = screen.draw(ImGui::GetIO().DisplaySize, project, engine, pads);
        if (action == MainScreen::MenuAction::None) {
            action = pendingAction;   // 快捷鍵要求的動作
        }
        pendingAction = MainScreen::MenuAction::None;

        // 拖曳滑桿、打字的途中不記，等放開 / 打完（沒有元件在使用中）才記成一步
        if (historyCheckPending && !ImGui::IsAnyItemActive()) {
            recordHistory();
            historyCheckPending = false;
        }

        window.clear(sf::Color(26, 26, 31));
        ImGui::SFML::Render(window);
        window.display();

        // 畫面顯示完才處理動作（開檔 / 存檔視窗會停住程式，等使用者選好）
        handleAction(action);

        // 第一次畫完才知道版面最少要多高：自動縮放太大、螢幕放不下時縮小一點（以 5% 為單位），
        // 不然 Pattern 列表會被擠掉。筆電 1920×1080 設 150% 就會遇到
        if (fitScale == 0.f && screen.minimumHeight() > 0.f) {
            const float usable = static_cast<float>(sf::VideoMode::getDesktopMode().size.y) * 0.9f;
            fitScale           = std::max(1.f, std::floor(usable / screen.minimumHeight() * 20.f) / 20.f);
            if (settings.effectiveScale(systemScale, fitScale) != uiScale) {
                applyUiScale(/*resizeWindow=*/true);
            }
        }

        // 介面大小、語言改了：套用並記下來（字型要在兩個畫面之間重建）
        if (const int requested = screen.takeUiScaleRequest(); requested >= 0) {
            settings.uiScalePercent = requested;
            applyUiScale(/*resizeWindow=*/true);
            saveSettings();
        }
        const std::string language = lang::getLanguage() == lang::Language::English ? "en" : "zh";
        if (language != settings.language) {
            settings.language = language;
            saveSettings();
        }
    }
    return 0;
}

void App::processEvents() {
    using Key        = sf::Keyboard::Key;
    using MenuAction = MainScreen::MenuAction;

    while (const std::optional event = window.pollEvent()) {
        if (const auto* moved = event->getIf<sf::Event::MouseMoved>(); moved != nullptr && uiScale != 1.f) {
            // 介面放大時，滑鼠座標也換成邏輯座標（和 Update 裡的一樣）
            const sf::Event scaled = sf::Event::MouseMoved{
                {static_cast<int>(static_cast<float>(moved->position.x) / uiScale),
                 static_cast<int>(static_cast<float>(moved->position.y) / uiScale)}};
            ImGui::SFML::ProcessEvent(window, scaled);
        } else {
            ImGui::SFML::ProcessEvent(window, *event);
        }

        // 點滑鼠、按鍵、捲動都可能改到東西：之後檢查要不要記一步復原
        if (event->is<sf::Event::MouseButtonReleased>() || event->is<sf::Event::KeyPressed>() ||
            event->is<sf::Event::KeyReleased>() || event->is<sf::Event::MouseWheelScrolled>() ||
            event->is<sf::Event::TextEntered>()) {
            historyCheckPending = true;
        }

        if (event->is<sf::Event::Closed>()) {
            pendingAction = MenuAction::Quit;   // 按視窗右上角的 X：有沒存的修改要先問
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (key->control) {
                if (MainScreen::isPopupOpen()) {
                    continue;   // 選單或對話框開著時不處理快捷鍵
                }
                const bool typing = ImGui::GetIO().WantTextInput;   // 正在輸入框打字：Ctrl+Z 是復原文字
                if (key->code == Key::N) {
                    pendingAction = MenuAction::NewProject;
                } else if (key->code == Key::O) {
                    pendingAction = MenuAction::Open;
                } else if (key->code == Key::S) {
                    pendingAction = key->shift ? MenuAction::SaveAs : MenuAction::Save;
                } else if (key->code == Key::Z && !typing) {
                    pendingAction = key->shift ? MenuAction::Redo : MenuAction::Undo;
                } else if (key->code == Key::Y && !typing) {
                    pendingAction = MenuAction::Redo;
                } else if (key->code == Key::R) {
                    pads.setRecording(!pads.isRecording());   // Ctrl+R：錄音開關
                }
            } else if (ImGui::GetIO().WantCaptureKeyboard || key->alt || key->system) {
                // 正在輸入文字（例如改 Pattern 名稱）時，按鍵是打字，不是播放 / 打擊墊
            } else if (key->code == Key::Space) {
                engine.togglePlay();   // 空白鍵：播放 / 停止
            } else if (const int pad = DrumPads::padForKey(keyToChar(key->code)); pad >= 0) {
                pads.hit(pad, project, engine);   // 打擊墊：1~4、Q~R、A~F、Z~V
            }
        }
    }
}

// ---- 檔案動作 ---------------------------------------------------------------

void App::handleAction(MainScreen::MenuAction action) {
    using MenuAction = MainScreen::MenuAction;
    switch (action) {
        case MenuAction::None:
            return;
        case MenuAction::NewProject:
        case MenuAction::Open:
        case MenuAction::Quit:
            runAfterSaveQuestion(action);   // 這三個會丟掉目前的內容：沒存的話先問
            break;
        case MenuAction::Save:
        case MenuAction::SaveAs:
        case MenuAction::ExportMidi:
        case MenuAction::ExportWav:
        case MenuAction::Undo:
        case MenuAction::Redo:
            performAction(action);
            break;
        case MenuAction::AnswerSave:
            saveProject();
            if (!history.isModified()) {   // 真的存好了（沒有在存檔視窗按取消）才繼續
                performAction(deferredAction);
            }
            deferredAction = MenuAction::None;
            break;
        case MenuAction::AnswerDontSave:
            performAction(deferredAction);
            deferredAction = MenuAction::None;
            break;
        case MenuAction::AnswerCancel:
            deferredAction = MenuAction::None;
            break;
    }
    // 對話框開著的那段時間不要算進播放時間，不然播放引擎會以為程式卡住很久
    frameClock.restart();
}

void App::runAfterSaveQuestion(MainScreen::MenuAction action) {
    recordHistory();   // 先把最後一個修改記下來，才知道有沒有沒存的東西
    if (!history.isModified()) {
        performAction(action);
        return;
    }
    deferredAction = action;
    screen.askToSaveChanges(currentFile.empty() ? std::string(tr("Untitled")) : fileNameOf(currentFile));
}

void App::performAction(MainScreen::MenuAction action) {
    using MenuAction = MainScreen::MenuAction;
    switch (action) {
        case MenuAction::NewProject:
            newProject();
            break;
        case MenuAction::Open:
            openProject();
            break;
        case MenuAction::Save:
            saveProject();
            break;
        case MenuAction::SaveAs:
            saveProjectAs();
            break;
        case MenuAction::ExportMidi:
            exportWith(MidiExporter(), kMidiFileType);
            break;
        case MenuAction::ExportWav:
            exportWith(WavExporter(), kWavFileType);
            break;
        case MenuAction::Quit:
            window.close();
            break;
        case MenuAction::Undo:
            recordHistory();   // 還沒記下的修改先記，才不會被跳過
            if (history.canUndo()) {
                restoreSnapshot(history.undo());
            }
            break;
        case MenuAction::Redo:
            if (history.canRedo()) {
                restoreSnapshot(history.redo());
            }
            break;
        default:
            break;
    }
}

void App::newProject() {
    engine.stop();
    project = Project(samplesDir);   // engine 記住的是 project 這個變數的位址，換內容不影響
    currentFile.clear();
    history.reset(takeSnapshot());
    updateWindowTitle();
}

void App::openProject() {
    if (!platform::fileDialogsAvailable()) {
        screen.showMessage(tr("Not available"), tr("Open / save dialogs are only available on Windows."));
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
        history.reset(takeSnapshot());
        updateWindowTitle();

        if (!missing.empty()) {
            std::string text = tr("These sound files could not be found, so their tracks are silent:\n");
            for (const std::string& file : missing) {
                text += "\n  " + file;
            }
            screen.showMessage(tr("Some sounds are missing"), text);
        }
    } catch (const ProjectFileError& e) {
        screen.showMessage(tr("Could not open the project"), e.what());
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
        screen.showMessage(tr("Not available"), tr("Open / save dialogs are only available on Windows."));
        return;
    }
    const std::string suggested = currentFile.empty() ? "my beat.json" : fileNameOf(currentFile);
    const std::optional<std::string> path =
        platform::showSaveDialog(window.getNativeHandle(), kProjectFileType, suggested);
    if (path) {
        saveProjectTo(*path);
    }
}

void App::exportWith(const Exporter& format, const platform::FileType& type) {
    if (!platform::fileDialogsAvailable()) {
        screen.showMessage(tr("Not available"), tr("Open / save dialogs are only available on Windows."));
        return;
    }
    // 建議的檔名：專案叫 my beat.json → my beat.mid
    std::string suggested =
        currentFile.empty() ? "my beat" : std::filesystem::u8path(currentFile).stem().u8string();
    suggested += "." + format.fileExtension();
    const std::optional<std::string> path = platform::showSaveDialog(window.getNativeHandle(), type, suggested);
    if (!path) {
        return;
    }
    try {
        format.saveToFile(project, *path);
        const int bars = static_cast<int>(Exporter::barsToExport(project).size());
        char      text[512];
        std::snprintf(text, sizeof(text), tr("Exported %d bar(s) to\n%s"), bars, path->c_str());
        screen.showMessage(tr("Export finished"), text);
    } catch (const ProjectFileError& e) {
        screen.showMessage(tr("Could not export"), e.what());
    }
}

void App::saveProjectTo(const std::string& path) {
    try {
        recordHistory();   // 先記下還沒記的修改
        // 自己匯入的 .wav 複製到「專案名稱_sounds」資料夾，.json 記相對路徑：整個資料夾帶走就能打開
        const SampleCollector::Result collected = SampleCollector::collect(project, path);
        exporter.setProjectFolder(std::filesystem::u8path(path).parent_path().generic_u8string());
        exporter.saveToFile(project, path);
        currentFile = path;
        history.replaceCurrent(takeSnapshot());   // 只有音檔路徑變了，不算一步復原
        history.markSaved();
        updateWindowTitle();
        if (!collected.failed.empty()) {
            std::string text = tr("These sounds could not be copied into the project folder.\n"
                                  "The project still uses them from where they are now:\n");
            for (const std::string& file : collected.failed) {
                text += "\n  " + file;
            }
            screen.showMessage(tr("Some sounds were not collected"), text);
        }
    } catch (const ProjectFileError& e) {
        screen.showMessage(tr("Could not save the project"), e.what());
    }
}

void App::updateWindowTitle() {
    std::string title = kAppTitle;
    title += " - " + (currentFile.empty() ? std::string(tr("Untitled")) : fileNameOf(currentFile));
    if (history.isModified()) {
        title += " *";   // 有沒存的修改
    }
    window.setTitle(sf::String::fromUtf8(title.begin(), title.end()));   // 檔名有中文也能正確顯示
}

// ---- 復原 / 重做 ------------------------------------------------------------

std::string App::takeSnapshot() const {
    std::ostringstream out;
    snapshotter.write(project, out);
    return out.str();
}

void App::recordHistory() {
    const bool wasModified = history.isModified();
    if (history.record(takeSnapshot()) && wasModified != history.isModified()) {
        updateWindowTitle();
    }
}

void App::restoreSnapshot(const std::string& text) {
    const int selected = project.getCurrentPatternIndex();
    try {
        std::istringstream in(text);
        Project restored = snapshotter.read(in, samplesDir);
        project          = std::move(restored);   // 播放可以繼續：engine 記住的是 project 這個變數
        project.selectPattern(std::min(selected, project.getPatternCount() - 1));
    } catch (const ProjectFileError& e) {
        screen.showMessage(tr("Could not undo"), e.what());
    }
    updateWindowTitle();
}
