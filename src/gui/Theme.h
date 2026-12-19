#pragma once

#include <imgui.h>

// =============================================================================
// Theme —— 整個介面共用的顏色、尺寸與字型（負責人：組員 B 邱禹峰）
//
// 所有畫面元件都從這裡拿顏色，之後要改配色只改這一個檔案。
// 這裡只用到 ImGui，不碰 SFML，所以畫面程式可以單獨測試。
// =============================================================================
namespace theme {

// ---- 版面尺寸（像素） --------------------------------------------------------
inline constexpr float kTopBarHeight   = 64.f;
inline constexpr float kSidebarWidth   = 270.f;
inline constexpr float kStepButtonSize = 30.f;

// ---- 顏色 -------------------------------------------------------------------
inline const ImVec4 kBackground{0.10f, 0.10f, 0.12f, 1.00f};   // 視窗底色
inline const ImVec4 kAccent{0.98f, 0.55f, 0.16f, 1.00f};       // 主色（橘）：打開的格子、亮燈
inline const ImVec4 kAccentHover{1.00f, 0.66f, 0.30f, 1.00f};
inline const ImVec4 kStepOff{0.22f, 0.22f, 0.26f, 1.00f};      // 關著的格子
inline const ImVec4 kStepOffBeat{0.30f, 0.30f, 0.35f, 1.00f};  // 關著、但是每拍第一格（1、5、9、13）
inline const ImVec4 kStepHover{0.38f, 0.38f, 0.44f, 1.00f};
inline const ImVec4 kPlayhead{1.00f, 1.00f, 1.00f, 0.90f};     // 正在播的那一格的外框
inline const ImVec4 kPlayButton{0.20f, 0.62f, 0.34f, 1.00f};   // 播放鈕（綠）
inline const ImVec4 kStopButton{0.78f, 0.25f, 0.25f, 1.00f};   // 停止鈕（紅）
inline const ImVec4 kMutedText{0.60f, 0.60f, 0.66f, 1.00f};

// 套用深色主題與圓角等樣式。程式開始時呼叫一次。
void apply();

// 載入介面字型：Windows 上用系統的 Segoe UI，再合併微軟正黑體顯示中文；找不到就用 ImGui 內建字型。
// 呼叫之後，SFML 那邊要再呼叫 ImGui::SFML::UpdateFontTexture()。
void loadFonts();

// 讓按鈕在 hover / 按下時也維持同一個色系（PushStyleColor 3 個，用完要 PopStyleColor(3)）
void pushButtonColors(const ImVec4& color);

}  // namespace theme
