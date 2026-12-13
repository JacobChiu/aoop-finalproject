#include "gui/PatternEditorPanel.h"

#include "gui/Theme.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

// ---- 版面尺寸（格子大小沿用 Theme，跟組員 B 的畫面一致）----------------------
constexpr float kStepGap        = 3.f;    // 格子之間
constexpr float kBeatGap        = 10.f;   // 每 4 格（一拍）之間多空一點
constexpr float kNameColWidth   = 110.f;
constexpr float kSoundColWidth  = 150.f;
constexpr float kVolumeColWidth = 100.f;

// 第 step 格左邊相對於格子欄起點的距離
float stepOffset(int step) {
    const int beats = step / 4;
    return static_cast<float>(step) * theme::kStepButtonSize +
           static_cast<float>(step - beats) * kStepGap + static_cast<float>(beats) * kBeatGap;
}

float stepsColumnWidth() { return stepOffset(Pattern::kStepCount - 1) + theme::kStepButtonSize; }

ImVec4 lerp(const ImVec4& a, const ImVec4& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}

// 只取檔名（路徑分隔符號 / 和反斜線都處理）
std::string fileNameOf(const std::string& path) {
    const auto pos = path.find_last_of("/\\");
    return pos == std::string::npos ? path : path.substr(pos + 1);
}

}  // namespace

// =============================================================================
// 進入點（參數與組員 B 的 MainScreen 約定好，不要改）
// =============================================================================
void PatternEditorPanel::draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern,
                              int highlightStep) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("Pattern editor", nullptr, kFixedPanel);

    drawHeader(pattern);
    drawTrackTable(pattern, highlightStep);

    ImGui::End();
}

// =============================================================================
// 標題列
// =============================================================================
void PatternEditorPanel::drawHeader(const Pattern& pattern) {
    ImGui::TextUnformatted(pattern.getName().c_str());
    ImGui::SameLine();
    ImGui::TextColored(theme::kMutedText, "  %d tracks  -  left-click a square: on / off,  right-click: velocity",
                       pattern.getTrackCount());
    ImGui::Spacing();
}

// =============================================================================
// 音軌表格
// =============================================================================
void PatternEditorPanel::drawTrackTable(Pattern& pattern, int highlightStep) {
    if (pattern.getTrackCount() == 0) {
        ImGui::TextColored(theme::kMutedText, "This pattern has no tracks.");
        return;
    }

    const ImGuiTableFlags flags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollX |
                                  ImGuiTableFlags_ScrollY;
    const float footer = 0.f;
    const ImVec2 tableSize(0.f, std::max(ImGui::GetContentRegionAvail().y - footer, 120.f));

    const int columns = 4;
    if (!ImGui::BeginTable("tracks", columns, flags, tableSize)) {
        return;
    }
    ImGui::TableSetupScrollFreeze(1, 1);   // 捲動時第一欄（名稱）和標題列固定不動
    ImGui::TableSetupColumn("Track", ImGuiTableColumnFlags_WidthFixed, kNameColWidth);
    ImGui::TableSetupColumn("Sound", ImGuiTableColumnFlags_WidthFixed, kSoundColWidth);
    ImGui::TableSetupColumn("Volume", ImGuiTableColumnFlags_WidthFixed, kVolumeColWidth);
    ImGui::TableSetupColumn("Steps", ImGuiTableColumnFlags_WidthFixed, stepsColumnWidth());
    drawStepNumberRow();

    for (int i = 0; i < pattern.getTrackCount(); ++i) {
        drawTrackRow(pattern, i, highlightStep);
    }
    ImGui::EndTable();
}

// 標題列：一般欄位顯示名稱，「Steps」欄改成 1~16 的編號，對齊下面的格子
void PatternEditorPanel::drawStepNumberRow() {
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    const int columns = ImGui::TableGetColumnCount();
    for (int column = 0; column < columns; ++column) {
        ImGui::TableSetColumnIndex(column);
        if (column != 3) {
            ImGui::TableHeader(ImGui::TableGetColumnName(column));
            continue;
        }
        const float left = ImGui::GetCursorPosX();
        for (int step = 0; step < Pattern::kStepCount; ++step) {
            char label[4];
            std::snprintf(label, sizeof(label), "%d", step + 1);
            const float textWidth = ImGui::CalcTextSize(label).x;
            if (step > 0) {
                ImGui::SameLine();
            }
            ImGui::SetCursorPosX(left + stepOffset(step) + (theme::kStepButtonSize - textWidth) * 0.5f);
            ImGui::TextColored(step % 4 == 0 ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : theme::kMutedText,
                               "%s", label);
        }
    }
}

void PatternEditorPanel::drawTrackRow(Pattern& pattern, int index, int highlightStep) {
    InstrumentTrack& track = pattern.getTrack(index);
    ImGui::PushID(index);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, theme::kStepButtonSize + 4.f);

    // ---- 名稱：直接在格子裡改 ------------------------------------------------
    ImGui::TableSetColumnIndex(0);
    {
        char nameBuffer[64];
        std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", track.getTrackName().c_str());
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputText("##name", nameBuffer, sizeof(nameBuffer))) {
            track.setTrackName(nameBuffer);
        }
    }

    // ---- 音色 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(1);
    if (track.hasSample()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(fileNameOf(track.getWavFilePath()).c_str());
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s\n%.2f s", track.getWavFilePath().c_str(), track.getSampleDuration());
        }
    } else {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(theme::kMutedText, "(no sound)");
    }

    // ---- 音量 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(2);
    {
        float volume = track.getVolume();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::SliderFloat("##volume", &volume, InstrumentTrack::kMinVolume,
                               InstrumentTrack::kMaxVolume, "Vol %.0f")) {
            track.setVolume(volume);
        }
    }

    // ---- 16 格步進 -----------------------------------------------------------
    ImGui::TableSetColumnIndex(3);
    drawStepCells(track, highlightStep);

    ImGui::PopID();
}

void PatternEditorPanel::drawStepCells(InstrumentTrack& track, int highlightStep) {
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float left     = ImGui::GetCursorPosX();

    for (int step = 0; step < Pattern::kStepCount; ++step) {
        if (step > 0) {
            ImGui::SameLine();
        }
        ImGui::SetCursorPosX(left + stepOffset(step));
        ImGui::PushID(step);

        Step&      cell = track.getStep(step);
        const bool on   = cell.getIsActive();
        const ImVec4 off = (step % 4 == 0) ? theme::kStepOffBeat : theme::kStepOff;
        // 打開的格子：力度越大越亮
        const float  strength = static_cast<float>(cell.getVelocity()) / static_cast<float>(Step::kMaxVelocity);
        const ImVec4 color    = on ? lerp(theme::kStepOffBeat, theme::kAccent, 0.35f + 0.65f * strength) : off;
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? theme::kAccentHover : theme::kStepHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::kAccentHover);
        if (ImGui::Button("##step", ImVec2(theme::kStepButtonSize, theme::kStepButtonSize))) {
            track.toggleStep(step);
        }
        ImGui::PopStyleColor(3);

        if (step == highlightStep) {   // 正在播放的位置：白色外框
            drawList->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                              ImGui::GetColorU32(theme::kPlayhead), 4.f, 0, 2.f);
        }

        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Step %d  %s  velocity %d", step + 1, on ? "on" : "off", cell.getVelocity());
        }
        // 右鍵：調整這一步的力度
        if (ImGui::BeginPopupContextItem("velocity")) {
            ImGui::Text("%s - step %d", track.getTrackName().c_str(), step + 1);
            int velocity = cell.getVelocity();
            ImGui::SetNextItemWidth(180.f);
            if (ImGui::SliderInt("Velocity", &velocity, Step::kMinVelocity, Step::kMaxVelocity)) {
                cell.setVelocity(velocity);
                cell.setActive(true);   // 調了力度就代表要這一步發聲
            }
            if (ImGui::Button(cell.getIsActive() ? "Turn off" : "Turn on")) {
                cell.toggle();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
}
