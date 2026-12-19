#include "gui/MainScreen.h"

#include "core/Lang.h"

#include "core/Kit.h"
#include "core/Templates.h"
#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <utility>

namespace {

constexpr const char* kSaveChangesPopup = "Save changes?";
constexpr const char* kMessagePopupId  = "##message";

// 對話框置中
void centerNextPopup() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
}

}  // namespace

MainScreen::MenuAction MainScreen::draw(const ImVec2& displaySize, Project& project,
                                        PlaybackEngine& engine, DrumPads& pads) {
    float      menuBarHeight = 0.f;
    MenuAction action        = drawMenuBar(menuBarHeight, project, engine);

    const float top  = menuBarHeight;
    const float bar  = theme::kTopBarHeight;
    const float side = theme::kSidebarWidth;
    const float rest = displaySize.y - top - bar;

    topBar.draw(ImVec2(0.f, top), ImVec2(displaySize.x, bar), project, engine);
    // 左邊：上面是 Pattern 列表，下面是打擊墊
    const float padsHeight = PadPanel::preferredHeight();
    patternList.draw(ImVec2(0.f, top + bar), ImVec2(side, rest - padsHeight), project, engine);
    padPanel.draw(ImVec2(0.f, top + bar + rest - padsHeight), ImVec2(side, padsHeight), pads, project, engine);

    // 目前編輯的 Pattern 正在播放時，才在編輯畫面上畫出播放位置
    const bool editingIsPlaying =
        engine.isPlaying() && engine.getPlayingPatternIndex() == project.getCurrentPatternIndex();

    // 編曲列（歌曲）放在編輯區上方；播放中鎖定編輯，避免播到一半小節消失
    const float songHeight = ArrangementPanel::preferredHeight();
    songPanel.draw(ImVec2(side, top + bar), ImVec2(displaySize.x - side, songHeight), project.getSong(),
                   project, engine.getPlayingBar(), engine.isPlaying());

    patternEditor.draw(ImVec2(side, top + bar + songHeight),
                       ImVec2(displaySize.x - side, rest - songHeight), project.getCurrentPattern(),
                       editingIsPlaying ? engine.getCurrentStep() : -1);

    // 對話框放在所有視窗外面開，開啟和顯示才會在同一個 ID 範圍
    if (const MenuAction answer = drawSaveChangesQuestion(); answer != MenuAction::None) {
        action = answer;
    }
    drawMessage();
    return action;
}

MainScreen::MenuAction MainScreen::drawMenuBar(float& menuBarHeight, Project& project, const PlaybackEngine& engine) {
    MenuAction action = MenuAction::None;
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu(tr("File"))) {
            if (ImGui::MenuItem(tr("New project"), "Ctrl+N")) {
                action = MenuAction::NewProject;
            }
            if (ImGui::MenuItem(tr("Open..."), "Ctrl+O")) {
                action = MenuAction::Open;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Save"), "Ctrl+S")) {
                action = MenuAction::Save;
            }
            if (ImGui::MenuItem(tr("Save as..."), "Ctrl+Shift+S")) {
                action = MenuAction::SaveAs;
            }
            ImGui::Separator();
            // 匯出：有排歌曲就匯出整首歌，沒有就是目前的 Pattern
            if (ImGui::MenuItem(tr("Export MIDI (.mid)..."))) {
                action = MenuAction::ExportMidi;
            }
            ImGui::SetItemTooltip("%s", tr("Notes for FL Studio, Ableton, GarageBand... (the song, or this pattern)"));
            if (ImGui::MenuItem(tr("Export audio (.wav)..."))) {
                action = MenuAction::ExportWav;
            }
            ImGui::SetItemTooltip("%s", tr("A mixed-down audio file (the song, or this pattern)"));
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Exit"))) {
                action = MenuAction::Quit;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(tr("Edit"))) {
            if (ImGui::MenuItem(tr("Undo"), "Ctrl+Z", false, undoAvailable)) {
                action = MenuAction::Undo;
            }
            if (ImGui::MenuItem(tr("Redo"), "Ctrl+Y", false, redoAvailable)) {
                action = MenuAction::Redo;
            }
            ImGui::EndMenu();
        }
        drawKitMenu(project, engine);
        drawTemplateMenu(project);
        // 語言選單：選項文字固定用各自的語言寫，切換後還找得到
        if (ImGui::BeginMenu(lang::getLanguage() == lang::Language::Chinese ? "語言 Language###lang"
                                                                            : "Language 語言###lang")) {
            if (ImGui::MenuItem("中文", nullptr, lang::getLanguage() == lang::Language::Chinese)) {
                lang::setLanguage(lang::Language::Chinese);
            }
            if (ImGui::MenuItem("English", nullptr, lang::getLanguage() == lang::Language::English)) {
                lang::setLanguage(lang::Language::English);
            }
            ImGui::EndMenu();
        }
        menuBarHeight = ImGui::GetWindowSize().y;
        ImGui::EndMainMenuBar();
    }
    return action;
}

// 鼓組選單：整個專案換成某一套內建鼓組，或把鼓組其他的聲音（Open Hat、Tom）加進目前的 Pattern。
// 會換音檔，所以播放中不能用（和編輯畫面「載入音色」一樣）。改完可以 Ctrl+Z 復原
void MainScreen::drawKitMenu(Project& project, const PlaybackEngine& engine) {
    if (!ImGui::BeginMenu(tr("Kit"))) {
        return;
    }
    const bool playing = engine.isPlaying();
    if (playing) {
        ImGui::TextColored(theme::kAccent, "%s", tr("Stop playback to change the kit."));
        ImGui::Separator();
    }
    ImGui::TextColored(theme::kMutedText, "%s", tr("Use for the whole project:"));
    for (const kit::KitInfo& info : kit::builtInKits(project.getSamplesDir())) {
        const char* label = info.id == "default" ? tr("Default") : info.name.c_str();
        if (ImGui::MenuItem(label, nullptr, false, !playing)) {
            const int changed = kit::apply(project, info.id);
            if (info.id != "default") {
                lastKit = info.id;
            }
            char text[160];
            std::snprintf(text, sizeof(text), tr("%d tracks now use the %s kit."), changed, label);
            showMessage(tr("Kit"), text);
        }
    }
    ImGui::Separator();
    char addLabel[160];
    std::snprintf(addLabel, sizeof(addLabel), tr("Add the rest of the %s kit to this pattern"), lastKit.c_str());
    if (ImGui::MenuItem(addLabel, nullptr, false, !playing)) {
        const int added = kit::addMissing(project.getCurrentPattern(), project.getSamplesDir(), lastKit);
        char text[160];
        std::snprintf(text, sizeof(text), tr("Added %d tracks (open hi-hat and closed hi-hat cut each other off)."), added);
        showMessage(tr("Kit"), text);
    }
    ImGui::EndMenu();
}

// 風格範本選單：一鍵新增一個寫好經典節奏的 Pattern（用上一次選的鼓組），播放中也可以用
void MainScreen::drawTemplateMenu(Project& project) {
    if (!ImGui::BeginMenu(tr("Templates"))) {
        return;
    }
    ImGui::TextColored(theme::kMutedText, tr("Adds a new pattern with the %s kit:"), lastKit.c_str());
    for (const templates::Template& t : templates::all()) {
        char label[64];
        std::snprintf(label, sizeof(label), "%s  (%d BPM)", t.name, t.bpm);
        if (ImGui::MenuItem(label)) {
            templates::load(project, t.id, lastKit);
        }
        ImGui::SetItemTooltip("%s", tr(t.description));
    }
    ImGui::EndMenu();
}

MainScreen::MenuAction MainScreen::drawSaveChangesQuestion() {
    if (saveQuestionRequested) {
        ImGui::OpenPopup(tr(kSaveChangesPopup));
        saveQuestionRequested = false;
    }
    centerNextPopup();
    if (!ImGui::BeginPopupModal(tr(kSaveChangesPopup), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return MenuAction::None;
    }
    ImGui::Text(tr("Do you want to save the changes to \"%s\"?"), saveQuestionFile.c_str());
    ImGui::TextColored(theme::kMutedText, "%s", tr("If you don't save, your changes will be lost."));
    ImGui::Spacing();

    MenuAction answer = MenuAction::None;
    if (widgets::button(tr("Save"), ImVec2(120.f, 0.f), widgets::ButtonKind::Primary)) {
        answer = MenuAction::AnswerSave;
    }
    ImGui::SameLine();
    if (widgets::button(tr("Don't save"), ImVec2(120.f, 0.f), widgets::ButtonKind::Danger)) {
        answer = MenuAction::AnswerDontSave;
    }
    ImGui::SameLine();
    if (widgets::button(tr("Cancel"), ImVec2(120.f, 0.f), widgets::ButtonKind::Normal)) {
        answer = MenuAction::AnswerCancel;
    }
    if (answer != MenuAction::None) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return answer;
}

void MainScreen::drawMessage() {
    // 標題會變，所以用固定的 ID（## 後面的部分）讓開啟和顯示對得上
    const std::string popupName = messageTitle + kMessagePopupId;
    if (messageRequested) {
        ImGui::OpenPopup(popupName.c_str());
        messageRequested = false;
    }
    centerNextPopup();
    ImGui::SetNextWindowSizeConstraints(ImVec2(360.f, 0.f), ImVec2(720.f, 600.f));
    if (!ImGui::BeginPopupModal(popupName.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 680.f);
    ImGui::TextUnformatted(messageText.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (widgets::button(tr("OK"), ImVec2(120.f, 0.f), widgets::ButtonKind::Primary)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void MainScreen::showMessage(std::string title, std::string text) {
    messageTitle     = std::move(title);
    messageText      = std::move(text);
    messageRequested = true;
}

void MainScreen::askToSaveChanges(std::string fileName) {
    saveQuestionFile      = std::move(fileName);
    saveQuestionRequested = true;
}

void MainScreen::setUndoAvailable(bool canUndo, bool canRedo) {
    undoAvailable = canUndo;
    redoAvailable = canRedo;
}

bool MainScreen::isPopupOpen() {
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
}
