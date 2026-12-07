// ⚠ 暫時版本（組員 B 先放的），正式的編輯畫面由組員 A 改寫這個檔案。說明見 PatternEditorPanel.h
#include "gui/PatternEditorPanel.h"

#include "gui/Theme.h"

#include <cstdio>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus |
                                         ImGuiWindowFlags_HorizontalScrollbar;

constexpr float kNameColumnWidth = 130.f;   // 左邊音軌名稱那一欄
constexpr float kGroupGap        = 10.f;    // 每 4 格（一拍）之間多空一點

// 第 step 格左邊相對於格子區起點的距離
float stepOffset(int step) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
    return static_cast<float>(step) * (theme::kStepButtonSize + spacing) +
           static_cast<float>(step / 4) * kGroupGap;
}

}  // namespace

void PatternEditorPanel::draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern,
                              int highlightStep) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("Pattern editor", nullptr, kFixedPanel);

    ImGui::Text("%s", pattern.getName().c_str());
    ImGui::SameLine();
    ImGui::TextColored(theme::kMutedText, "  - click a square to turn a step on / off");
    ImGui::TextColored(theme::kMutedText,
                       "(Basic editor for testing. The full editor is being built by member A.)");
    ImGui::Spacing();

    const float gridLeft = ImGui::GetCursorPosX() + kNameColumnWidth;
    drawStepNumbers(gridLeft);
    for (int i = 0; i < pattern.getTrackCount(); ++i) {
        ImGui::PushID(i);
        drawTrackRow(pattern.getTrack(i), gridLeft, highlightStep);
        ImGui::PopID();
    }
    if (pattern.getTrackCount() == 0) {
        ImGui::TextColored(theme::kMutedText, "This pattern has no tracks.");
    }
    ImGui::Dummy(ImVec2(0.f, 0.f));   // 用 SetCursorPos 排版後，ImGui 規定最後要放一個元件

    ImGui::End();
}

// 格子上方的 1~16 編號
void PatternEditorPanel::drawStepNumbers(float gridLeft) {
    const float y = ImGui::GetCursorPosY();
    for (int step = 0; step < Pattern::kStepCount; ++step) {
        char label[4];
        std::snprintf(label, sizeof(label), "%d", step + 1);
        const float textWidth = ImGui::CalcTextSize(label).x;
        ImGui::SetCursorPos(
            ImVec2(gridLeft + stepOffset(step) + (theme::kStepButtonSize - textWidth) * 0.5f, y));
        ImGui::TextColored(step % 4 == 0 ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : theme::kMutedText,
                           "%s", label);
    }
}

// 一條音軌：名稱 + 16 個格子
void PatternEditorPanel::drawTrackRow(InstrumentTrack& track, float gridLeft, int highlightStep) {
    const float rowY = ImGui::GetCursorPosY();
    ImGui::SetCursorPosY(rowY + (theme::kStepButtonSize - ImGui::GetTextLineHeight()) * 0.5f);
    if (track.hasSample()) {
        ImGui::TextUnformatted(track.getTrackName().c_str());
    } else {
        ImGui::TextDisabled("%s (no sound)", track.getTrackName().c_str());
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    for (int step = 0; step < Pattern::kStepCount; ++step) {
        ImGui::SetCursorPos(ImVec2(gridLeft + stepOffset(step), rowY));

        const bool    on    = track.isStepActive(step);
        const ImVec4& color = on ? theme::kAccent : (step % 4 == 0 ? theme::kStepOffBeat : theme::kStepOff);
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? theme::kAccentHover : theme::kStepHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::kAccentHover);
        ImGui::PushID(step);
        if (ImGui::Button("##step", ImVec2(theme::kStepButtonSize, theme::kStepButtonSize))) {
            track.toggleStep(step);
        }
        ImGui::PopID();
        ImGui::PopStyleColor(3);

        if (step == highlightStep) {   // 正在播放的位置：白色外框
            draw->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                          ImGui::GetColorU32(theme::kPlayhead), 4.f, 0, 2.f);
        }
    }
    // 換到下一列
    ImGui::SetCursorPosY(rowY + theme::kStepButtonSize + ImGui::GetStyle().ItemSpacing.y);
}
