#include "gui/TopBar.h"

#include "core/Lang.h"

#include "gui/Theme.h"
#include "gui/Widgets.h"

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
    ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::kBackground);
    ImGui::Begin("##TopBar", nullptr, kFixedPanel);
    ImGui::PopStyleColor();

    const float top = pos.y;   // 每一塊都依照這一列的高度垂直置中
    auto centerY = [&](float height) { ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, top + (size.y - height) * 0.5f)); };
    const bool playing = engine.isPlaying();

    // ---- 播放 / 停止：大的圖示按鈕 ----------------------------------------------------
    constexpr float kTransport = 46.f;
    centerY(kTransport);
    if (widgets::iconButton("##play", playing ? widgets::Icon::Stop : widgets::Icon::Play, kTransport,
                            playing ? theme::kStopButton : theme::kPlayButton, playing)) {
        engine.togglePlay();
    }
    if (playing) {
        // 每一拍的第一格：播放鍵外面一圈光往外散開、慢慢變淡（跟著拍子呼吸）
        const int   step  = engine.getCurrentStep();
        const float phase = (static_cast<float>(step % 4) + static_cast<float>(engine.getStepProgress())) / 4.f;   // 0~1：這一拍走到哪
        const float pulse = 1.f - phase;
        const ImVec2 min  = ImGui::GetItemRectMin();
        const ImVec2 max  = ImGui::GetItemRectMax();
        const float grow  = 3.f + phase * 6.f;
        ImGui::GetWindowDrawList()->AddRect(ImVec2(min.x - grow, min.y - grow), ImVec2(max.x + grow, max.y + grow),
                                            theme::u32(theme::withAlpha(theme::kStopButton, 0.45f * pulse * pulse)),
                                            12.f + grow, 0, 2.f);
    }
    ImGui::SetItemTooltip("%s", playing ? tr("Stop (Space)") : tr("Play (Space)"));

    // ---- LCD 資訊窗 ----------------------------------------------------------------
    ImGui::SameLine(0.f, 14.f);
    drawLcd(project, engine, top + (size.y - kLcdSize.y) * 0.5f);

    // ---- BPM、Swing 旋鈕 -------------------------------------------------------------
    constexpr float kBigKnob = 16.f;
    const float bigBlock = kBigKnob * 2.f + 4.f + theme::smallFont()->FontSize + 2.f;
    ImGui::SameLine(0.f, 16.f);
    centerY(bigBlock);
    int bpm = project.getBpm();
    if (widgets::labeledKnobInt("##bpm", "BPM", &bpm, Project::kMinBpm, Project::kMaxBpm, 120,
                                tr("BPM %d  (drag up / down, Shift = fine, double-click = 120)"), theme::kAccent, kBigKnob)) {
        project.setBpm(bpm);
    }
    ImGui::SameLine(0.f, 10.f);
    centerY(bigBlock);
    int swing = project.getSwing();
    if (widgets::labeledKnobInt("##swing", "SWING", &swing, Project::kMinSwing, Project::kMaxSwing, Project::kMinSwing,
                                tr("Swing %d%%: delays every second step for a shuffled groove. 50%% = straight"),
                                theme::kAccent, kBigKnob)) {
        project.setSwing(swing);
    }

    // ---- Tap、節拍器：上下兩顆小按鈕 ----------------------------------------------------------
    ImGui::SameLine(0.f, 12.f);
    const float smallH  = ImGui::GetFrameHeight();
    const float stacked = smallH * 2.f + 4.f;
    centerY(stacked);
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.f, 4.f));
    const ImGuiIO& io     = ImGui::GetIO();
    const bool     tapKey = !io.WantCaptureKeyboard && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_T, false);
    // TAP 上的 LED 照目前的 BPM 一直閃（停止時也是），敲的時候可以對著它
    const double beat   = ImGui::GetTime() * project.getBpm() / 60.0;
    const bool   ledOn  = (beat - static_cast<double>(static_cast<long long>(beat))) < 0.18;
    if (widgets::ledToggle("TAP", ledOn, theme::kAccent, ImVec2(80.f, 0.f)) || tapKey) {
        if (const int tapped = tapTempo.tap(ImGui::GetTime()); tapped > 0) {
            project.setBpm(tapped);
        }
    }
    ImGui::SetItemTooltip("%s", tr("Tap tempo (T): tap along with the beat a few times to set the BPM"));
    Metronome& metronome = engine.getMetronome();
    if (widgets::ledToggle(tr("Click"), metronome.isEnabled(), theme::kPlayButton, ImVec2(80.f, 0.f))) {
        metronome.setEnabled(!metronome.isEnabled());
    }
    ImGui::SetItemTooltip("%s", tr("Metronome: a click on every beat, higher on the first beat"));
    ImGui::PopStyleVar();
    ImGui::EndGroup();

    // ---- 播放模式：一排互斥的按鈕 ------------------------------------------------------------
    const bool songEmpty = project.getSong().isEmpty();
    if (songEmpty && engine.getMode() == PlaybackEngine::Mode::Song) {
        engine.setMode(PlaybackEngine::Mode::LoopPattern);   // 歌曲被清空了：自動改回 Loop pattern
    }
    const char* labels[]   = {tr("Loop pattern"), tr("Play all"), tr("Song")};
    const bool  disabled[] = {false, false, songEmpty};
    const char* tips[]     = {tr("Repeat the selected pattern"), tr("Play every pattern in list order, then start again"),
                              songEmpty ? tr("Add bars to the song first (+ Add bar)")
                                        : tr("Play the song bar by bar, then start again")};
    int mode = static_cast<int>(engine.getMode());
    ImGui::SameLine(0.f, 16.f);
    centerY(ImGui::GetFrameHeight());
    if (widgets::segmented("mode", labels, 3, &mode, disabled, tips)) {
        engine.setMode(static_cast<PlaybackEngine::Mode>(mode));
    }
    // Pattern 排隊：打開時播放中換 Pattern 要等這一小節播完（Elektron、TR-8S 的做法）
    ImGui::SameLine(0.f, 10.f);
    centerY(ImGui::GetFrameHeight());
    if (widgets::ledToggle(tr("Bar end"), engine.getSwitchAtBarEnd(), theme::kAccent, ImVec2(0.f, 0.f))) {
        engine.setSwitchAtBarEnd(!engine.getSwitchAtBarEnd());
    }
    ImGui::SetItemTooltip("%s", tr("On: picking another pattern while playing waits for the end of the bar,\nso the groove never breaks. Off: switch on the next step."));

    ImGui::End();
}

// LCD：大字 BPM，旁邊是小節、格數、Pattern 名稱，最下面 16 個小燈
void TopBar::drawLcd(const Project& project, const PlaybackEngine& engine, float y) {
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, y));
    const ImVec2 o       = widgets::beginLcd(kLcdSize);
    ImDrawList*  draw    = ImGui::GetWindowDrawList();
    ImFont*      big     = theme::lcdFont();
    ImFont*      small   = theme::lcdSmallFont();
    const ImU32  text    = theme::u32(theme::kLcdText);
    const ImU32  dim     = theme::u32(theme::withAlpha(theme::kLcdText, 0.55f));
    const bool   playing = engine.isPlaying();
    char         buffer[64];

    // 左：BPM
    std::snprintf(buffer, sizeof(buffer), "%3d", project.getBpm());
    draw->AddText(big, big->FontSize, ImVec2(o.x + 12.f, o.y + 6.f), text, buffer);
    const float bpmRight = o.x + 12.f + big->CalcTextSizeA(big->FontSize, FLT_MAX, 0.f, "000").x;
    draw->AddText(small, small->FontSize, ImVec2(bpmRight + 5.f, o.y + 10.f), dim, "BPM");
    std::snprintf(buffer, sizeof(buffer), "SW %d%%", project.getSwing());
    draw->AddText(small, small->FontSize, ImVec2(bpmRight + 5.f, o.y + 25.f), dim, buffer);

    // 中：小節 / 格數
    const float col = o.x + 150.f;
    const int   bar = engine.getPlayingBar();
    if (bar >= 0) {
        std::snprintf(buffer, sizeof(buffer), "BAR  %02d/%02d", bar + 1, project.getSong().getBarCount());
    } else {
        std::snprintf(buffer, sizeof(buffer), "BAR  --/--");
    }
    draw->AddText(small, small->FontSize, ImVec2(col, o.y + 8.f), bar >= 0 ? text : dim, buffer);
    if (playing) {
        std::snprintf(buffer, sizeof(buffer), "STEP %02d/16", engine.getCurrentStep() + 1);
    } else {
        std::snprintf(buffer, sizeof(buffer), "STEP --/16");
    }
    draw->AddText(small, small->FontSize, ImVec2(col, o.y + 24.f), playing ? text : dim, buffer);

    // 右：狀態與 Pattern 名稱
    const float right = o.x + 260.f;
    const char* state = !playing ? "STOP" : (bar >= 0 ? "SONG" : "PLAY");
    draw->AddText(small, small->FontSize, ImVec2(right, o.y + 8.f), playing ? text : dim, state);
    const int   index = playing ? engine.getPlayingPatternIndex() : project.getCurrentPatternIndex();
    const std::string& name = project.getPattern(index).getName();
    ImGui::PushClipRect(ImVec2(right, o.y), ImVec2(o.x + kLcdSize.x - 8.f, o.y + kLcdSize.y), true);
    draw->AddText(ImVec2(right, o.y + 22.f), text, name.c_str());
    ImGui::PopClipRect();

    widgets::lcdStepLights(ImVec2(o.x + 12.f, o.y + kLcdSize.y - 12.f), kLcdSize.x - 24.f, engine.getCurrentStep(),
                           playing);
}
