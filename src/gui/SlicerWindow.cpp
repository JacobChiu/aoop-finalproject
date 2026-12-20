#include "gui/SlicerWindow.h"

#include "core/Lang.h"
#include "core/Pattern.h"
#include "gui/Theme.h"
#include "gui/Widgets.h"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

constexpr float kWaveWidth  = 720.f;
constexpr float kWaveHeight = 170.f;
constexpr float kGrabRadius = 6.f;    // 滑鼠離切點幾個像素內算「抓到」

// 每次加入都放在新的資料夾，避免覆蓋上一次切的檔案。存檔時邱禹峰的 SampleCollector
// 會把它們複製到「專案名稱_sounds」，所以放在暫存資料夾也不會遺失。
std::string newSliceFolder(const std::string& name) {
    const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "DrumMachine slices" /
                                         std::filesystem::u8path(name + " " + std::to_string(stamp));
    return folder.u8string();
}

}  // namespace

bool SlicerWindow::open(const std::string& utf8Path) {
    if (!slicer.load(utf8Path)) {
        return false;
    }
    slicer.sliceEvenly(8);   // 最常見：一小節切 8 段（每段 = 8 分音符）
    visible    = true;
    appearing  = true;
    dragMarker = -1;
    selected   = -1;
    peaksDirty = true;
    error.clear();
    return true;
}

bool SlicerWindow::isOpen() const { return visible; }

void SlicerWindow::close() {
    slicer.stopPreview();
    visible    = false;
    dragMarker = -1;
}

const std::string& SlicerWindow::getSourceName() const { return sourceName; }

int SlicerWindow::draw(Pattern& pattern, bool locked) {
    if (!visible) {
        return 0;
    }
    if (appearing) {
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowFocus();
        appearing = false;
    }

    int  added = 0;
    bool open  = true;
    char title[160];
    std::snprintf(title, sizeof(title), "%s - %s###sampleSlicer", tr("Sample slicer"), slicer.getSourceName().c_str());
    if (ImGui::Begin(title, &open,
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextColored(theme::kMutedText, "%.2f s  -  %u Hz  -  %s", slicer.getDuration(), slicer.getSampleRate(),
                           slicer.getChannelCount() == 1 ? tr("mono") : tr("stereo"));

        // ---- 平均切 ------------------------------------------------------------
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Slice evenly:"));
        for (int count : {2, 4, 8, 16}) {
            ImGui::SameLine();
            char label[8];
            std::snprintf(label, sizeof(label), "%d", count);
            const bool current = slicer.getSliceCount() == count;
            if (widgets::button(label, ImVec2(36.f, 0.f), current ? widgets::ButtonKind::Primary : widgets::ButtonKind::Normal)) {
                slicer.stopPreview();
                slicer.sliceEvenly(count);
                selected = -1;
            }
        }
        ImGui::SameLine();
        ImGui::TextColored(theme::kMutedText, tr("  %d slices"), slicer.getSliceCount());

        drawWaveform();
        ImGui::TextColored(theme::kMutedText,
                           "%s", tr("Click a slice to hear it, drag a line to move it, double-click to add a line, "
                                    "right-click a line to remove it"));

        // ---- 加成音軌 ----------------------------------------------------------
        ImGui::Spacing();
        ImGui::Checkbox(tr("Put each slice on its own step (plays the loop as recorded)"), &placeOnSteps);
        ImGui::BeginDisabled(locked);
        char addLabel[96];
        std::snprintf(addLabel, sizeof(addLabel), tr("Add %d slices as tracks"), slicer.getSliceCount());
        if (widgets::button(addLabel, ImVec2(0.f, 0.f), widgets::ButtonKind::Primary, widgets::Icon::Plus)) {
            slicer.stopPreview();
            error.clear();
            added = slicer.addSlicesToPattern(pattern, newSliceFolder(slicer.getSourceName()), placeOnSteps, &error);
            if (error.empty()) {
                sourceName = slicer.getSourceName();
                close();
            }
        }
        ImGui::EndDisabled();
        if (locked) {
            ImGui::SameLine();
            ImGui::TextColored(theme::kAccent, "%s", tr("Stop playback to add tracks."));
        }
        ImGui::SameLine();
        if (widgets::button(tr("Cancel"), ImVec2(0.f, 0.f), widgets::ButtonKind::Ghost)) {
            close();
        }
        if (!error.empty()) {
            ImGui::TextColored(theme::kStopButton, "%s", error.c_str());
        }
    }
    ImGui::End();
    if (!open) {
        close();
    }
    return added;
}

int SlicerWindow::markerNear(float mouseX, float originX, float width) const {
    const std::vector<std::size_t>& markers = slicer.getMarkers();
    const float frames = static_cast<float>(std::max<std::size_t>(slicer.getFrameCount(), 1));
    int   best     = -1;
    float bestDist = kGrabRadius;
    for (int i = 1; i < static_cast<int>(markers.size()); ++i) {   // 第 0 條（開頭）不能動
        const float x    = originX + static_cast<float>(markers[static_cast<std::size_t>(i)]) / frames * width;
        const float dist = std::fabs(mouseX - x);
        if (dist <= bestDist) {
            best     = i;
            bestDist = dist;
        }
    }
    return best;
}

void SlicerWindow::drawWaveform() {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float  width  = kWaveWidth;
    const float  height = kWaveHeight;
    ImGui::InvisibleButton("##wave", ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool   hovered = ImGui::IsItemHovered();
    const ImVec2 mouse   = ImGui::GetIO().MousePos;
    const float  frames  = static_cast<float>(std::max<std::size_t>(slicer.getFrameCount(), 1));
    auto frameAt = [&](float x) {
        const float t = std::clamp((x - origin.x) / width, 0.f, 1.f);
        return static_cast<std::size_t>(t * frames);
    };

    // ---- 滑鼠操作 ------------------------------------------------------------
    const int near = hovered ? markerNear(mouse.x, origin.x, width) : -1;
    if (near >= 0 || dragMarker >= 0) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        if (near >= 0) {
            dragMarker = near;                     // 抓住切點
        } else {
            selected = slicer.sliceAt(frameAt(mouse.x));
            if (selected >= 0) {
                slicer.previewSlice(selected);     // 點一段：試聽
            }
        }
    }
    if (dragMarker >= 0) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            slicer.moveMarker(dragMarker, frameAt(mouse.x));
        } else {
            dragMarker = -1;
        }
    }
    if (hovered && near < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        const int index = slicer.addMarker(frameAt(mouse.x));
        if (index >= 0) {
            selected = -1;
        }
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && near >= 0) {
        slicer.removeMarker(near);
        selected = -1;
    }

    // ---- 畫面 ----------------------------------------------------------------
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), ImGui::GetColorU32(theme::kStepOff), 4.f);

    const std::vector<std::size_t>& markers = slicer.getMarkers();
    for (int i = 0; i < slicer.getSliceCount(); ++i) {   // 每一段交錯不同底色；選取的那段比較亮
        const float x0 = origin.x + static_cast<float>(slicer.sliceStart(i)) / frames * width;
        const float x1 = origin.x + static_cast<float>(slicer.sliceEnd(i)) / frames * width;
        const ImVec4 tint = i == selected ? theme::kStepHover : (i % 2 == 0 ? theme::kStepOff : theme::kStepOffBeat);
        draw->AddRectFilled(ImVec2(x0, origin.y), ImVec2(x1, origin.y + height), ImGui::GetColorU32(tint));
    }

    const int columns = static_cast<int>(width);
    if (peaksDirty || peaksColumns != columns) {
        slicer.computePeaks(columns, lows, highs);
        peaksColumns = columns;
        peaksDirty   = false;
    }
    const float mid  = origin.y + height * 0.5f;
    const ImU32 wave = ImGui::GetColorU32(theme::kAccent);
    for (int c = 0; c < columns; ++c) {
        const float x = origin.x + static_cast<float>(c) + 0.5f;
        draw->AddLine(ImVec2(x, mid - highs[static_cast<std::size_t>(c)] * height * 0.48f),
                      ImVec2(x, mid - lows[static_cast<std::size_t>(c)] * height * 0.48f + 1.f), wave);
    }

    for (int i = 0; i < static_cast<int>(markers.size()); ++i) {   // 切點：直線 + 編號
        const float x      = origin.x + static_cast<float>(markers[static_cast<std::size_t>(i)]) / frames * width;
        const bool  active = i == dragMarker || i == near;
        const ImU32 color  = ImGui::GetColorU32(active ? theme::kAccentHover : theme::kPlayhead);
        draw->AddLine(ImVec2(x, origin.y), ImVec2(x, origin.y + height), color, active ? 2.5f : 1.5f);
        if (i > 0) {   // 可以拖的切點上面畫一個小三角形當把手
            draw->AddTriangleFilled(ImVec2(x - 5.f, origin.y), ImVec2(x + 5.f, origin.y), ImVec2(x, origin.y + 7.f), color);
        }
        char number[8];
        std::snprintf(number, sizeof(number), "%d", i + 1);
        draw->AddText(ImVec2(x + 4.f, origin.y + height - ImGui::GetFontSize() - 2.f), ImGui::GetColorU32(theme::kMutedText),
                      number);
    }

    if (hovered && dragMarker < 0) {
        const int slice = slicer.sliceAt(frameAt(mouse.x));
        if (near >= 0) {
            ImGui::SetTooltip("%s", tr("Drag to move, right-click to remove"));
        } else if (slice >= 0) {
            ImGui::SetTooltip(tr("Slice %d (%.2f s) - click to hear it"), slice + 1,
                              static_cast<double>(slicer.sliceEnd(slice) - slicer.sliceStart(slice)) /
                                  static_cast<double>(slicer.getSampleRate()));
        }
    }
}
