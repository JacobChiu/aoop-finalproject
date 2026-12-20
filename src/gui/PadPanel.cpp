#include "gui/PadPanel.h"

#include "core/Lang.h"

#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;
constexpr int   kColumns   = 4;
constexpr int   kRows      = DrumPads::kPadCount / kColumns;
constexpr float kPadHeight = 46.f;
constexpr float kSpacing   = 6.f;

// 墊子以外的高度：標題列、Rec、錄音對齊、墊子之間的空隙
float fixedHeight() {
    const ImGuiStyle& style    = ImGui::GetStyle();
    const float       titleBar = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
    return titleBar + style.WindowPadding.y * 2.f + ImGui::GetFrameHeightWithSpacing() * 2.f +
           (kRows - 1) * kSpacing + 4.f;
}

// 最小的墊子：上面按鍵字母、下面音軌名稱，中間留一點空
float minPadHeight() { return theme::smallFont()->FontSize * 2.f + 10.f; }

}  // namespace

float PadPanel::preferredHeight() { return fixedHeight() + kRows * kPadHeight; }

float PadPanel::minimumHeight() { return fixedHeight() + kRows * minPadHeight(); }

void PadPanel::draw(const ImVec2& pos, const ImVec2& size, DrumPads& pads, Project& project,
                    const PlaybackEngine& engine) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Pads"), nullptr, kFixedPanel | widgets::kHeaderlessPanel);
    widgets::panelHeader(tr("Pads"), theme::kAccent, pads.isRecording() ? tr("Rec ON") : tr("keys 1-4 Q-R A-F Z-V"),
                         pads.isRecording() ? theme::kStopButton : ImVec4(0.f, 0.f, 0.f, 0.f));

    // ---- Rec 開關：紅色圓點，錄音中亮起來 -------------------------------------------
    // 和上方的「節拍器」同一種開關：鍵帽 + LED
    const bool recording = pads.isRecording();
    if (widgets::ledToggle(tr("Rec"), recording, theme::kStopButton, ImVec2(-1.f, 0.f))) {
        pads.setRecording(!recording);
    }
    ImGui::SetItemTooltip("%s", tr("Ctrl+R. While playing, pad hits are written into the playing pattern,\non the nearest grid line. You hear the hit right away."));

    // ---- 錄音對齊解析度（像 MPC 的 Timing Correct）：1/16、1/8、1/4 -------------------------
    static const char* const kGridLabels[] = {"1/16", "1/8", "1/4"};
    const char* const        tips[]        = {tr("Record grid: 1/16 note, every step"),
                                              tr("Record grid: 1/8 note, every 2 steps"),
                                              tr("Record grid: 1/4 note, on the beats only")};
    int grid = 0;
    for (int i = 0; i < 3; ++i) {
        if (DrumPads::kGridChoices[i] == pads.getGridSteps()) grid = i;
    }
    if (widgets::segmented("##grid", kGridLabels, 3, &grid, nullptr, tips)) {
        pads.setGridSteps(DrumPads::kGridChoices[grid]);
    }

    // ---- 4×4 打擊墊：每個墊子用它那條音軌的顏色（和編輯畫面一樣） -----------------------------
    const bool       playing = engine.isPlaying();
    const int        patternIndex = playing ? engine.getPlayingPatternIndex() : project.getCurrentPatternIndex();
    Pattern&         pattern = project.getPattern(patternIndex);
    const std::vector<int> tracks = DrumPads::drumTracks(pattern);

    const float spacing = kSpacing;
    const float width   = (ImGui::GetContentRegionAvail().x - spacing * (kColumns - 1)) / kColumns;
    // 面板比較矮（視窗小、介面放大）時墊子跟著變矮，不要擠掉上面的 Pattern 列表
    const float height  = std::clamp((size.y - fixedHeight()) / kRows, minPadHeight(), kPadHeight);
    ImDrawList* draw    = ImGui::GetWindowDrawList();
    ImFont*     small   = theme::smallFont();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing, spacing));

    for (int pad = 0; pad < DrumPads::kPadCount; ++pad) {
        if (pad % kColumns != 0) {
            ImGui::SameLine();
        }
        const bool hasTrack = pad < static_cast<int>(tracks.size());
        // 跟著拍子亮：播放中，這個打擊墊的音軌在目前這一格是打開的
        const bool  onBeat = hasTrack && playing &&
                            pattern.getTrack(tracks[pad]).isStepActive(engine.getCurrentStep());
        const float glow   = std::max(pads.getFlash(pad), onBeat ? 0.45f : 0.f);
        const ImVec4 color = hasTrack ? theme::trackColor(tracks[pad]) : theme::kStepOff;

        ImGui::PushID(pad);
        ImGui::BeginDisabled(!hasTrack);
        const bool hit = ImGui::InvisibleButton("##pad", ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::EndDisabled();
        if (hit) {
            pads.hit(pad, project, engine);
        }

        // 墊子本體：平常是暗暗的音軌顏色 + 一圈音軌顏色的框，敲下去 / 跟著拍子亮起來
        // （顏色、圓角、反光都和步進格子用同一組設定）
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImVec4 body = hasTrack ? theme::mix(theme::kStepOff, color, 0.22f + 0.78f * glow) : theme::kStepOff;
        if (hovered && hasTrack) {
            body = theme::lighten(body, 0.05f);
        }
        draw->AddRectFilled(min, max, theme::u32(body), theme::kRadius);
        if (glow > 0.f) {   // 亮的時候：上半部反光（和格子一樣）+ 外面一圈光
            const ImU32 shine = theme::u32(ImVec4(1.f, 1.f, 1.f, 0.18f * glow));
            const ImU32 clear = theme::u32(ImVec4(1.f, 1.f, 1.f, 0.f));
            draw->AddRectFilledMultiColor(ImVec2(min.x + 2.f, min.y + 2.f), ImVec2(max.x - 2.f, (min.y + max.y) * 0.5f),
                                          shine, shine, clear, clear);
            draw->AddRect(ImVec2(min.x - 2.f, min.y - 2.f), ImVec2(max.x + 2.f, max.y + 2.f),
                          theme::u32(theme::withAlpha(color, 0.45f * glow)), theme::kRadius + 2.f, 0, 2.f);
        }
        draw->AddRect(min, max, theme::u32(theme::withAlpha(color, hasTrack ? 0.55f : 0.f)), theme::kRadius, 0, 1.f);

        // 左上角按鍵字母、左下角音軌名稱
        const char key[2] = {DrumPads::keyForPad(pad), '\0'};
        const ImVec4 label = glow > 0.5f ? ImVec4(0.06f, 0.06f, 0.07f, 1.f) : theme::kMutedText;
        draw->AddText(small, small->FontSize, ImVec2(min.x + 6.f, min.y + 4.f), theme::u32(label), key);
        if (hasTrack) {
            const std::string& name = pattern.getTrack(tracks[pad]).getTrackName();
            ImGui::PushClipRect(min, ImVec2(max.x - 4.f, max.y), true);
            draw->AddText(small, small->FontSize, ImVec2(min.x + 6.f, max.y - small->FontSize - 5.f),
                          theme::u32(glow > 0.5f ? label : theme::kText), name.c_str());
            ImGui::PopClipRect();
        }
        ImGui::PopID();
    }
    ImGui::PopStyleVar();

    ImGui::End();
}
