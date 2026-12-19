#include "gui/ArrangementPanel.h"

#include "core/Lang.h"

#include "core/Project.h"
#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

constexpr float kBarWidth  = 88.f;   // 組員 B（介面改版）：64 → 88，Pattern 名稱放得下
constexpr float kBarGap    = 4.f;
constexpr const char* kDragType = "SONG_BAR";

// 每個 Pattern 一個固定顏色（組員 B：搬到 theme::patternColor()，Pattern 列表也用同一個顏色）
ImVec4 patternColor(int patternIndex) { return theme::patternColor(patternIndex); }


}  // namespace

float ArrangementPanel::preferredHeight() {
    const ImGuiStyle& style    = ImGui::GetStyle();
    const float       titleBar = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
    const float       bars     = theme::kStepButtonSize + style.ScrollbarSize + 6.f;   // 跟 draw() 的 barsHeight 一樣
    return titleBar + style.WindowPadding.y * 2.f + bars + 2.f;
}

void ArrangementPanel::draw(const ImVec2& pos, const ImVec2& size, Arrangement& song, const Project& project,
                            int playingBar, bool locked) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Song"), nullptr, kFixedPanel | widgets::kHeaderlessPanel);

    // 組員 B（介面改版）：標題和說明文字合併成自訂的標題列，省下一行
    char note[256];
    if (locked) {
        std::snprintf(note, sizeof(note), "%s", tr("  Playing: song editing is locked."));
    } else {
        std::snprintf(note, sizeof(note),
                      tr("  %d bars  -  click a bar: use the selected pattern,  drag: reorder,  right-click: remove"),
                      song.getBarCount());
    }
    widgets::panelHeader(tr("Song"), theme::beatGroupColor(1), note, locked ? theme::kAccent : ImVec4(0.f, 0.f, 0.f, 0.f));

    // 右邊的按鈕先算好寬度，左邊的小節列用剩下的空間
    const ImGuiStyle& style   = ImGui::GetStyle();
    const float       icons   = 2.f * (ImGui::GetFontSize() * 0.9f + 6.f);   // 兩顆按鈕上的圖示
    const float       buttons = ImGui::CalcTextSize(widgets::withoutPlus(tr("+ Add bar"))).x + ImGui::CalcTextSize(tr("Clear")).x + icons +
                          style.FramePadding.x * 4.f + style.ItemSpacing.x * 2.f;
    const float barsWidth = std::fmax(ImGui::GetContentRegionAvail().x - buttons, 100.f);
    const float barsHeight = theme::kStepButtonSize + style.ScrollbarSize + 6.f;

    ImGui::BeginChild("bars", ImVec2(barsWidth, barsHeight), false, ImGuiWindowFlags_HorizontalScrollbar);
    drawBars(song, project, playingBar, locked);
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginDisabled(locked || song.isFull());
    if (widgets::button(widgets::withoutPlus(tr("+ Add bar")), ImVec2(0.f, 0.f), widgets::ButtonKind::Normal,
                        widgets::Icon::Plus)) {
        song.appendBar(project.getCurrentPatternIndex());
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip(tr("Add \"%s\" (the selected pattern) at the end of the song"),
                          project.getCurrentPattern().getName().c_str());
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(locked || song.isEmpty());
    if (widgets::button(tr("Clear"), ImVec2(0.f, 0.f), widgets::ButtonKind::Normal, widgets::Icon::Trash)) {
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

        // 組員 B（介面改版）：小節方塊畫成 Pattern 顏色的鍵帽
        if (widgets::colorKey("##bar", ImVec2(kBarWidth, theme::kStepButtonSize), color)) {
            pendingSet = bar;   // 左鍵：換成目前選取的 Pattern
        }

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

        // 小節編號（小字）+ Pattern 名稱（組員 B 改外觀：分開畫，不再重疊）、播放頭
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        char number[8];
        std::snprintf(number, sizeof(number), "%d", bar + 1);
        ImFont*     small   = theme::smallFont();
        const float numberW = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.f, number).x;
        const float midY    = (min.y + max.y) * 0.5f;
        drawList->AddText(small, small->FontSize, ImVec2(min.x + 6.f, midY - small->FontSize * 0.5f),
                          theme::u32(theme::kMutedText), number);
        ImGui::PushClipRect(min, ImVec2(max.x - 4.f, max.y), true);
        drawList->AddText(ImVec2(min.x + 12.f + numberW, midY - ImGui::GetFontSize() * 0.5f),
                          theme::u32(theme::kText), name.c_str());
        ImGui::PopClipRect();
        if (bar == playingBar) {
            drawList->AddRect(min, max, ImGui::GetColorU32(theme::kPlayhead), theme::kRadius, 0, 2.f);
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
