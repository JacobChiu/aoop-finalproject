#include "gui/MainScreen.h"

#include "core/Lang.h"

#include "core/Kit.h"
#include "core/Templates.h"
#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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
    // 左邊：上面是 Pattern 列表，下面是打擊墊。視窗太矮時先縮打擊墊，Pattern 列表至少留最小高度
    lastMinimumHeight      = top + bar + patternList.minimumHeight() + PadPanel::minimumHeight();
    const float padsHeight = std::clamp(rest - patternList.minimumHeight(), PadPanel::minimumHeight(),
                                        PadPanel::preferredHeight());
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
        drawViewMenu();
        menuBarHeight = ImGui::GetWindowSize().y;
        ImGui::EndMainMenuBar();
    }
    return action;
}

// 顯示選單：介面大小。畫面一律用螢幕真正的像素畫，選大一點字和按鈕就變大、但一樣清楚
void MainScreen::setUiScale(int percent, float systemScale, float usedScale) {
    uiScalePercent = percent;
    systemUiScale  = systemScale;
    usedUiScale    = usedScale;
}

int MainScreen::takeUiScaleRequest() {
    const int request = uiScaleRequest;
    uiScaleRequest    = -1;
    return request;
}

void MainScreen::drawViewMenu() {
    if (!ImGui::BeginMenu(tr("View"))) {
        return;
    }
    ImGui::TextColored(theme::kMutedText, "%s", tr("Interface size"));
    char      autoLabel[96];
    const int windows = static_cast<int>(std::lround(systemUiScale * 100.f));
    const int used    = static_cast<int>(std::lround(usedUiScale * 100.f));
    if (uiScalePercent == 0 && used < windows) {   // 螢幕太矮，自動選了比 Windows 小一點的
        std::snprintf(autoLabel, sizeof(autoLabel), tr("Auto (Windows: %d%%, %d%% to fit the screen)"), windows, used);
    } else {
        std::snprintf(autoLabel, sizeof(autoLabel), tr("Auto (Windows: %d%%)"), windows);
    }
    if (ImGui::MenuItem(autoLabel, nullptr, uiScalePercent == 0)) {
        uiScaleRequest = 0;
    }
    for (int percent : {100, 125, 150, 175, 200}) {
        char label[16];
        std::snprintf(label, sizeof(label), "%d%%", percent);
        if (ImGui::MenuItem(label, nullptr, uiScalePercent == percent)) {
            uiScaleRequest = percent;
        }
    }
    ImGui::EndMenu();
}

// 鼓組選單：目前的 Pattern 換成某一套鼓組的完整組成（kit::useKit），
// 或在子選單裡「每個 Pattern 只換聲音」（kit::apply）。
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
    const std::vector<kit::KitInfo>& kits = kit::builtInKits(project.getSamplesDir());
    auto label = [](const kit::KitInfo& info) { return info.id == "default" ? tr("Default") : info.name.c_str(); };

    ImGui::TextColored(theme::kMutedText, "%s", tr("Use on this pattern:"));
    // 照年代分組（catalog 已經照年份排好）：預設、1970 年代、1980 年代…、最後是沒有年份的（原聲鼓）
    int group = -1;
    for (const kit::KitInfo& info : kits) {
        const int thisGroup = info.id == "default" ? -1 : (info.decade() == 0 ? 9999 : info.decade());
        if (thisGroup != group) {
            group = thisGroup;
            if (group != -1) {
                char header[64];
                if (group == 9999) {
                    std::snprintf(header, sizeof(header), "%s", tr("Acoustic"));
                } else {
                    std::snprintf(header, sizeof(header), tr("%ds"), group);
                }
                ImGui::SeparatorText(header);
            }
        }
        // 右邊淡淡地寫廠牌和年份，像型錄一樣
        char detail[96] = "";
        if (info.year > 0 && !info.maker.empty()) {   // 風格鼓組（Trap…）沒有廠牌，年代標題就夠了
            std::snprintf(detail, sizeof(detail), "%s %d", info.maker.c_str(), info.year);
        }
        if (ImGui::MenuItem(label(info), detail, false, !playing)) {
            const kit::UseResult r = kit::useKit(project.getCurrentPattern(), project.getSamplesDir(), info.id);
            lastKit = info.id;
            char text[256];
            std::snprintf(text, sizeof(text), tr("This pattern now uses the %s kit.\n%d sounds replaced, %d added, %d empty tracks removed."),
                          label(info), r.replaced, r.added, r.removed);
            std::string message = text;
            if (r.kept > 0) {
                std::snprintf(text, sizeof(text), tr("%d tracks with notes were kept with their old sound."), r.kept);
                message += std::string("\n") + text;
            }
            showMessage(tr("Kit"), message.c_str());
        }
        ImGui::SetItemTooltip(tr("%s\n%d sounds"), info.description(), static_cast<int>(info.sounds.size()));
    }
    ImGui::Separator();
    if (ImGui::BeginMenu(tr("Swap sounds in every pattern"), !playing)) {
        ImGui::TextColored(theme::kMutedText, "%s", tr("Keeps each pattern's tracks, only changes their sounds."));
        for (const kit::KitInfo& info : kits) {
            if (ImGui::MenuItem(label(info))) {
                const int changed = kit::apply(project, info.id);
                char text[160];
                std::snprintf(text, sizeof(text), tr("%d tracks now use the %s kit."), changed, label(info));
                showMessage(tr("Kit"), text);
            }
        }
        ImGui::EndMenu();
    }
    ImGui::EndMenu();
}

// 風格範本選單：一鍵新增一個寫好經典節奏的 Pattern，播放中也可以用。
// 預設用每個風格自己的鼓組（右邊有寫）；取消勾選就用上一次選的鼓組
void MainScreen::drawTemplateMenu(Project& project) {
    if (!ImGui::BeginMenu(tr("Templates"))) {
        return;
    }
    const std::string& dir     = project.getSamplesDir();
    auto               kitName = [&dir](const std::string& id) {
        const kit::KitInfo* info = kit::findKit(dir, id);
        return info != nullptr ? info->name : id;
    };
    ImGui::MenuItem(tr("Use each style's own kit"), nullptr, &templateOwnKit);
    if (!templateOwnKit) {
        ImGui::TextColored(theme::kMutedText, tr("Adds a new pattern with the %s kit:"), kitName(lastKit).c_str());
    }
    ImGui::Separator();
    for (const templates::Template& t : templates::all()) {
        char label[64];
        std::snprintf(label, sizeof(label), "%s  (%d BPM)", t.name, t.bpm);
        const std::string detail = templateOwnKit ? kitName(t.kitId) : std::string();
        if (ImGui::MenuItem(label, detail.c_str())) {
            templates::load(project, t.id, templateOwnKit ? std::string() : lastKit);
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
