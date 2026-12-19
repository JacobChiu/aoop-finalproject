#include "gui/TopBar.h"

#include "core/Lang.h"

#include "gui/Theme.h"

#include <cstdio>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoScrollbar |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

}  // namespace

void TopBar::draw(const ImVec2& pos, const ImVec2& size, Project& project, PlaybackEngine& engine) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("##TopBar", nullptr, kFixedPanel);

    // 讓這一列的元件垂直置中
    const float rowHeight = ImGui::GetFrameHeight();
    ImGui::SetCursorPosY((size.y - rowHeight) * 0.5f);

    // ---- 播放 / 停止 ----------------------------------------------------------
    const bool playing = engine.isPlaying();
    theme::pushButtonColors(playing ? theme::kStopButton : theme::kPlayButton);
    if (ImGui::Button(playing ? tr("Stop") : tr("Play"), ImVec2(90.f, 0.f))) {
        engine.togglePlay();
    }
    ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tr("Space"));

    // ---- BPM -----------------------------------------------------------------
    ImGui::SameLine(0.f, 16.f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("BPM");
    ImGui::SameLine();
    int bpm = project.getBpm();
    ImGui::SetNextItemWidth(130.f);
    if (ImGui::SliderInt("##bpm", &bpm, Project::kMinBpm, Project::kMaxBpm)) {
        project.setBpm(bpm);
    }
    ImGui::SetItemTooltip("%s", tr("Drag to change tempo, Ctrl+click to type a value"));

    // ---- Tap tempo：按鈕或 T 鍵 -----------------------------------------------------
    ImGui::SameLine();
    const ImGuiIO& io     = ImGui::GetIO();
    const bool     tapKey = !io.WantCaptureKeyboard && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_T, false);
    if (ImGui::Button("Tap") || tapKey) {
        if (const int tapped = tapTempo.tap(ImGui::GetTime()); tapped > 0) {
            project.setBpm(tapped);
        }
    }
    ImGui::SetItemTooltip("%s", tr("Tap tempo (T): tap along with the beat a few times to set the BPM"));

    // ---- 節拍器 ----------------------------------------------------------------
    ImGui::SameLine();
    Metronome& metronome = engine.getMetronome();
    const bool clickOn   = metronome.isEnabled();
    theme::pushButtonColors(clickOn ? theme::kPlayButton : ImGui::GetStyleColorVec4(ImGuiCol_Button));
    if (ImGui::Button(tr("Click"))) {
        metronome.setEnabled(!clickOn);
    }
    ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tr("Metronome: a click on every beat, higher on the first beat"));

    // ---- Swing ---------------------------------------------------------------
    ImGui::SameLine(0.f, 16.f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Swing");
    ImGui::SameLine();
    int swing = project.getSwing();
    ImGui::SetNextItemWidth(90.f);
    if (ImGui::SliderInt("##swing", &swing, Project::kMinSwing, Project::kMaxSwing, "%d%%")) {
        project.setSwing(swing);
    }
    ImGui::SetItemTooltip("%s", tr("Swing: delays every second step for a shuffled groove. 50% = straight"));

    // ---- 播放模式 ---------------------------------------------------------------
    ImGui::SameLine(0.f, 16.f);
    const PlaybackEngine::Mode mode = engine.getMode();
    if (ImGui::RadioButton(tr("Loop pattern"), mode == PlaybackEngine::Mode::LoopPattern)) {
        engine.setMode(PlaybackEngine::Mode::LoopPattern);
    }
    ImGui::SetItemTooltip("%s", tr("Repeat the selected pattern"));
    ImGui::SameLine();
    if (ImGui::RadioButton(tr("Play all"), mode == PlaybackEngine::Mode::PlayAll)) {
        engine.setMode(PlaybackEngine::Mode::PlayAll);
    }
    ImGui::SetItemTooltip("%s", tr("Play every pattern in list order, then start again"));
    ImGui::SameLine();
    // 歌曲還沒有小節時不能選 Song（選了也只是循環目前 Pattern，容易誤會）
    const bool songEmpty = project.getSong().isEmpty();
    if (songEmpty && mode == PlaybackEngine::Mode::Song) {
        engine.setMode(PlaybackEngine::Mode::LoopPattern);   // 歌曲被清空了：自動改回 Loop pattern
    }
    ImGui::BeginDisabled(songEmpty);
    if (ImGui::RadioButton(tr("Song"), engine.getMode() == PlaybackEngine::Mode::Song)) {
        engine.setMode(PlaybackEngine::Mode::Song);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", songEmpty ? tr("Add bars to the song first (+ Add bar)")
                                    : tr("Play the song bar by bar, then start again"));
    }

    // ---- 目前位置 ---------------------------------------------------------------
    // 先組好狀態文字，量好寬度：放得下才畫 16 個小燈（視窗窄或中文字比較長時只顯示文字）
    char status[160];
    if (playing) {
        const Pattern& now = project.getPattern(engine.getPlayingPatternIndex());
        const int      bar = engine.getPlayingBar();
        if (bar >= 0) {   // Song 模式：多顯示第幾小節
            std::snprintf(status, sizeof(status), tr("Bar %d/%d  %s  %2d/16"), bar + 1,
                          project.getSong().getBarCount(), now.getName().c_str(), engine.getCurrentStep() + 1);
        } else {
            std::snprintf(status, sizeof(status), "%s  %2d/16", now.getName().c_str(),
                          engine.getCurrentStep() + 1);
        }
    } else {
        std::snprintf(status, sizeof(status), "%s", tr("Stopped"));
    }
    constexpr float kGapBeforeLights = 20.f;
    constexpr float kGapBeforeText   = 12.f;
    ImGui::SameLine(0.f, kGapBeforeLights);
    const float room = ImGui::GetContentRegionAvail().x;
    if (room >= stepLightsWidth() + kGapBeforeText + ImGui::CalcTextSize(status).x) {
        drawStepLights(engine);
        ImGui::SameLine(0.f, kGapBeforeText);
    }
    ImGui::AlignTextToFramePadding();
    if (playing) {
        ImGui::TextUnformatted(status);
    } else {
        ImGui::TextColored(theme::kMutedText, "%s", status);
    }

    ImGui::End();
}

float TopBar::stepLightsWidth() {
    return 16.f * (12.f + 3.f) + 3.f * 7.f;   // 跟 drawStepLights 的尺寸一樣
}

// 16 個小燈：播放中那一格亮橘色；每拍第一格稍微亮一點，方便看拍子
void TopBar::drawStepLights(const PlaybackEngine& engine) {
    constexpr float kLight    = 12.f;
    constexpr float kGap      = 3.f;
    constexpr float kGroupGap = 7.f;

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float  top    = origin.y + (ImGui::GetFrameHeight() - kLight) * 0.5f;
    ImDrawList*  draw   = ImGui::GetWindowDrawList();

    float x = origin.x;
    for (int step = 0; step < Pattern::kStepCount; ++step) {
        if (step > 0 && step % 4 == 0) {
            x += kGroupGap;
        }
        const bool lit = engine.isPlaying() && engine.getCurrentStep() == step;
        const ImVec4& color = lit ? theme::kAccent : (step % 4 == 0 ? theme::kStepOffBeat : theme::kStepOff);
        draw->AddRectFilled(ImVec2(x, top), ImVec2(x + kLight, top + kLight),
                            ImGui::GetColorU32(color), 2.f);
        x += kLight + kGap;
    }
    ImGui::Dummy(ImVec2(x - origin.x, ImGui::GetFrameHeight()));
}
