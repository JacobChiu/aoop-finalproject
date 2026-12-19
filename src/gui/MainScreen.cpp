#include "gui/MainScreen.h"

#include "gui/Theme.h"

#include <utility>

namespace {

constexpr const char* kNewProjectPopup = "Start a new project?";
constexpr const char* kMessagePopupId  = "##message";

// 對話框置中
void centerNextPopup() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
}

}  // namespace

MainScreen::FileAction MainScreen::draw(const ImVec2& displaySize, Project& project,
                                        PlaybackEngine& engine, DrumPads& pads) {
    float      menuBarHeight = 0.f;
    FileAction action        = drawMenuBar(menuBarHeight);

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
    if (const FileAction confirmed = drawNewProjectConfirmation(); confirmed != FileAction::None) {
        action = confirmed;
    }
    drawMessage();
    return action;
}

MainScreen::FileAction MainScreen::drawMenuBar(float& menuBarHeight) {
    FileAction action = FileAction::None;
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New project", "Ctrl+N")) {
                newProjectRequested = true;   // 先問使用者，確定了才回傳 NewProject
            }
            if (ImGui::MenuItem("Open...", "Ctrl+O")) {
                action = FileAction::Open;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) {
                action = FileAction::Save;
            }
            if (ImGui::MenuItem("Save as...", "Ctrl+Shift+S")) {
                action = FileAction::SaveAs;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit")) {
                action = FileAction::Quit;
            }
            ImGui::EndMenu();
        }
        menuBarHeight = ImGui::GetWindowSize().y;
        ImGui::EndMainMenuBar();
    }
    return action;
}

MainScreen::FileAction MainScreen::drawNewProjectConfirmation() {
    if (newProjectRequested) {
        ImGui::OpenPopup(kNewProjectPopup);
        newProjectRequested = false;
    }
    centerNextPopup();
    if (!ImGui::BeginPopupModal(kNewProjectPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return FileAction::None;
    }
    ImGui::TextUnformatted("All patterns will be replaced by one empty pattern.");
    ImGui::TextColored(theme::kMutedText, "Unsaved changes will be lost.");
    ImGui::Spacing();

    FileAction action = FileAction::None;
    theme::pushButtonColors(theme::kStopButton);
    if (ImGui::Button("New project", ImVec2(130.f, 0.f))) {
        action = FileAction::NewProject;
        ImGui::CloseCurrentPopup();
    }
    ImGui::PopStyleColor(3);
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(130.f, 0.f))) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return action;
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
    if (ImGui::Button("OK", ImVec2(120.f, 0.f))) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void MainScreen::showMessage(std::string title, std::string text) {
    messageTitle     = std::move(title);
    messageText      = std::move(text);
    messageRequested = true;
}

void MainScreen::askNewProject() { newProjectRequested = true; }

bool MainScreen::isPopupOpen() {
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
}
