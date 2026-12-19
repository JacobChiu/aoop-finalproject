#include "gui/PatternEditorPanel.h"

#include "core/Euclidean.h"
#include "core/Lang.h"

#include "gui/Theme.h"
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
constexpr float kNameColWidth   = 150.f;   // 組員 B：110 → 150，放得下名稱 + M / S 按鈕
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
constexpr float kRowHeight  = 20.f;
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
    ImGui::Begin(tr("Pattern editor"), nullptr, kFixedPanel);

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
}

// =============================================================================
// 標題列
// =============================================================================
void PatternEditorPanel::drawHeader(const Pattern& pattern, bool locked) {
    ImGui::TextUnformatted(pattern.getName().c_str());
    ImGui::SameLine();
    ImGui::TextColored(theme::kMutedText, tr("  %d tracks  -  left-click a square: on / off,  right-click: velocity"),
                       pattern.getTrackCount());
    if (locked) {
        ImGui::TextColored(theme::kAccent, "%s",
                           tr("Playing: adding, deleting, moving and loading tracks is locked. Steps and volume stay live."));
    }
    ImGui::Spacing();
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
                                  ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollX |
                                  ImGuiTableFlags_ScrollY;
    const float footer = ImGui::GetFrameHeightWithSpacing() * 2.f + ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 tableSize(0.f, std::max(ImGui::GetContentRegionAvail().y - footer, 120.f));

    const int columns = 5;
    if (!ImGui::BeginTable("tracks", columns, flags, tableSize)) {
        return;
    }
    ImGui::TableSetupScrollFreeze(1, 1);   // 捲動時第一欄（名稱）和標題列固定不動
    ImGui::TableSetupColumn(tr("Track"), ImGuiTableColumnFlags_WidthFixed, kNameColWidth);
    ImGui::TableSetupColumn(tr("Sound"), ImGuiTableColumnFlags_WidthFixed, kSoundColWidth);
    ImGui::TableSetupColumn(tr("Volume"), ImGuiTableColumnFlags_WidthFixed, kVolumeColWidth);
    ImGui::TableSetupColumn(tr("Steps"), ImGuiTableColumnFlags_WidthFixed, stepsColumnWidth());
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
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

void PatternEditorPanel::drawTrackRow(Pattern& pattern, int index, int highlightStep, bool locked) {
    InstrumentTrack& track = pattern.getTrack(index);
    ImGui::PushID(index);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, theme::kStepButtonSize + 4.f);

    // ---- 名稱：直接在格子裡改 ------------------------------------------------
    ImGui::TableSetColumnIndex(0);
    {
        char nameBuffer[64];
        std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", track.getTrackName().c_str());
        // 名稱右邊留兩個小按鈕的位置給 Mute / Solo
        const float buttons = 2.f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x);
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
        ImGui::SameLine();
        drawMuteSolo(track);
    }

    // ---- 音色 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(1);
    ImGui::BeginDisabled(locked);
    if (ImGui::Button(tr("Load"))) {
        requestWavFor(index);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", tr("Choose a .wav file for this track"));
    }
    ImGui::SameLine();
    if (track.hasSample()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(fileNameOf(track.getWavFilePath()).c_str());
        if (ImGui::IsItemHovered()) {
            if (track.isMelody()) {
                ImGui::SetTooltip(tr("%s\n%.2f s\nRecorded pitch: %s"), track.getWavFilePath().c_str(),
                                  track.getSampleDuration(), InstrumentTrack::noteName(track.getRootNote()).c_str());
            } else {
                ImGui::SetTooltip("%s\n%.2f s", track.getWavFilePath().c_str(), track.getSampleDuration());
            }
        }
        if (track.isMelody()) {   // 旋律音軌：順便顯示取樣是什麼音
            ImGui::SameLine(0.f, 4.f);
            ImGui::TextColored(theme::kMutedText, "%s", InstrumentTrack::noteName(track.getRootNote()).c_str());
        }
    } else {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(theme::kMutedText, "%s", tr("(no sound)"));
    }

    // ---- 音量 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(2);
    {
        float volume = track.getVolume();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::SliderFloat("##volume", &volume, InstrumentTrack::kMinVolume,
                               InstrumentTrack::kMaxVolume, tr("Vol %.0f"))) {
            track.setVolume(volume);
        }
    }

    // ---- 16 格步進 -----------------------------------------------------------
    ImGui::TableSetColumnIndex(3);
    if (track.isMelody()) {
        drawMelodyStrip(pattern, track, index, highlightStep);
    } else {
        drawStepCells(track, highlightStep);
    }

    // ---- 操作 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(4);
    if (track.isMelody()) {
        if (ImGui::Button(tr("Notes"))) {
            openPianoRoll(pattern, index);
        }
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(!track.hasSample());   // 試聽不改資料，播放中也可以按
    if (ImGui::Button(tr("Preview"))) {
        track.preview();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(locked);
    ImGui::BeginDisabled(index == 0);
    if (ImGui::ArrowButton("##up", ImGuiDir_Up)) {
        pendingMoveFrom = index;
        pendingMoveTo   = index - 1;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(index == pattern.getTrackCount() - 1);
    if (ImGui::ArrowButton("##down", ImGuiDir_Down)) {
        pendingMoveFrom = index;
        pendingMoveTo   = index + 1;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Delete"))) {
        pendingDelete        = index;
        pendingDeletePattern = &pattern;
        requestDeletePopup   = true;
    }
    ImGui::EndDisabled();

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

        if (on && cell.getProbability() < Step::kMaxProbability) {
            // 機率格（組員 B 加的）：右上角小三角形，表示「不一定每次都響」
            const ImVec2 max = ImGui::GetItemRectMax();
            const ImVec2 min = ImGui::GetItemRectMin();
            const float  t   = 9.f;
            drawList->AddTriangleFilled(ImVec2(max.x - t, min.y), ImVec2(max.x, min.y), ImVec2(max.x, min.y + t),
                                        ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.85f)));
        }

        if (step == highlightStep) {   // 正在播放的位置：白色外框
            drawList->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                              ImGui::GetColorU32(theme::kPlayhead), 4.f, 0, 2.f);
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
            if (ImGui::Button(cell.getIsActive() ? tr("Turn off") : tr("Turn on"))) {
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
    if (ImGui::Button(tr("+ Add track")) || enter) {
        const InstrumentTrack& added = pattern.addTrack(newTrackName.data());   // 空白會自動叫 Track N
        setStatus(tr("Added \"") + added.getTrackName() + tr("\". Click Load to give it a sound."), false);
        newTrackName[0] = '\0';
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("+ Add track from .wav..."))) {
        requestWavFor(kNewTrackTarget);
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("+ Add melody track"))) {
        ImGui::OpenPopup(kAddMelodyMenu);
    }
    ImGui::EndDisabled();
    drawAddMelodyMenu(pattern);

    ImGui::SameLine();
    ImGui::BeginDisabled(pattern.getTrackCount() == 0);
    if (ImGui::Button(tr("Clear all steps"))) {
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

    theme::pushButtonColors(theme::kStopButton);
    const bool confirmed = ImGui::Button(tr("Delete"), ImVec2(110.f, 0.f));
    ImGui::PopStyleColor(3);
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
    if (ImGui::Button(tr("Cancel"), ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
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
    const bool valid = pathTarget == kNewTrackTarget || pathTarget == kNewMelodyTarget ||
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
    if (ImGui::Button(tr("Load"), ImVec2(110.f, 0.f)) || enter) {
        const std::string path = pathBuffer.data();
        if (pathTarget == kNewTrackTarget) {
            addTrackFromFile(pattern, path, false);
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
    if (ImGui::Button(tr("Cancel"), ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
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
        const ImVec4 cell = (step % 4 == 0) ? theme::kStepOffBeat : theme::kStepOff;
        drawList->AddRectFilled(a, b, ImGui::GetColorU32(hovered ? theme::kStepHover : cell), 4.f);
    }

    const float rowHeight = (height - 4.f) / static_cast<float>(InstrumentTrack::kNoteRows);
    for (const Note& note : track.getNotes()) {
        const float x0 = origin.x + stepOffset(note.step) + 1.f;
        const float x1 = origin.x + stepOffset(note.step + note.length - 1) + theme::kStepButtonSize - 1.f;
        const float y1 = origin.y + height - 2.f - static_cast<float>(note.row) * rowHeight;
        const float strength = static_cast<float>(note.velocity) / static_cast<float>(Step::kMaxVelocity);
        drawList->AddRectFilled(ImVec2(x0, y1 - std::max(rowHeight, 2.f)), ImVec2(x1, y1),
                                ImGui::GetColorU32(lerp(theme::kStepOffBeat, theme::kAccent, 0.45f + 0.55f * strength)),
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

void PatternEditorPanel::drawAddMelodyMenu(Pattern& pattern) {
    if (!ImGui::BeginPopup(kAddMelodyMenu)) {
        return;
    }
    ImGui::TextColored(theme::kMutedText, "%s", tr("Built-in sounds"));
    if (ImGui::Selectable(tr("Bass     (C2 - B3)"))) {
        addMelodyPreset(pattern, "Bass", "bass.wav", 48, 2);
    }
    if (ImGui::Selectable(tr("Guitar   (C3 - B4)"))) {
        addMelodyPreset(pattern, "Guitar", "guitar.wav", 60, 3);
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

// 內建音色：rootNote = 取樣錄的是哪個音；octave = piano roll 從哪個 C 開始
void PatternEditorPanel::addMelodyPreset(Pattern& pattern, const char* name, const char* file, int rootNote,
                                         int octave) {
    InstrumentTrack& track = pattern.addTrack(name);
    track.setKind(TrackKind::Melody);
    track.setRootNote(rootNote);
    track.setOctave(octave);
    // 跟組員 B 的 Pattern::makeDefault 一樣用「資料夾 + "/" + 檔名」，存檔時才認得是內建音色
    const std::string path = platform::samplesDirectory() + "/" + file;
    if (track.loadWavFile(path)) {
        setStatus(std::string(tr("Added \"")) + name + tr("\". Click Notes to open the piano roll."), false);
        track.preview();
    } else {
        setStatus(std::string(tr("Added \"")) + name + tr("\", but the built-in sound ") + file + tr(" was not found."), true);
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
        if (ImGui::Button(tr("Clear notes"))) {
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
    const float   height = static_cast<float>(rows) * kRowHeight;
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
        return std::clamp(rows - 1 - static_cast<int>((y - origin.y) / kRowHeight), 0, rows - 1);
    };
    auto rowTop = [&](int row) { return origin.y + static_cast<float>(rows - 1 - row) * kRowHeight; };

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
        drawList->AddRectFilled(ImVec2(origin.x, y0), ImVec2(origin.x + kKeyWidth - 3.f, y0 + kRowHeight - 1.f),
                                ImGui::GetColorU32(keyHovered ? theme::kAccent : keyColor), 2.f);
        if (midi % 12 == 0) {   // C 標出名字
            drawList->AddText(ImVec2(origin.x + 6.f, y0 + 2.f), ImGui::GetColorU32(ImVec4(0.1f, 0.1f, 0.12f, 1.f)),
                              InstrumentTrack::noteName(midi).c_str());
        }
        // 這一列的底色：黑鍵的列比較暗
        drawList->AddRectFilled(ImVec2(origin.x + kKeyWidth, y0), ImVec2(origin.x + width, y0 + kRowHeight - 1.f),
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
        const float y = rowTop(row) + kRowHeight - 1.f;
        drawList->AddLine(ImVec2(origin.x + kKeyWidth, y), ImVec2(origin.x + width, y), beatLine);
    }

    for (const Note& note : track.getNotes()) {   // 音符
        const float  y0 = rowTop(note.row);
        const ImVec2 a(origin.x + rollX(note.step) + 1.f, y0 + 1.f);
        const ImVec2 b(origin.x + rollX(note.step + note.length - 1) + kCellWidth - 1.f, y0 + kRowHeight - 2.f);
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
            drawList->AddRect(ImVec2(origin.x + rollX(step), y0), ImVec2(origin.x + rollX(step) + kCellWidth, y0 + kRowHeight - 1.f),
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
        if (ImGui::SmallButton(p.label)) {
            euclid::apply(track, p.hits, rotation);
        }
    }
}

// ---- Mute / Solo（組員 B 加的）--------------------------------------------------

void PatternEditorPanel::drawMuteSolo(InstrumentTrack& track) {
    const ImVec4 off = ImGui::GetStyleColorVec4(ImGuiCol_Button);
    theme::pushButtonColors(track.isMuted() ? ImVec4(0.85f, 0.68f, 0.15f, 1.f) : off);
    const ImVec2 square(ImGui::GetFrameHeight(), ImGui::GetFrameHeight());
    if (ImGui::Button("M", square)) {
        track.setMuted(!track.isMuted());
    }
    ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tr("Mute: silence this track"));
    ImGui::SameLine();
    theme::pushButtonColors(track.isSoloed() ? theme::kPlayButton : off);
    if (ImGui::Button("S", square)) {
        track.setSoloed(!track.isSoloed());
    }
    ImGui::PopStyleColor(3);
    ImGui::SetItemTooltip("%s", tr("Solo: hear only the soloed tracks"));
}
