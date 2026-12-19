#include "gui/MainScreen.h"

#include "core/Lang.h"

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
    MenuAction action        = drawMenuBar(menuBarHeight);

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

MainScreen::MenuAction MainScreen::drawMenuBar(float& menuBarHeight) {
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
