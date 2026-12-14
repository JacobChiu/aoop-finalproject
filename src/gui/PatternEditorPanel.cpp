#include "gui/PatternEditorPanel.h"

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

// 檔名去掉副檔名，當作新音軌的名稱
std::string stemOf(const std::string& path) {
    std::string name = fileNameOf(path);
    const auto  dot  = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

constexpr const char* kDeletePopupId = "Delete track?";
constexpr const char* kPathPopupId   = "Load .wav from path";
constexpr const char* kAddMelodyMenu = "addMelodyMenu";

}  // namespace

// =============================================================================
// 進入點（參數與組員 B 的 MainScreen 約定好，不要改）
// =============================================================================
void PatternEditorPanel::draw(const ImVec2& pos, const ImVec2& size, Pattern& pattern,
                              int highlightStep) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("Pattern editor", nullptr, kFixedPanel);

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
        ImGui::OpenPopup(kDeletePopupId);
        requestDeletePopup = false;
    }
    drawDeletePopup(pattern, locked);
    applyPendingLoad(pattern, locked);
    if (requestPathPopup) {
        ImGui::OpenPopup(kPathPopupId);
        requestPathPopup = false;
    }
    drawPathPopup(pattern, locked);

    ImGui::End();
}

// =============================================================================
// 標題列
// =============================================================================
void PatternEditorPanel::drawHeader(const Pattern& pattern, bool locked) {
    ImGui::TextUnformatted(pattern.getName().c_str());
    ImGui::SameLine();
    ImGui::TextColored(theme::kMutedText, "  %d tracks  -  left-click a square: on / off,  right-click: velocity",
                       pattern.getTrackCount());
    if (locked) {
        ImGui::TextColored(theme::kAccent,
                           "Playing: adding, deleting, moving and loading tracks is locked. Steps and volume stay live.");
    }
    ImGui::Spacing();
}

// =============================================================================
// 音軌表格
// =============================================================================
void PatternEditorPanel::drawTrackTable(Pattern& pattern, int highlightStep, bool locked) {
    if (pattern.getTrackCount() == 0) {
        ImGui::TextColored(theme::kMutedText, "This pattern has no tracks yet. Add one below.");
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
    ImGui::TableSetupColumn("Track", ImGuiTableColumnFlags_WidthFixed, kNameColWidth);
    ImGui::TableSetupColumn("Sound", ImGuiTableColumnFlags_WidthFixed, kSoundColWidth);
    ImGui::TableSetupColumn("Volume", ImGuiTableColumnFlags_WidthFixed, kVolumeColWidth);
    ImGui::TableSetupColumn("Steps", ImGuiTableColumnFlags_WidthFixed, stepsColumnWidth());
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
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputText("##name", nameBuffer, sizeof(nameBuffer))) {
            track.setTrackName(nameBuffer);
        }
    }

    // ---- 音色 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(1);
    ImGui::BeginDisabled(locked);
    if (ImGui::Button("Load")) {
        requestWavFor(index);
    }
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Choose a .wav file for this track");
    }
    ImGui::SameLine();
    if (track.hasSample()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(fileNameOf(track.getWavFilePath()).c_str());
        if (ImGui::IsItemHovered()) {
            if (track.isMelody()) {
                ImGui::SetTooltip("%s\n%.2f s\nRecorded pitch: %s", track.getWavFilePath().c_str(),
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
    if (track.isMelody()) {
        drawMelodyStrip(pattern, track, index, highlightStep);
    } else {
        drawStepCells(track, highlightStep);
    }

    // ---- 操作 ----------------------------------------------------------------
    ImGui::TableSetColumnIndex(4);
    ImGui::BeginDisabled(!track.hasSample());   // 試聽不改資料，播放中也可以按
    if (ImGui::Button("Preview")) {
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
    if (ImGui::Button("Delete")) {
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

// =============================================================================
// 表格下方：新增音軌、清除步進、狀態訊息
// =============================================================================
void PatternEditorPanel::drawFooter(Pattern& pattern, bool locked) {
    ImGui::BeginDisabled(locked);
    ImGui::SetNextItemWidth(170.f);
    const bool enter = ImGui::InputTextWithHint("##newTrack", "New track name", newTrackName.data(),
                                                newTrackName.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("+ Add track") || enter) {
        const InstrumentTrack& added = pattern.addTrack(newTrackName.data());   // 空白會自動叫 Track N
        setStatus("Added \"" + added.getTrackName() + "\". Click Load to give it a sound.", false);
        newTrackName[0] = '\0';
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Add track from .wav...")) {
        requestWavFor(kNewTrackTarget);
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Add melody track")) {
        ImGui::OpenPopup(kAddMelodyMenu);
    }
    ImGui::EndDisabled();
    drawAddMelodyMenu(pattern);

    ImGui::SameLine();
    ImGui::BeginDisabled(pattern.getTrackCount() == 0);
    if (ImGui::Button("Clear all steps")) {
        pattern.clearAllSteps();
        setStatus("Cleared every step in \"" + pattern.getName() + "\".", false);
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
    if (!ImGui::BeginPopupModal(kDeletePopupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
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
    ImGui::Text("Delete track \"%s\"?", name.c_str());
    ImGui::TextColored(theme::kMutedText, "Its sound, volume and all 16 steps will be removed.");
    ImGui::Spacing();

    theme::pushButtonColors(theme::kStopButton);
    const bool confirmed = ImGui::Button("Delete", ImVec2(110.f, 0.f));
    ImGui::PopStyleColor(3);
    if (confirmed) {
        pattern.removeTrack(pendingDelete);
        setStatus("Deleted \"" + name + "\".", false);
        pendingDelete = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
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
        setStatus("Loaded \"" + fileNameOf(path) + "\" into \"" + track.getTrackName() + "\".", false);
        track.preview();   // 換好音色馬上聽一次
    } else {
        setStatus("Could not load \"" + fileNameOf(path) + "\". Is it a valid .wav file?", true);
    }
}

void PatternEditorPanel::addTrackFromFile(Pattern& pattern, const std::string& path, bool melody) {
    InstrumentTrack& track = pattern.addTrack(stemOf(path));
    if (track.loadWavFile(path)) {
        if (melody) {
            track.setKind(TrackKind::Melody);   // 取樣音高預設 C4，不對的話在 piano roll 改
            setStatus("Added melody track \"" + track.getTrackName() + "\". Its sample is treated as C4 - "
                      "change \"Sample pitch\" in the piano roll if it is another note.", false);
        } else {
            setStatus("Added \"" + track.getTrackName() + "\" from \"" + fileNameOf(path) + "\".", false);
        }
        track.preview();
    } else {
        pattern.removeTrack(pattern.getTrackCount() - 1);   // 載入失敗：把剛加的空音軌刪掉
        setStatus("Could not load \"" + fileNameOf(path) + "\". Is it a valid .wav file?", true);
    }
}

// 非 Windows 平台沒有檔案視窗：用這個小視窗輸入 .wav 的路徑
void PatternEditorPanel::drawPathPopup(Pattern& pattern, bool locked) {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(kPathPopupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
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
    ImGui::TextUnformatted("Path to a .wav file:");
    ImGui::SetNextItemWidth(420.f);
    const bool enter = ImGui::InputText("##path", pathBuffer.data(), pathBuffer.size(),
                                        ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::Button("Load", ImVec2(110.f, 0.f)) || enter) {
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
    if (ImGui::Button("Cancel", ImVec2(110.f, 0.f)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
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
    (void)pattern;
    (void)index;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float  height = theme::kStepButtonSize;
    const bool   clicked = ImGui::InvisibleButton("##notes", ImVec2(stepsColumnWidth(), height));
    (void)clicked;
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
        ImGui::SetTooltip("%d notes, %s - %s", static_cast<int>(track.getNotes().size()),
                          InstrumentTrack::noteName(track.getLowestNote()).c_str(),
                          InstrumentTrack::noteName(track.getLowestNote() + InstrumentTrack::kNoteRows - 1).c_str());
    }
}

void PatternEditorPanel::drawAddMelodyMenu(Pattern& pattern) {
    if (!ImGui::BeginPopup(kAddMelodyMenu)) {
        return;
    }
    ImGui::TextColored(theme::kMutedText, "Built-in sounds");
    if (ImGui::Selectable("Bass     (C2 - B3)")) {
        addMelodyPreset(pattern, "Bass", "bass.wav", 48, 2);
    }
    if (ImGui::Selectable("Guitar   (C3 - B4)")) {
        addMelodyPreset(pattern, "Guitar", "guitar.wav", 60, 3);
    }
    ImGui::Separator();
    if (ImGui::Selectable("From a single-note .wav...")) {
        requestWavFor(kNewMelodyTarget);
    }
    if (ImGui::Selectable("Empty (load a sound later)")) {
        InstrumentTrack& track = pattern.addTrack("Melody");
        track.setKind(TrackKind::Melody);
        setStatus("Added an empty melody track. Click Load to give it a sound.", false);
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
        setStatus(std::string("Added \"") + name + "\". Click its notes to open the piano roll.", false);
        track.preview();
    } else {
        setStatus(std::string("Added \"") + name + "\", but the built-in sound " + file + " was not found.", true);
    }
}
