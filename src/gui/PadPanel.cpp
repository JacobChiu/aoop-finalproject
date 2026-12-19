#include "gui/PadPanel.h"

#include "core/Lang.h"

#include "gui/Theme.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;
constexpr int   kColumns   = 4;
constexpr float kPadHeight = 44.f;

ImVec4 mix(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.f);
}

}  // namespace

float PadPanel::preferredHeight() {
    const ImGuiStyle& style    = ImGui::GetStyle();
    const float       titleBar = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
    const int         rows     = DrumPads::kPadCount / kColumns;
    return titleBar + style.WindowPadding.y * 2.f + ImGui::GetFrameHeightWithSpacing() +
           rows * kPadHeight + (rows - 1) * style.ItemSpacing.y + 2.f;
}

void PadPanel::draw(const ImVec2& pos, const ImVec2& size, DrumPads& pads, Project& project,
                    const PlaybackEngine& engine) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Pads"), nullptr, kFixedPanel);

    // ---- Rec 開關 -------------------------------------------------------------
    const bool recording = pads.isRecording();
    theme::pushButtonColors(recording ? theme::kStopButton : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(recording ? tr("Rec ON") : tr("Rec"), ImVec2(80.f, 0.f))) {
        pads.setRecording(!recording);
    }
    ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tr("Ctrl+R. While playing, pad hits are written into the playing pattern,\non the nearest step."));
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(theme::kMutedText, "%s", tr("keys 1-4 Q-R A-F Z-V"));

    // ---- 4×4 打擊墊 ------------------------------------------------------------
    const bool       playing = engine.isPlaying();
    const int        patternIndex = playing ? engine.getPlayingPatternIndex() : project.getCurrentPatternIndex();
    Pattern&         pattern = project.getPattern(patternIndex);
    const std::vector<int> tracks = DrumPads::drumTracks(pattern);

    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float width   = (ImGui::GetContentRegionAvail().x - spacing * (kColumns - 1)) / kColumns;
    ImDrawList* draw    = ImGui::GetWindowDrawList();

    for (int pad = 0; pad < DrumPads::kPadCount; ++pad) {
        if (pad % kColumns != 0) {
            ImGui::SameLine();
        }
        const bool  hasTrack = pad < static_cast<int>(tracks.size());
        // 跟著拍子亮：播放中，這個打擊墊的音軌在目前這一格是打開的
        const bool  onBeat = hasTrack && playing &&
                            pattern.getTrack(tracks[pad]).isStepActive(engine.getCurrentStep());
        const float glow   = std::max(pads.getFlash(pad), onBeat ? 0.45f : 0.f);
        const ImVec4 base  = hasTrack ? theme::kStepOffBeat : theme::kStepOff;
        const ImVec4 color = mix(base, theme::kAccent, glow);

        ImGui::PushID(pad);
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, mix(color, ImVec4(1.f, 1.f, 1.f, 1.f), 0.12f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::kAccent);
        ImGui::BeginDisabled(!hasTrack);
        const std::string name = hasTrack ? pattern.getTrack(tracks[pad]).getTrackName() : std::string();
        if (ImGui::Button(("\n" + name + "##pad").c_str(), ImVec2(width, kPadHeight))) {
            pads.hit(pad, project, engine);
        }
        ImGui::EndDisabled();
        ImGui::PopStyleColor(3);

        // 左上角的按鍵字母
        const char key[2] = {DrumPads::keyForPad(pad), '\0'};
        const ImVec2 corner = ImGui::GetItemRectMin();
        draw->AddText(ImVec2(corner.x + 5.f, corner.y + 3.f), ImGui::GetColorU32(theme::kMutedText), key);
        ImGui::PopID();
    }

    ImGui::End();
}
