#include "gui/PatternEditorPanel.h"

#include "core/Euclidean.h"
#include "core/Filter.h"
#include "core/Instruments.h"
#include "core/Lang.h"

#include "gui/Theme.h"
#include "gui/Widgets.h"
#include "platform/Paths.h"
#include "platform/WavPicker.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>
#include <utility>

namespace {

constexpr ImGuiWindowFlags kFixedPanel = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

// ---- 版面尺寸（格子大小沿用 Theme，跟組員 B 的畫面一致）----------------------
constexpr float kStepGap        = 3.f;    // 格子之間
constexpr float kBeatGap        = 10.f;   // 每 4 格（一拍）之間多空一點
// 組員 B（介面改版）：音色欄和音量欄合併成「旋鈕」欄，換音色、上移下移、刪除收進每列最右邊的「⋯」選單
constexpr float kNameColWidth   = 190.f;   // 色條 + 試聽 + 名稱 + M / S
constexpr float kKnobSlot       = 40.f;    // 每個旋鈕佔的寬度
constexpr int   kKnobCount      = 5;       // VOL / TUNE / DECAY / PAN（TR-808 面板上的叫法）+ FILTER（組員 B）
constexpr float kKnobsColWidth  = kKnobSlot * kKnobCount;
constexpr float kMoreColWidth   = 28.f;
constexpr float kRowHeight      = 36.f;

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

// 檔名去掉副檔名，當作新音軌的名稱
std::string stemOf(const std::string& path) {
    std::string name = fileNameOf(path);
    const auto  dot  = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

constexpr const char* kDeletePopupId = "Delete track?";
constexpr const char* kPathPopupId   = "Load .wav from path";
constexpr const char* kAddMelodyMenu = "addMelodyMenu";

// ---- piano roll 視窗的尺寸 ----------------------------------------------------
constexpr float kKeyWidth   = 56.f;   // 左邊琴鍵
constexpr float kCellWidth  = 34.f;
constexpr float kRollRowHeight = 20.f;
constexpr float kRollBeatGap = 4.f;   // 每一拍之間多空一點

// 第 step 格左邊相對於 piano roll 左上角的距離（step = 16 → 整個寬度）
float rollX(int step) {
    return kKeyWidth + static_cast<float>(step) * kCellWidth + static_cast<float>(step / 4) * kRollBeatGap;
}

bool isBlackKey(int midiNote) {
    switch (((midiNote % 12) + 12) % 12) {
        case 1: case 3: case 6: case 8: case 10: return true;
        default: return false;
    }
}

}  // namespace

// =============================================================================
// 進入點（參數與組員 B 的 MainScreen 約定好，不要改）
// =============================================================================
void PatternEditorPanel::draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern,
                              int highlightStep) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(tr("Pattern editor"), nullptr, kFixedPanel | widgets::kHeaderlessPanel);

    // 這個 Pattern 正在播放 → 鎖住會改變音軌結構的操作
    const bool locked = highlightStep >= 0;
    if (statusPattern != &pattern) {   // 換了 Pattern，舊訊息不再相關
        statusText.clear();
        statusPattern = &pattern;
    }

    drawHeader(pattern, locked);
    drawTrackTable(pattern, highlightStep, locked);
    drawFooter(pattern, locked);

    // 對話框跟按鈕在同一個視窗裡開啟 / 繪製，ID 範圍才會一致
    if (requestDeletePopup) {
        ImGui::OpenPopup(tr(kDeletePopupId));
        requestDeletePopup = false;
    }
    drawDeletePopup(pattern, locked);
    applyPendingLoad(pattern, locked);
    if (requestPathPopup) {
        ImGui::OpenPopup(tr(kPathPopupId));
        requestPathPopup = false;
    }
    drawPathPopup(pattern, locked);

    ImGui::End();
    drawPianoRoll(pattern, highlightStep);   // 獨立的浮動視窗，畫在編輯區上面
    if (const int added = slicer.draw(pattern, locked); added > 0) {
        char text[256];
        std::snprintf(text, sizeof(text), tr("Added %d slices of \"%s\" as tracks."), added,
                      slicer.getSourceName().c_str());
        setStatus(text, false);
    }
}

// =============================================================================
// 標題列
// =============================================================================
// 組員 B（介面改版）：和其他面板一樣用自訂的標題列——左邊「Pattern 編輯 · 名稱」，
// 右邊是操作說明；播放中改成橘色的鎖定提示。內容和原本一樣，只是從兩行收進標題列
void PatternEditorPanel::drawHeader(const Pattern& pattern, bool locked) {
    char title[160];
    std::snprintf(title, sizeof(title), "%s  \xC2\xB7  %s", tr("Pattern editor"), pattern.getName().c_str());
    char note[256];
    if (locked) {
        std::snprintf(note, sizeof(note), "%s",
                      tr("Playing: adding, deleting, moving and loading tracks is locked. Steps and volume stay live."));
    } else {
        std::snprintf(note, sizeof(note), tr("  %d tracks  -  left-click a square: on / off,  right-click: velocity"),
                      pattern.getTrackCount());
    }
    widgets::panelHeader(title, theme::kAccent, note, locked ? theme::kAccent : ImVec4(0.f, 0.f, 0.f, 0.f));
}

// =============================================================================
// 音軌表格
// =============================================================================
void PatternEditorPanel::drawTrackTable(Pattern& pattern, int highlightStep, bool locked) {
    if (pattern.getTrackCount() == 0) {
        ImGui::TextColored(theme::kMutedText, "%s", tr("This pattern has no tracks yet. Add one below."));
        return;
    }

    const ImGuiTableFlags flags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY;
    const float footer = ImGui::GetFrameHeightWithSpacing() * 2.f + ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 tableSize(0.f, std::max(ImGui::GetContentRegionAvail().y - footer, 120.f));

    const int columns = 4;
    if (!ImGui::BeginTable("tracks", columns, flags, tableSize)) {
        return;
    }
    ImGui::TableSetupScrollFreeze(1, 1);   // 捲動時第一欄（名稱）和標題列固定不動
    ImGui::TableSetupColumn(tr("Track"), ImGuiTableColumnFlags_WidthFixed, kNameColWidth);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, kKnobsColWidth);
    ImGui::TableSetupColumn(tr("Steps"), ImGuiTableColumnFlags_WidthFixed, stepsColumnWidth());
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, kMoreColWidth);
    drawStepNumberRow();

    for (int i = 0; i < pattern.getTrackCount(); ++i) {
        drawTrackRow(pattern, i, highlightStep, locked);
    }
    ImGui::EndTable();

    // 上移 / 下移在整張表畫完後才執行
    if (pendingMoveFrom >= 0) {
        if (!locked) {
            pattern.moveTrack(pendingMoveFrom, pendingMoveTo);
            if (pianoRollPattern == &pattern) {   // piano roll 跟著同一條音軌走
                if (pianoRollTrack == pendingMoveFrom) {
                    pianoRollTrack = pendingMoveTo;
                } else if (pianoRollTrack == pendingMoveTo) {
                    pianoRollTrack = pendingMoveFrom;
                }
            }
        }
        pendingMoveFrom = pendingMoveTo = -1;
    }
}

// 標題列（組員 B 改外觀）：旋鈕欄印上 VOL / PITCH / DECAY / PAN，
// 格子欄是 1~16 的編號，下面一條 808 的四色色帶（紅、橘、黃、米白）標出四拍
void PatternEditorPanel::drawStepNumberRow() {
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers, ImGui::GetTextLineHeight() + 10.f);
    ImDrawList* draw  = ImGui::GetWindowDrawList();
    ImFont*     small = theme::smallFont();

    ImGui::TableSetColumnIndex(0);
    ImGui::TextColored(theme::kMutedText, "%s", tr("Track"));

    ImGui::TableSetColumnIndex(1);
    {
        static const char* const kLabels[kKnobCount] = {"VOL", "TUNE", "DECAY", "PAN", "FILTER"};
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        for (int i = 0; i < kKnobCount; ++i) {
            const float w = small->CalcTextSizeA(small->FontSize, FLT_MAX, 0.f, kLabels[i]).x;
            draw->AddText(small, small->FontSize,
                          ImVec2(origin.x + kKnobSlot * static_cast<float>(i) + (kKnobSlot - w) * 0.5f, origin.y + 3.f),
                          theme::u32(theme::kMutedText), kLabels[i]);
        }
        ImGui::Dummy(ImVec2(kKnobsColWidth, ImGui::GetTextLineHeight()));
    }

    ImGui::TableSetColumnIndex(2);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    for (int step = 0; step < Pattern::kStepCount; ++step) {
        char label[4];
        std::snprintf(label, sizeof(label), "%d", step + 1);
        const float  textWidth = ImGui::CalcTextSize(label).x;
        const float  x         = origin.x + stepOffset(step);
        const bool   downbeat  = step % 4 == 0;
        draw->AddText(ImVec2(x + (theme::kStepButtonSize - textWidth) * 0.5f, origin.y),
                      theme::u32(downbeat ? theme::kText : theme::kMutedText), label);
        // 808 色帶：每格下面一小段，一組 4 格同一個顏色
        const float y = origin.y + ImGui::GetTextLineHeight() + 3.f;
        draw->AddRectFilled(ImVec2(x, y), ImVec2(x + theme::kStepButtonSize, y + 3.f),
                            theme::u32(theme::beatGroupColor(step / 4)), 1.5f);
    }
    ImGui::Dummy(ImVec2(stepsColumnWidth(), ImGui::GetTextLineHeight() + 6.f));
}

void PatternEditorPanel::drawTrackRow(Pattern& pattern, int index, int highlightStep, bool locked) {
    InstrumentTrack& track = pattern.getTrack(index);
    const ImVec4     color = theme::trackColor(index);   // 組員 B（介面改版）：每條音軌一個顏色，打擊墊也用同一個
    ImGui::PushID(index);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, kRowHeight);
    auto centerIn = [](float height) {   // 讓這一格的元件在列高裡垂直置中
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.f, (kRowHeight - height) * 0.5f));
    };

    // ---- 名稱：色條、試聽、名稱（直接在格子裡改）、M / S ----------------------------
    ImGui::TableSetColumnIndex(0);
    {
        const ImVec2 cell = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(cell.x - 4.f, cell.y + 3.f),
                                                  ImVec2(cell.x - 1.f, cell.y + kRowHeight - 3.f),
                                                  theme::u32(color), 1.5f);
        const float frame = ImGui::GetFrameHeight();
        centerIn(frame);
        ImGui::BeginDisabled(!track.hasSample());   // 試聽不改資料，播放中也可以按
        if (widgets::iconButton("##preview", widgets::Icon::Speaker, frame, color)) {
            track.preview();
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", tr("Preview"));
        }
        ImGui::SameLine(0.f, 6.f);

        char nameBuffer[64];
        std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", track.getTrackName().c_str());
        // 名稱右邊留兩個小按鈕的位置給 Mute / Solo
        const float buttons = 2.f * (frame + 4.f);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - buttons);
        if (ImGui::InputText("##name", nameBuffer, sizeof(nameBuffer))) {
            track.setTrackName(nameBuffer);
        }
        // 右鍵音軌名稱：Euclidean 節奏產生器（組員 B 加的，只給鼓音軌）
        if (!track.isMelody()) {
            ImGui::SetItemTooltip("%s", tr("Right-click: Euclidean rhythm"));
            if (ImGui::BeginPopupContextItem("euclid")) {
                drawEuclidPopup(track);
                ImGui::EndPopup();
            }
        }
        // Mute / Solo（組員 B 加的）：播放中也可以按，現場一軌一軌疊上去
        ImGui::SameLine(0.f, 4.f);
        drawMuteSolo(track);
    }

    // ---- 旋鈕：VOL / TUNE / DECAY / PAN（組員 B：音量滑桿改成旋鈕，再加上音色調整） --------------
    // 上下拖曳，按住 Shift 微調，雙擊回到預設值；播放中也可以轉，聲音馬上改變
    ImGui::TableSetColumnIndex(1);
    {
        centerIn(theme::kKnobRadius * 2.f + 8.f);
        const float left = ImGui::GetCursorPosX();
        const float knob = theme::kKnobRadius * 2.f + 8.f;
        auto        slot = [&](int i) {
            if (i > 0) {
                ImGui::SameLine(0.f, 0.f);
            }
            ImGui::SetCursorPosX(left + kKnobSlot * static_cast<float>(i) + (kKnobSlot - knob) * 0.5f);
        };
        slot(0);
        float volume = track.getVolume();
        if (widgets::knob("##volume", &volume, InstrumentTrack::kMinVolume, InstrumentTrack::kMaxVolume,
                          InstrumentTrack::kDefaultVolume, tr("Vol %.0f"), color)) {
            track.setVolume(volume);
        }
        slot(1);
        int tune = track.getTune();
        if (widgets::knobInt("##tune", &tune, InstrumentTrack::kMinTune, InstrumentTrack::kMaxTune, 0,
                             tr("Tune %+d semitones"), color, 0.f, true)) {
            track.setTune(tune);
        }
        slot(2);
        int decay = track.getDecay();
        if (widgets::knobInt("##decay", &decay, InstrumentTrack::kMinDecay, InstrumentTrack::kMaxDecay,
                             InstrumentTrack::kMaxDecay, tr("Decay %d%% of the sound"), color)) {
            track.setDecay(decay);
        }
        slot(3);
        int pan = track.getPan();
        if (widgets::knobInt("##pan", &pan, InstrumentTrack::kMinPan, InstrumentTrack::kMaxPan, 0,
                             tr("Pan %d  (left -100 ... right +100)"), color, 0.f, true)) {
            track.setPan(pan);
        }
        // FILTER（組員 B 加的）：往左低通、往右高通，雙擊回到 0（關）
        slot(4);
        int filter = track.getFilter();
        if (widgets::knobInt("##filter", &filter, Filter::kMinAmount, Filter::kMaxAmount, 0,
                             tr("Filter %d  (left: low-pass, right: high-pass)"), color, 0.f, true)) {
            track.setFilter(filter);
        }
    }

    // ---- 16 格步進 -----------------------------------------------------------
    ImGui::TableSetColumnIndex(2);
    centerIn(theme::kStepButtonSize);
    if (track.isMelody()) {
        drawMelodyStrip(pattern, track, index, highlightStep);
    } else {
        drawStepCells(track, index, highlightStep);
    }

    // ---- ⋯ 選單：換音色、編輯音符、上移 / 下移、刪除（功能和原本的按鈕一樣） -----------------
    ImGui::TableSetColumnIndex(3);
    centerIn(ImGui::GetFrameHeight());
    if (widgets::iconButton("##more", widgets::Icon::More, ImGui::GetFrameHeight(), theme::kMutedText)) {
        ImGui::OpenPopup("trackMenu");
    }
    ImGui::SetItemTooltip("%s", tr("Sound, move, delete..."));
    if (ImGui::BeginPopup("trackMenu")) {
        // 最上面：目前的音色
        if (track.hasSample()) {
            ImGui::TextColored(theme::kMutedText, "%s  %.2f s", fileNameOf(track.getWavFilePath()).c_str(),
                               track.getSampleDuration());
            if (track.isMelody()) {
                ImGui::SameLine();
                ImGui::TextColored(theme::kMutedText, tr("Recorded pitch: %s"),
                                   InstrumentTrack::noteName(track.getRootNote()).c_str());
            }
        } else {
            ImGui::TextColored(theme::kMutedText, "%s", tr("(no sound)"));
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Load .wav..."), nullptr, false, !locked)) {
            requestWavFor(index);
        }
        if (track.isMelody() && ImGui::MenuItem(tr("Notes"))) {
            openPianoRoll(pattern, index);
        }
        // Choke group（組員 B 加的）：同一組的音軌互相切斷，例如 Closed Hat 切掉 Open Hat
        if (!track.isMelody() && ImGui::BeginMenu(tr("Choke group"))) {
            if (ImGui::MenuItem(tr("None"), nullptr, track.getChokeGroup() == 0)) {
                track.setChokeGroup(0);
            }
            for (int group = 1; group <= InstrumentTrack::kChokeGroups; ++group) {
                char label[32];
                std::snprintf(label, sizeof(label), tr("Group %d"), group);
                if (ImGui::MenuItem(label, nullptr, track.getChokeGroup() == group)) {
                    track.setChokeGroup(group);
                }
            }
            ImGui::Separator();
            ImGui::TextColored(theme::kMutedText, "%s", tr("Tracks in the same group cut each other off,\nlike a closed hi-hat cutting an open one."));
            ImGui::EndMenu();
        }
        // 編輯工具（組員 B 加的）：整條移一格、複製 / 貼上格子（像 TR-8S 的 SHIFT、COPY）
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Shift left"), "<")) {
            pattern.shiftTrack(index, -1);
        }
        if (ImGui::MenuItem(tr("Shift right"), ">")) {
            pattern.shiftTrack(index, 1);
        }
        if (ImGui::MenuItem(track.isMelody() ? tr("Copy notes") : tr("Copy steps"))) {
            clipboard = pattern.copySteps(index);
        }
        const bool canPaste = !clipboard.empty && clipboard.kind == track.getKind();
        if (ImGui::MenuItem(track.isMelody() ? tr("Paste notes") : tr("Paste steps"), nullptr, false, canPaste)) {
            pattern.pasteSteps(index, clipboard);
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Move up"), nullptr, false, !locked && index > 0)) {
            pendingMoveFrom = index;
            pendingMoveTo   = index - 1;
        }
        if (ImGui::MenuItem(tr("Move down"), nullptr, false, !locked && index < pattern.getTrackCount() - 1)) {
            pendingMoveFrom = index;
            pendingMoveTo   = index + 1;
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Delete"), nullptr, false, !locked)) {
            pendingDelete        = index;
            pendingDeletePattern = &pattern;
            requestDeletePopup   = true;
        }
        ImGui::EndPopup();
    }

    ImGui::PopID();
}

void PatternEditorPanel::drawStepCells(InstrumentTrack& track, int index, int highlightStep) {
    const float left     = ImGui::GetCursorPosX();
    const float top      = ImGui::GetCursorPosY();

    for (int step = 0; step < Pattern::kStepCount; ++step) {
        if (step > 0) {
            ImGui::SameLine();
        }
        ImGui::SetCursorPos(ImVec2(left + stepOffset(step), top));
        ImGui::PushID(step);

        Step&      cell = track.getStep(step);
        const bool on   = cell.getIsActive();
        // 組員 B（介面改版）：自己畫的格子——打開是音軌的顏色（力度越大越亮），
        // 關著帶一點 808 的分組顏色，機率格右上角小三角形，播放位置白框
        widgets::StepLook look;
        look.color     = theme::trackColor(index);
        look.on        = on;
        look.strength  = static_cast<float>(cell.getVelocity()) / static_cast<float>(Step::kMaxVelocity);
        look.beatGroup = step / 4;
        look.playhead  = step == highlightStep;
        look.chance    = cell.getProbability() < Step::kMaxProbability;
        look.ratchet   = cell.getRatchet();
        look.conditionA = cell.getConditionA();
        look.conditionB = cell.getConditionB();
        if (widgets::stepPad("##step", look, ImVec2(theme::kStepButtonSize, theme::kStepButtonSize))) {
            track.toggleStep(step);
        }

        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(tr("Step %d  %s  velocity %d  chance %d%%"), step + 1, on ? tr("on") : tr("off"),
                              cell.getVelocity(), cell.getProbability());
        }
        // 右鍵：調整這一步的力度
        if (ImGui::BeginPopupContextItem("velocity")) {
            ImGui::Text(tr("%s - step %d"), track.getTrackName().c_str(), step + 1);
            int velocity = cell.getVelocity();
            ImGui::SetNextItemWidth(180.f);
            if (ImGui::SliderInt(tr("Velocity"), &velocity, Step::kMinVelocity, Step::kMaxVelocity)) {
                cell.setVelocity(velocity);
                cell.setActive(true);   // 調了力度就代表要這一步發聲
            }
            // 機率（組員 B 加的）：每次播到這一格有幾 % 的機會發聲
            int chance = cell.getProbability();
            ImGui::SetNextItemWidth(180.f);
            if (ImGui::SliderInt(tr("Chance"), &chance, 0, Step::kMaxProbability, "%d%%")) {
                cell.setProbability(chance);
                cell.setActive(true);
            }
            // Ratchet（組員 B 加的）：這一格連打幾下
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(tr("Ratchet"));
            ImGui::SameLine();
            static const char* const kRatchetLabels[] = {"x1", "x2", "x3", "x4"};
            int ratchet = cell.getRatchet() - 1;
            if (widgets::segmented("ratchet", kRatchetLabels, Step::kMaxRatchet, &ratchet)) {
                cell.setRatchet(ratchet + 1);
                cell.setActive(true);
            }
            // 條件觸發（組員 B 加的，Elektron 的 trig condition）：A:B = 每 B 次只有第 A 次響
            static const int kConditions[][2] = {{1, 1}, {1, 2}, {2, 2}, {1, 3}, {2, 3}, {3, 3},
                                                 {1, 4}, {2, 4}, {3, 4}, {4, 4}};
            char current[16];
            std::snprintf(current, sizeof(current), "%d:%d", cell.getConditionA(), cell.getConditionB());
            ImGui::SetNextItemWidth(180.f);
            if (ImGui::BeginCombo(tr("Condition"), cell.getConditionB() == 1 ? tr("Always") : current)) {
                for (const auto& c : kConditions) {
                    char label[16];
                    std::snprintf(label, sizeof(label), "%d:%d", c[0], c[1]);
                    const bool selected = cell.getConditionA() == c[0] && cell.getConditionB() == c[1];
                    if (ImGui::Selectable(c[1] == 1 ? tr("Always") : label, selected)) {
                        cell.setCondition(c[0], c[1]);
                        cell.setActive(true);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Plays only on some loops of the pattern.\n1:2 = 1st, 3rd, 5th... time; 2:2 = every 2nd time;\n4:4 = the last of every 4 (good for fills)."));
            if (widgets::button(cell.getIsActive() ? tr("Turn off") : tr("Turn on"))) {
                cell.toggle();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
}

// =============================================================================
// 表格下方：新增音軌、清除步進、狀態訊息
// =============================================================================
void PatternEditorPanel::drawFooter(Pattern& pattern, bool locked) {
    ImGui::BeginDisabled(locked);
    ImGui::SetNextItemWidth(170.f);
    const bool enter = ImGui::InputTextWithHint("##newTrack", tr("New track name"), newTrackName.data(),
                                                newTrackName.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (widgets::button(widgets::withoutPlus(tr("+ Add track")), ImVec2(0.f, 0.f), widgets::ButtonKind::Normal,
                        widgets::Icon::Plus) || enter) {
        const InstrumentTrack& added = pattern.addTrack(newTrackName.data());   // 空白會自動叫 Track N
        setStatus(tr("Added \"") + added.getTrackName() + tr("\". Click Load to give it a sound."), false);
        newTrackName[0] = '\0';
    }
    ImGui::SameLine();
    if (widgets::button(widgets::withoutPlus(tr("+ Add track from .wav...")), ImVec2(0.f, 0.f),
                        widgets::ButtonKind::Normal, widgets::Icon::Wave)) {
        requestWavFor(kNewTrackTarget);
    }
    ImGui::SameLine();
    if (widgets::button(widgets::withoutPlus(tr("+ Add melody track")), ImVec2(0.f, 0.f), widgets::ButtonKind::Normal,
                        widgets::Icon::Note)) {
        ImGui::OpenPopup(kAddMelodyMenu);
    }
    ImGui::SameLine();
    if (widgets::button(widgets::withoutPlus(tr("+ Slice a sample...")), ImVec2(0.f, 0.f), widgets::ButtonKind::Normal,
                        widgets::Icon::Wave)) {
        requestWavFor(kSliceTarget);
    }
    ImGui::SetItemTooltip("%s", tr("Load a longer .wav (for example a drum loop), cut it into slices and turn each "
                                   "slice into a track"));
    ImGui::EndDisabled();
    drawAddMelodyMenu(pattern);

    ImGui::SameLine();
    ImGui::BeginDisabled(pattern.getTrackCount() == 0);
    if (widgets::button(tr("Clear all steps"), ImVec2(0.f, 0.f), widgets::ButtonKind::Danger, widgets::Icon::Trash)) {
        pattern.clearAllSteps();
        setStatus(tr("Cleared every step in \"") + pattern.getName() + tr("\"."), false);
    }
    ImGui::EndDisabled();

    if (!statusText.empty()) {
        ImGui::TextColored(statusIsError ? theme::kStopButton : theme::kMutedText, "%s", statusText.c_str());
    }
}

void PatternEditorPanel::setStatus(std::string text, bool isError) {
    statusText    = std::move(text);
    statusIsError = isError;
}

// 「切取樣」：選好的 .wav 交給 slicer 視窗
void PatternEditorPanel::openSlicer(const std::string& path) {
    if (!slicer.open(path)) {
        char text[512];
        std::snprintf(text, sizeof(text), tr("Could not load \"%s\" for slicing. Is it a valid .wav file?"),
                      fileNameOf(path).c_str());
        setStatus(text, true);
    }
}

// =============================================================================
// 刪除確認視窗（防呆）
// =============================================================================
void PatternEditorPanel::drawDeletePopup(Pattern& pattern, bool locked) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(tr(kDeletePopupId), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    const bool valid = pendingDeletePattern == &pattern && pendingDelete >= 0 &&
                       pendingDelete < pattern.getTrackCount();
    if (locked || !valid) {   // 開始播放了，或音軌已經不在：直接取消
        pendingDelete = -1;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }

    const std::string name = pattern.getTrack(pendingDelete).getTrackName();
    ImGui::Text(tr("Delete track \"%s\"?"), name.c_str());
    ImGui::TextColored(theme::kMutedText, "%s", tr("Its sound, volume and all 16 steps will be removed."));
    ImGui::Spacing();

    const bool confirmed = widgets::button(tr("Delete"), ImVec2(110.f, 0.f), widgets::ButtonKind::Danger, widgets::Icon::Trash);
    if (confirmed) {
        pattern.removeTrack(pendingDelete);
        if (pianoRollPattern == &pattern) {   // 刪掉的是 piano roll 正在編輯的音軌 → 關掉
            if (pianoRollTrack == pendingDelete) {
                pianoRollTrack = -1;
            } else if (pianoRollTrack > pendingDelete) {
                --pianoRollTrack;
            }
        }
        setStatus(tr("Deleted \"") + name + tr("\"."), false);
        pendingDelete = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (widgets::button(tr("Cancel"), ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        pendingDelete = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// =============================================================================
// 匯入 .wav
// =============================================================================
void PatternEditorPanel::requestWavFor(int target) {
    if (!platform::wavPickerAvailable()) {   // 非 Windows：改用輸入路徑的小視窗
        pathTarget       = target;
        pathBuffer[0]    = '\0';
        requestPathPopup = true;
        return;
    }
    // 叫出 Windows 檔案總管；這段期間畫面會暫停，選完才繼續
    if (auto path = platform::pickWavFile()) {
        // 先記下來，等整張表格畫完再載入（新增音軌會改變 vector，不能在走訪途中做）
        pendingLoadTarget = target;
        pendingLoadPath   = std::move(*path);
    }
}

void PatternEditorPanel::applyPendingLoad(Pattern& pattern, bool locked) {
    if (pendingLoadTarget == -1) {
        return;
    }
    const int         target = pendingLoadTarget;
    const std::string path   = std::move(pendingLoadPath);
    pendingLoadTarget = -1;
    pendingLoadPath.clear();
    if (locked) {
        return;
    }
    if (target == kNewTrackTarget) {
        addTrackFromFile(pattern, path, false);
    } else if (target == kNewMelodyTarget) {
        addTrackFromFile(pattern, path, true);
    } else if (target == kSliceTarget) {
        openSlicer(path);
    } else if (target >= 0 && target < pattern.getTrackCount()) {
        loadInto(pattern.getTrack(target), path);
    }
}

void PatternEditorPanel::loadInto(InstrumentTrack& track, const std::string& path) {
    if (track.loadWavFile(path)) {
        setStatus(tr("Loaded \"") + fileNameOf(path) + tr("\" into \"") + track.getTrackName() + tr("\"."), false);
        track.preview();   // 換好音色馬上聽一次
    } else {
        setStatus(tr("Could not load \"") + fileNameOf(path) + tr("\". Is it a valid .wav file?"), true);
    }
}

void PatternEditorPanel::addTrackFromFile(Pattern& pattern, const std::string& path, bool melody) {
    InstrumentTrack& track = pattern.addTrack(stemOf(path));
    if (track.loadWavFile(path)) {
        if (melody) {
            track.setKind(TrackKind::Melody);   // 取樣音高預設 C4，不對的話在 piano roll 改
            setStatus(tr("Added melody track \"") + track.getTrackName() +
                      tr("\". Its sample is treated as C4 - change \"Sample pitch\" in the piano roll if it is another note."),
                      false);
        } else {
            setStatus(tr("Added \"") + track.getTrackName() + tr("\" from \"") + fileNameOf(path) + tr("\"."), false);
        }
        track.preview();
    } else {
        pattern.removeTrack(pattern.getTrackCount() - 1);   // 載入失敗：把剛加的空音軌刪掉
        setStatus(tr("Could not load \"") + fileNameOf(path) + tr("\". Is it a valid .wav file?"), true);
    }
}

// 非 Windows 平台沒有檔案視窗：用這個小視窗輸入 .wav 的路徑
void PatternEditorPanel::drawPathPopup(Pattern& pattern, bool locked) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(tr(kPathPopupId), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const bool valid = pathTarget == kNewTrackTarget || pathTarget == kNewMelodyTarget || pathTarget == kSliceTarget ||
                       (pathTarget >= 0 && pathTarget < pattern.getTrackCount());
    if (locked || !valid) {
        pathTarget = -1;
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    ImGui::TextUnformatted(tr("Path to a .wav file:"));
    ImGui::SetNextItemWidth(420.f);
    const bool enter = ImGui::InputText("##path", pathBuffer.data(), pathBuffer.size(),
                                        ImGuiInputTextFlags_EnterReturnsTrue);
    if (widgets::button(tr("Load"), ImVec2(110.f, 0.f), widgets::ButtonKind::Primary) || enter) {
        const std::string path = pathBuffer.data();
        if (pathTarget == kNewTrackTarget) {
            addTrackFromFile(pattern, path, false);
        } else if (pathTarget == kSliceTarget) {
            openSlicer(path);
        } else if (pathTarget == kNewMelodyTarget) {
            addTrackFromFile(pattern, path, true);
        } else {
            loadInto(pattern.getTrack(pathTarget), path);
        }
        pathTarget    = -1;
        pathBuffer[0] = '\0';
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (widgets::button(tr("Cancel"), ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        pathTarget    = -1;
        pathBuffer[0] = '\0';
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// =============================================================================
// 旋律音軌
// =============================================================================

// Steps 欄：16 格的縮圖，音符畫成橫條，越高的音畫得越上面
void PatternEditorPanel::drawMelodyStrip(const Pattern& pattern, InstrumentTrack& track, int index,
                                         int highlightStep) {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float  height = theme::kStepButtonSize;
    const bool   clicked = ImGui::InvisibleButton("##notes", ImVec2(stepsColumnWidth(), height));
    const bool   hovered = ImGui::IsItemHovered();
    ImDrawList*  drawList = ImGui::GetWindowDrawList();

    for (int step = 0; step < Pattern::kStepCount; ++step) {
        const ImVec2 a(origin.x + stepOffset(step), origin.y);
        const ImVec2 b(a.x + theme::kStepButtonSize, a.y + height);
        // 組員 B（介面改版）：底色和鼓的格子一樣，帶一點 808 的分組顏色
        const ImVec4 cell = theme::mix(theme::kStepOff, theme::beatGroupColor(step / 4), 0.07f);
        drawList->AddRectFilled(a, b, theme::u32(hovered ? theme::lighten(cell, 0.06f) : cell), 4.f);
    }

    const float rowHeight = (height - 4.f) / static_cast<float>(InstrumentTrack::kNoteRows);
    for (const Note& note : track.getNotes()) {
        const float x0 = origin.x + stepOffset(note.step) + 1.f;
        const float x1 = origin.x + stepOffset(note.step + note.length - 1) + theme::kStepButtonSize - 1.f;
        const float y1 = origin.y + height - 2.f - static_cast<float>(note.row) * rowHeight;
        const float strength = static_cast<float>(note.velocity) / static_cast<float>(Step::kMaxVelocity);
        drawList->AddRectFilled(ImVec2(x0, y1 - std::max(rowHeight, 2.f)), ImVec2(x1, y1),
                                theme::u32(theme::mix(theme::kStepOff, theme::trackColor(index), 0.45f + 0.55f * strength)),
                                1.f);
    }

    if (highlightStep >= 0) {   // 播放頭
        const ImVec2 a(origin.x + stepOffset(highlightStep), origin.y);
        drawList->AddRect(a, ImVec2(a.x + theme::kStepButtonSize, a.y + height),
                          ImGui::GetColorU32(theme::kPlayhead), 4.f, 0, 2.f);
    }

    if (hovered) {
        ImGui::SetTooltip(tr("%d notes, %s - %s\nClick to edit in the piano roll"), static_cast<int>(track.getNotes().size()),
                          InstrumentTrack::noteName(track.getLowestNote()).c_str(),
                          InstrumentTrack::noteName(track.getLowestNote() + InstrumentTrack::kNoteRows - 1).c_str());
    }
    if (clicked) {
        openPianoRoll(pattern, index);
    }
}

// 組員 B：內建樂器改成讀 instruments.json，依分類放進子選單（Bass / Keys / Mallets / Synth / Lead）
void PatternEditorPanel::drawAddMelodyMenu(Pattern& pattern) {
    if (!ImGui::BeginPopup(kAddMelodyMenu)) {
        return;
    }
    ImGui::TextColored(theme::kMutedText, "%s", tr("Built-in sounds"));
    const std::string                             samples = platform::samplesDirectory();
    const std::vector<instruments::Instrument>& list    = instruments::builtIn(samples);
    for (int c = 0; c < instruments::kCategoryCount; ++c) {
        const auto category = static_cast<instruments::Category>(c);
        int        count    = 0;
        for (const instruments::Instrument& item : list) {
            count += item.category == category ? 1 : 0;
        }
        if (count == 0 || !ImGui::BeginMenu(tr(instruments::categoryName(category)))) {
            continue;
        }
        for (const instruments::Instrument& item : list) {
            if (item.category != category) {
                continue;
            }
            // 右邊淡淡地寫 piano roll 一開始的範圍，例如 "C2 - B3"
            const int         low   = (item.octave + 1) * 12;
            const std::string range = InstrumentTrack::noteName(low) + " - " +
                                      InstrumentTrack::noteName(low + InstrumentTrack::kNoteRows - 1);
            if (ImGui::MenuItem(item.name.c_str(), range.c_str())) {
                addMelodyPreset(pattern, item);
            }
            ImGui::SetItemTooltip("%s", item.description());
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::Selectable(tr("From a single-note .wav..."))) {
        requestWavFor(kNewMelodyTarget);
    }
    if (ImGui::Selectable(tr("Empty (load a sound later)"))) {
        InstrumentTrack& track = pattern.addTrack("Melody");
        track.setKind(TrackKind::Melody);
        setStatus(tr("Added an empty melody track. Click Load to give it a sound."), false);
    }
    ImGui::EndPopup();
}

// 內建音色：名稱、root、八度都由 instruments.json 決定（組員 B 的 instruments::addTo）
void PatternEditorPanel::addMelodyPreset(Pattern& pattern, const instruments::Instrument& item) {
    InstrumentTrack& track = pattern.getTrack(instruments::addTo(pattern, item, platform::samplesDirectory()));
    if (track.hasSample()) {
        setStatus(std::string(tr("Added \"")) + item.name + tr("\". Click Notes to open the piano roll."), false);
        track.preview();
    } else {
        setStatus(std::string(tr("Added \"")) + item.name + tr("\", but the built-in sound ") + item.relativePath +
                      tr(" was not found."),
                  true);
    }
}

// =============================================================================
// Piano roll 視窗
// =============================================================================
void PatternEditorPanel::openPianoRoll(const Pattern& pattern, int index) {
    pianoRollPattern = &pattern;
    pianoRollTrack   = index;
    pianoRollAppear  = true;
    dragNote         = -1;
}

void PatternEditorPanel::drawPianoRoll(Pattern& pattern, int highlightStep) {
    if (pianoRollTrack < 0) {
        return;
    }
    // 換了 Pattern、音軌不見了或不是旋律音軌 → 關掉
    if (pianoRollPattern != &pattern || pianoRollTrack >= pattern.getTrackCount() ||
        !pattern.getTrack(pianoRollTrack).isMelody()) {
        pianoRollTrack = -1;
        dragNote       = -1;
        return;
    }
    InstrumentTrack& track = pattern.getTrack(pianoRollTrack);

    if (pianoRollAppear) {   // 剛打開：放在畫面中間並取得焦點
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowFocus();
        pianoRollAppear = false;
    }

    // "###pianoRoll"：標題會跟著音軌名稱變，但視窗 ID 固定
    char title[128];
    std::snprintf(title, sizeof(title), tr("Piano roll - %s###pianoRoll"), track.getTrackName().c_str());
    bool open = true;
    if (ImGui::Begin(title, &open,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        // ---- 上方設定 ----------------------------------------------------------
        int octave = track.getOctave();
        char rangeLabel[32];
        std::snprintf(rangeLabel, sizeof(rangeLabel), "%s - %s", InstrumentTrack::noteName(track.getLowestNote()).c_str(),
                      InstrumentTrack::noteName(track.getLowestNote() + InstrumentTrack::kNoteRows - 1).c_str());
        ImGui::SetNextItemWidth(130.f);
        if (ImGui::SliderInt(tr("Range"), &octave, InstrumentTrack::kMinOctave, InstrumentTrack::kMaxOctave, rangeLabel)) {
            track.setOctave(octave);   // 整條音軌一起移調，音符位置不變
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", tr("Moves the whole two-octave range (and every note) up or down"));
        }
        ImGui::SameLine();
        int root = track.getRootNote();
        ImGui::SetNextItemWidth(110.f);
        if (ImGui::SliderInt(tr("Sample pitch"), &root, 24, 96, InstrumentTrack::noteName(root).c_str())) {
            track.setRootNote(root);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", tr("Which note the loaded .wav plays by itself.\nBuilt-in: Bass = C3, Guitar = C4"));
        }
        ImGui::SameLine();
        // Release：音符結束後還響多久（組員 B 的 release，內建樂器的預設值來自 instruments.json）。
        // 對數刻度：0.02~0.5 秒這段最常用，佔滑桿大半；拉到最左 = 音符結束就停
        float release = static_cast<float>(track.getRelease());
        const bool atMin = release <= static_cast<float>(InstrumentTrack::kMinRelease) + 1e-4f;
        ImGui::SetNextItemWidth(120.f);
        if (ImGui::SliderFloat(tr("Release"), &release, static_cast<float>(InstrumentTrack::kMinRelease),
                               static_cast<float>(InstrumentTrack::kMaxRelease), atMin ? tr("Stop at note end") : "%.2f s",
                               ImGuiSliderFlags_Logarithmic)) {
            track.setRelease(release);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", tr("How long a note keeps sounding after it ends.\n"
                                       "All the way left: the note stops when it ends.\nCtrl+click to type a value."));
        }
        ImGui::SameLine();
        if (widgets::button(tr("Clear notes"), ImVec2(0.f, 0.f), widgets::ButtonKind::Danger, widgets::Icon::Trash)) {
            track.clearNotes();
            dragNote = -1;
        }
        ImGui::TextColored(theme::kMutedText, "%s",
                           tr("Left-click: add a note, drag right: longer, right-click: delete, click a key: listen"));
        if (!track.hasSample()) {
            ImGui::TextColored(theme::kStopButton, "%s", tr("This track has no sound yet - click Load in the editor."));
        }

        drawPianoRollGrid(track, highlightStep);
    }
    ImGui::End();

    if (!open) {
        pianoRollTrack = -1;
        dragNote       = -1;
    }
}

void PatternEditorPanel::drawPianoRollGrid(InstrumentTrack& track, int highlightStep) {
    constexpr int rows   = InstrumentTrack::kNoteRows;
    const float   width  = rollX(Pattern::kStepCount);
    const float   height = static_cast<float>(rows) * kRollRowHeight;
    const ImVec2  origin = ImGui::GetCursorScreenPos();

    // 整個 piano roll 是一個隱形按鈕：滑鼠事件由我們自己算格子
    ImGui::InvisibleButton("##roll", ImVec2(width, height),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool   hovered = ImGui::IsItemHovered();
    const ImVec2 mouse   = ImGui::GetIO().MousePos;

    // 滑鼠位置 → 第幾格（-1 = 在琴鍵上）、第幾列（0 = 最下面）
    auto stepAt = [&](float x) {
        for (int step = Pattern::kStepCount - 1; step >= 0; --step) {
            if (x >= origin.x + rollX(step)) {
                return step;
            }
        }
        return -1;
    };
    auto rowAt = [&](float y) {
        return std::clamp(rows - 1 - static_cast<int>((y - origin.y) / kRollRowHeight), 0, rows - 1);
    };
    auto rowTop = [&](int row) { return origin.y + static_cast<float>(rows - 1 - row) * kRollRowHeight; };

    // ---- 滑鼠操作 ------------------------------------------------------------
    if (dragNote >= static_cast<int>(track.getNotes().size())) {
        dragNote = -1;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        const int step = stepAt(mouse.x);
        const int row  = rowAt(mouse.y);
        if (step < 0) {
            track.previewNote(row);                   // 點琴鍵：試聽
        } else {
            int index = track.findNoteAt(step, row);
            if (index < 0) {
                index = track.addNote(step, row, 1);  // 空格：放一個 1 格的音符
                track.previewNote(row);
            }
            dragNote = index;                         // 按住往右拖可以拉長
        }
    }
    if (dragNote >= 0) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const Note& note = track.getNotes()[dragNote];
            const int   step = std::max(stepAt(mouse.x), note.step);
            track.setNoteLength(dragNote, step - note.step + 1);
        } else {
            dragNote = -1;
        }
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        const int step = stepAt(mouse.x);
        if (step >= 0) {
            track.removeNoteAt(step, rowAt(mouse.y));
            dragNote = -1;
        }
    }

    // ---- 畫面 ----------------------------------------------------------------
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImU32 whiteRow = ImGui::GetColorU32(theme::kStepOff);
    const ImU32 blackRow = ImGui::GetColorU32(ImVec4(0.11f, 0.11f, 0.13f, 1.f));
    const ImU32 beatLine = ImGui::GetColorU32(ImVec4(0.45f, 0.45f, 0.5f, 1.f));
    const ImU32 stepLine = ImGui::GetColorU32(ImVec4(0.2f, 0.2f, 0.23f, 1.f));

    for (int row = 0; row < rows; ++row) {
        const int   midi  = track.rowToMidi(row);
        const bool  black = isBlackKey(midi);
        const float y0    = rowTop(row);
        // 琴鍵
        const bool keyHovered = hovered && stepAt(mouse.x) < 0 && rowAt(mouse.y) == row;
        const ImVec4 keyColor = black ? ImVec4(0.12f, 0.12f, 0.14f, 1.f) : ImVec4(0.86f, 0.86f, 0.88f, 1.f);
        drawList->AddRectFilled(ImVec2(origin.x, y0), ImVec2(origin.x + kKeyWidth - 3.f, y0 + kRollRowHeight - 1.f),
                                ImGui::GetColorU32(keyHovered ? theme::kAccent : keyColor), 2.f);
        if (midi % 12 == 0) {   // C 標出名字
            drawList->AddText(ImVec2(origin.x + 6.f, y0 + 2.f), ImGui::GetColorU32(ImVec4(0.1f, 0.1f, 0.12f, 1.f)),
                              InstrumentTrack::noteName(midi).c_str());
        }
        // 這一列的底色：黑鍵的列比較暗
        drawList->AddRectFilled(ImVec2(origin.x + kKeyWidth, y0), ImVec2(origin.x + width, y0 + kRollRowHeight - 1.f),
                                black ? blackRow : whiteRow);
    }

    if (highlightStep >= 0) {   // 播放頭
        drawList->AddRectFilled(ImVec2(origin.x + rollX(highlightStep), origin.y),
                                ImVec2(origin.x + rollX(highlightStep) + kCellWidth, origin.y + height),
                                ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.12f)));
    }
    for (int step = 0; step <= Pattern::kStepCount; ++step) {   // 直線：每一拍比較亮
        const float x = origin.x + rollX(step) - (step % 4 == 0 && step > 0 ? kRollBeatGap * 0.5f : 0.f);
        drawList->AddLine(ImVec2(x, origin.y), ImVec2(x, origin.y + height), step % 4 == 0 ? beatLine : stepLine);
    }
    for (int row = 0; row < rows; row += 12) {   // 每個八度的分隔線
        const float y = rowTop(row) + kRollRowHeight - 1.f;
        drawList->AddLine(ImVec2(origin.x + kKeyWidth, y), ImVec2(origin.x + width, y), beatLine);
    }

    for (const Note& note : track.getNotes()) {   // 音符
        const float  y0 = rowTop(note.row);
        const ImVec2 a(origin.x + rollX(note.step) + 1.f, y0 + 1.f);
        const ImVec2 b(origin.x + rollX(note.step + note.length - 1) + kCellWidth - 1.f, y0 + kRollRowHeight - 2.f);
        const float  strength = static_cast<float>(note.velocity) / static_cast<float>(Step::kMaxVelocity);
        drawList->AddRectFilled(a, b, ImGui::GetColorU32(lerp(theme::kStepOffBeat, theme::kAccent, 0.45f + 0.55f * strength)), 3.f);
        drawList->AddRect(a, b, ImGui::GetColorU32(theme::kAccentHover), 3.f);
        if (b.x - a.x > 30.f) {
            drawList->AddText(ImVec2(a.x + 4.f, a.y + 1.f), ImGui::GetColorU32(ImVec4(0.1f, 0.08f, 0.05f, 1.f)),
                              InstrumentTrack::noteName(track.rowToMidi(note.row)).c_str());
        }
    }

    // 滑鼠所在的格子
    if (hovered && dragNote < 0) {
        const int step = stepAt(mouse.x);
        const int row  = rowAt(mouse.y);
        if (step >= 0) {
            const float y0 = rowTop(row);
            drawList->AddRect(ImVec2(origin.x + rollX(step), y0), ImVec2(origin.x + rollX(step) + kCellWidth, y0 + kRollRowHeight - 1.f),
                              ImGui::GetColorU32(theme::kPlayhead), 2.f);
            ImGui::SetTooltip(tr("%s  -  step %d"), InstrumentTrack::noteName(track.rowToMidi(row)).c_str(), step + 1);
        } else {
            ImGui::SetTooltip(tr("%s  -  click to listen"), InstrumentTrack::noteName(track.rowToMidi(row)).c_str());
        }
    }
}

// ---- Euclidean 節奏產生器（組員 B 加的）-----------------------------------------
// 拉滑桿就直接改格子，邊播邊聽；不滿意按 Ctrl+Z 就回到原本的樣子

void PatternEditorPanel::drawEuclidPopup(InstrumentTrack& track) {
    static int rotation = 0;
    if (ImGui::IsWindowAppearing()) {
        rotation = 0;   // 每次打開都從「第 1 格開始」算
    }
    ImGui::Text(tr("Euclidean rhythm - %s"), track.getTrackName().c_str());
    ImGui::TextDisabled("%s", tr("Spread the hits as evenly as possible over 16 steps"));
    int hits = track.getActiveStepCount();
    ImGui::SetNextItemWidth(200.f);
    const bool hitsChanged = ImGui::SliderInt(tr("Hits"), &hits, 0, euclid::kSteps);
    ImGui::SetNextItemWidth(200.f);
    const bool rotationChanged = ImGui::SliderInt(tr("Rotate"), &rotation, 0, euclid::kSteps - 1);
    if (hitsChanged || rotationChanged) {
        euclid::apply(track, hits, rotation);
    }
    // 幾個常見的世界節奏，一按就套用
    struct Preset { const char* label; int hits; };
    static constexpr Preset kPresets[] = {{"4", 4}, {"3", 3}, {"5", 5}, {"7", 7}, {"9", 9}};
    for (const Preset& p : kPresets) {
        if (&p != kPresets) {
            ImGui::SameLine();
        }
        if (widgets::button(p.label, ImVec2(30.f, 0.f))) {
            euclid::apply(track, p.hits, rotation);
        }
    }
}

// ---- Mute / Solo（組員 B 加的）--------------------------------------------------

void PatternEditorPanel::drawMuteSolo(InstrumentTrack& track) {
    const ImVec2 square(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    if (widgets::toggleButton("M", track.isMuted(), theme::kMuteOn, square)) {
        track.setMuted(!track.isMuted());
    }
    ImGui::SetItemTooltip("%s", tr("Mute: silence this track"));
    ImGui::SameLine(0.f, 4.f);
    if (widgets::toggleButton("S", track.isSoloed(), theme::kPlayButton, square)) {
        track.setSoloed(!track.isSoloed());
    }
    ImGui::SetItemTooltip("%s", tr("Solo: hear only the soloed tracks"));
}
