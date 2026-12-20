#include "gui/PatternListPanel.h"

#include "core/Lang.h"

#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <misc/cpp/imgui_stdlib.h>   // ImGui::InputText 直接編輯 std::string

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

constexpr const char* kDeletePopup = "Delete pattern?";

// 一列放 count 個按鈕時，每個按鈕的寬度
float buttonWidth(int count) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    return (ImGui::GetContentRegionAvail().x - spacing * static_cast<float>(count - 1)) /
           static_cast<float>(count);
}

int countActiveSteps(const Pattern& pattern) {
    int total = 0;
    for (const InstrumentTrack& track : pattern) {
        total += track.getActiveStepCount();
    }
    return total;
}

}  // namespace

namespace {

constexpr int kMinVisibleRows = 3;

float detailsHeight() {
    return ImGui::GetFrameHeightWithSpacing() * 2.f + ImGui::GetTextLineHeightWithSpacing() * 2.f + 8.f;
}

float minListHeight() {
    return ImGui::GetTextLineHeightWithSpacing() * kMinVisibleRows + ImGui::GetStyle().WindowPadding.y * 2.f;
}

}  // namespace

float PatternListPanel::minimumHeight() const {
    const ImGuiStyle& style = ImGui::GetStyle();
    // 還沒畫過的第一格：用估的
    const float top     = measuredTop > 0.f ? measuredTop
                                            : ImGui::GetFontSize() * 2.f + style.WindowPadding.y * 2.f +
                                              ImGui::GetFrameHeightWithSpacing() * 2.f;
    const float details = measuredDetails > 0.f ? measuredDetails : detailsHeight() + style.WindowPadding.y;
    return top + minListHeight() + details;
}

void PatternListPanel::draw(const ImVec2& pos, const ImVec2& size, Project& project,
                            const PlaybackEngine& engine) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Patterns"), nullptr, kFixedPanel | widgets::kHeaderlessPanel);
    widgets::panelHeader(tr("Patterns"), theme::kAccent);

    drawToolbar(project);
    measuredTop = ImGui::GetCursorPosY();
    drawList(project, engine);
    const float listEnd = ImGui::GetCursorPosY();
    drawSelectedDetails(project);
    measuredDetails = ImGui::GetCursorPosY() - listEnd + ImGui::GetStyle().WindowPadding.y;
    drawDeleteConfirmation(project);

    ImGui::End();
}

void PatternListPanel::drawToolbar(Project& project) {
    const int current = project.getCurrentPatternIndex();
    const int count   = project.getPatternCount();

    float w = buttonWidth(3);
    if (widgets::button(tr("New"), ImVec2(w, 0.f), widgets::ButtonKind::Normal, widgets::Icon::Plus)) {
        project.addPattern();
    }
    ImGui::SetItemTooltip("%s", tr("Add a pattern with the default drum kit"));
    ImGui::SameLine();
    if (widgets::button(tr("Copy"), ImVec2(w, 0.f), widgets::ButtonKind::Normal, widgets::Icon::Copy)) {
        project.duplicatePattern(current);
    }
    ImGui::SetItemTooltip("%s", tr("Duplicate the selected pattern (steps, sounds and volumes)"));
    ImGui::SameLine();
    ImGui::BeginDisabled(count <= 1);   // 至少要留一個
    if (widgets::button(tr("Delete"), ImVec2(w, 0.f), widgets::ButtonKind::Danger, widgets::Icon::Trash)) {
        pendingDeleteIndex = current;
        ImGui::OpenPopup(tr(kDeletePopup));
    }
    ImGui::EndDisabled();

    w = buttonWidth(2);
    ImGui::BeginDisabled(current <= 0);
    if (widgets::button(tr("Move up"), ImVec2(w, 0.f), widgets::ButtonKind::Normal, widgets::Icon::Up)) {
        project.movePattern(current, current - 1);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(current >= count - 1);
    if (widgets::button(tr("Move down"), ImVec2(w, 0.f), widgets::ButtonKind::Normal, widgets::Icon::Down)) {
        project.movePattern(current, current + 1);
    }
    ImGui::EndDisabled();
}

void PatternListPanel::drawList(Project& project, const PlaybackEngine& engine) {
    // 清單佔掉剩下的高度，只保留底下「Selected pattern」區塊需要的空間；
    // 再矮也至少看得到 3 個（多的捲動）
    const float details = measuredDetails > 0.f ? measuredDetails - ImGui::GetStyle().WindowPadding.y
                                                : detailsHeight();
    const float height  = std::max(ImGui::GetContentRegionAvail().y - details, minListHeight());
    ImGui::BeginChild("##patternList", ImVec2(0.f, height), ImGuiChildFlags_Borders);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    for (int i = 0; i < project.getPatternCount(); ++i) {
        Pattern& pattern = project.getPattern(i);
        const bool selected = (i == project.getCurrentPatternIndex());
        const bool playing  = engine.isPlaying() && i == engine.getPlayingPatternIndex();
        const bool queued   = i == engine.getQueuedPatternIndex();   // 排在下一小節

        ImGui::PushID(i);
        // 獨立播放開關（組員 A）：勾 = Play all 時會播；FramePadding 歸零讓勾選框跟一行文字一樣高
        bool on = pattern.isEnabled();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 0.f));
        if (ImGui::Checkbox("##enabled", &on)) {
            pattern.setEnabled(on);
        }
        ImGui::PopStyleVar();
        ImGui::SetItemTooltip("%s", tr("Play this pattern in Play all"));
        ImGui::SameLine();
        if (!on) {   // 關掉的 Pattern 名稱變暗
            ImGui::PushStyleColor(ImGuiCol_Text, theme::kMutedText);
        }
        // 名字前面空出位置畫「正在播放」的三角形
        const std::string label = "     " + pattern.getName();
        if (ImGui::Selectable(label.c_str(), selected)) {
            project.selectPattern(i);
        }
        if (!on) {
            ImGui::PopStyleColor();
        }
        // 名字前面：這個 Pattern 的顏色（和歌曲列一樣）；正在播放時變成三角形
        const ImVec2 min   = ImGui::GetItemRectMin();
        const float  h     = ImGui::GetItemRectSize().y;
        const float  x     = min.x + 4.f;
        const float  y     = min.y + h * 0.5f;
        const ImU32  color = theme::u32(theme::patternColor(i));
        if (playing) {
            draw->AddTriangleFilled(ImVec2(x, y - 6.f), ImVec2(x, y + 6.f), ImVec2(x + 11.f, y), color);
        } else if (queued) {
            // 排隊中：空心三角形一閃一閃（每拍兩次），像硬體鼓機上閃爍的 pattern 按鍵
            const bool on = std::fmod(ImGui::GetTime() * 4.0, 2.0) < 1.0;
            draw->AddTriangle(ImVec2(x, y - 6.f), ImVec2(x, y + 6.f), ImVec2(x + 11.f, y),
                              on ? color : theme::u32(theme::withAlpha(theme::patternColor(i), 0.35f)), 1.5f);
        } else {
            draw->AddRectFilled(ImVec2(x, y - 5.f), ImVec2(x + 10.f, y + 5.f), color, 2.f);
        }
        // 右邊：這個 Pattern 打開了幾格
        char count[16];
        std::snprintf(count, sizeof(count), "%d", countActiveSteps(pattern));
        ImFont* small = theme::smallFont();
        const float w = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.f, count).x;
        draw->AddText(small, small->FontSize, ImVec2(ImGui::GetItemRectMax().x - w - 6.f, y - small->FontSize * 0.5f),
                      theme::u32(theme::kMutedText), count);
        ImGui::PopID();
    }

    ImGui::EndChild();
}

void PatternListPanel::drawSelectedDetails(Project& project) {
    Pattern& current = project.getCurrentPattern();

    ImGui::Spacing();
    ImGui::TextColored(theme::kMutedText, "%s", tr("Selected pattern"));   // 和其他面板一樣的灰色小標題
    std::string name = current.getName();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##name", &name)) {
        current.setName(name);
    }
    if (ImGui::IsItemDeactivatedAfterEdit() && current.getName().empty()) {
        current.setName("Untitled");   // 不留空白名稱
    }
    ImGui::SetItemTooltip("%s", tr("Rename the selected pattern"));

    ImGui::TextColored(theme::kMutedText, tr("%d tracks, %d steps on"), current.getTrackCount(),
                       countActiveSteps(current));
}

void PatternListPanel::drawDeleteConfirmation(Project& project) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(tr(kDeletePopup), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const bool valid = pendingDeleteIndex >= 0 && pendingDeleteIndex < project.getPatternCount();
    if (valid) {
        ImGui::Text(tr("Delete \"%s\"?"), project.getPattern(pendingDeleteIndex).getName().c_str());
        ImGui::TextColored(theme::kMutedText, "%s", tr("You can undo this with Ctrl+Z."));
    }
    ImGui::Spacing();

    const bool confirmed = widgets::button(tr("Delete"), ImVec2(110.f, 0.f), widgets::ButtonKind::Danger, widgets::Icon::Trash);
    ImGui::SameLine();
    const bool cancelled = widgets::button(tr("Cancel"), ImVec2(110.f, 0.f));

    if (confirmed && valid) {
        project.removePattern(pendingDeleteIndex);
    }
    if (confirmed || cancelled || !valid) {
        pendingDeleteIndex = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}
