#include "gui/ArrangementPanel.h"

#include "core/Lang.h"

#include "core/Project.h"
#include "gui/Theme.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

constexpr float kBarWidth  = 64.f;
constexpr float kBarGap    = 4.f;
constexpr const char* kDragType = "SONG_BAR";

// 每個 Pattern 一個固定顏色（黃金比例取色相，相鄰的 index 顏色差很多）
ImVec4 patternColor(int patternIndex) {
    const float hue = std::fmod(0.08f + static_cast<float>(patternIndex) * 0.618034f, 1.f);
    float r = 0.f, g = 0.f, b = 0.f;
    ImGui::ColorConvertHSVtoRGB(hue, 0.5f, 0.62f, r, g, b);
    return ImVec4(r, g, b, 1.f);
}

ImVec4 brighter(const ImVec4& c, float amount) {
    return ImVec4(std::fmin(c.x + amount, 1.f), std::fmin(c.y + amount, 1.f), std::fmin(c.z + amount, 1.f), c.w);
}

}  // namespace

float ArrangementPanel::preferredHeight() {
    const ImGuiStyle& style    = ImGui::GetStyle();
    const float       titleBar = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
    const float       header   = ImGui::GetTextLineHeightWithSpacing();
    const float       bars     = theme::kStepButtonSize + style.ScrollbarSize + 6.f;   // 跟 draw() 的 barsHeight 一樣
    return titleBar + style.WindowPadding.y * 2.f + header + bars + style.ItemSpacing.y;
}

void ArrangementPanel::draw(const ImVec2& pos, const ImVec2& size, Arrangement& song, const Project& project,
                            int playingBar, bool locked) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Song"), nullptr, kFixedPanel);

    ImGui::TextUnformatted(tr("Song"));
    ImGui::SameLine();
    if (locked) {
        ImGui::TextColored(theme::kAccent, "%s", tr("  Playing: song editing is locked."));
    } else {
        ImGui::TextColored(theme::kMutedText,
                           tr("  %d bars  -  click a bar: use the selected pattern,  drag: reorder,  right-click: remove"),
                           song.getBarCount());
    }

    // 右邊的按鈕先算好寬度，左邊的小節列用剩下的空間
    const ImGuiStyle& style   = ImGui::GetStyle();
    const float       buttons = ImGui::CalcTextSize(tr("+ Add bar")).x + ImGui::CalcTextSize(tr("Clear")).x +
                          style.FramePadding.x * 4.f + style.ItemSpacing.x * 2.f;
    const float barsWidth = std::fmax(ImGui::GetContentRegionAvail().x - buttons, 100.f);
    const float barsHeight = theme::kStepButtonSize + style.ScrollbarSize + 6.f;

    ImGui::BeginChild("bars", ImVec2(barsWidth, barsHeight), false, ImGuiWindowFlags_HorizontalScrollbar);
    drawBars(song, project, playingBar, locked);
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginDisabled(locked || song.isFull());
    if (ImGui::Button(tr("+ Add bar"))) {
        song.appendBar(project.getCurrentPatternIndex());
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip(tr("Add \"%s\" (the selected pattern) at the end of the song"),
                          project.getCurrentPattern().getName().c_str());
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(locked || song.isEmpty());
    if (ImGui::Button(tr("Clear"))) {
        song.clear();
    }
    ImGui::EndDisabled();

    applyPendingEdit(song, project);
    ImGui::End();
}

void ArrangementPanel::drawBars(Arrangement& song, const Project& project, int playingBar, bool locked) {
    if (song.isEmpty()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(theme::kMutedText, "%s", tr("No bars yet - select a pattern on the left, then press + Add bar."));
        return;
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 0.85f);   // 播放中鎖定時還是看得清楚
    ImGui::BeginDisabled(locked);

    for (int bar = 0; bar < song.getBarCount(); ++bar) {
        if (bar > 0) {
            ImGui::SameLine(0.f, kBarGap);
        }
        ImGui::PushID(bar);

        const int  patternIndex = song.getPatternAt(bar);
        const bool valid        = patternIndex < project.getPatternCount();   // Project 忘了同步時不會當掉
        const ImVec4 color      = valid ? patternColor(patternIndex) : theme::kStopButton;
        const std::string name  = valid ? project.getPattern(patternIndex).getName() : std::string("?");

        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, brighter(color, 0.12f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, brighter(color, 0.2f));
        if (ImGui::Button((name + "##bar").c_str(), ImVec2(kBarWidth, theme::kStepButtonSize))) {
            pendingSet = bar;   // 左鍵：換成目前選取的 Pattern
        }
        ImGui::PopStyleColor(3);

        // 拖曳調整順序
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload(kDragType, &bar, sizeof(int));
            ImGui::Text(tr("Bar %d: %s"), bar + 1, name.c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kDragType)) {
                pendingMoveFrom = *static_cast<const int*>(payload->Data);
                pendingMoveTo   = bar;
            }
            ImGui::EndDragDropTarget();
        }

        // 右鍵刪除
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            pendingRemove = bar;
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip(tr("Bar %d: %s"), bar + 1, name.c_str());
        }

        // 小節編號、播放頭
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        char number[8];
        std::snprintf(number, sizeof(number), "%d", bar + 1);
        drawList->AddText(ImVec2(min.x + 3.f, max.y - ImGui::GetFontSize() * 0.75f - 2.f),
                          ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.45f)), number);
        if (bar == playingBar) {
            drawList->AddRect(min, max, ImGui::GetColorU32(theme::kPlayhead), 4.f, 0, 2.f);
            if (playingBar != lastPlayingBar) {
                ImGui::SetScrollHereX(0.3f);   // 播到看不到的小節時自動捲過去
            }
        }
        ImGui::PopID();
    }

    ImGui::EndDisabled();
    ImGui::PopStyleVar();
    lastPlayingBar = playingBar;
}

void ArrangementPanel::applyPendingEdit(Arrangement& song, const Project& project) {
    if (pendingSet >= 0 && pendingSet < song.getBarCount()) {
        song.setBar(pendingSet, project.getCurrentPatternIndex());
    }
    if (pendingRemove >= 0) {
        song.removeBar(pendingRemove);
    }
    if (pendingMoveFrom >= 0 && pendingMoveFrom < song.getBarCount() && pendingMoveTo >= 0 &&
        pendingMoveTo < song.getBarCount()) {
        song.moveBar(pendingMoveFrom, pendingMoveTo);
    }
    pendingSet = pendingRemove = pendingMoveFrom = pendingMoveTo = -1;
}
