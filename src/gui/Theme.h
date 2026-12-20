#pragma once

#include <imgui.h>

// =============================================================================
// Theme —— 整個介面共用的顏色、尺寸與字型（負責人：組員 B 邱禹峰）
//
// 所有畫面元件都從這裡拿顏色，之後要改配色只改這一個檔案。
// 這裡只用到 ImGui，不碰 SFML，所以畫面程式可以單獨測試。
//
// 設計方向（參考幾台經典鼓機）：
//  * 深色、乾淨的機身（Native Instruments Maschine、Elektron）
//  * 每條音軌一個自己的顏色，格子和打擊墊都用它（Roland TR-8S）
//  * 16 格每 4 格一組：紅、橘、黃、米白（Roland TR-808 的步進按鈕）
//  * 琥珀色的 LCD 資訊窗（Akai MPC）
// =============================================================================
namespace theme {

// ---- 版面尺寸（像素） --------------------------------------------------------
inline constexpr float kTopBarHeight   = 78.f;
inline constexpr float kSidebarWidth   = 250.f;
inline constexpr float kStepButtonSize = 28.f;
inline constexpr float kKnobRadius     = 13.f;

// ---- 圓角：整個介面只用這三種 ----------------------------------------------------
inline constexpr float kRadiusSmall = 4.f;   // 步進格子、小晶片、M / S
inline constexpr float kRadius      = 6.f;   // 按鈕、打擊墊、小節方塊、輸入框
inline constexpr float kRadiusLarge = 8.f;   // LCD、凹槽（播放模式）、彈出視窗

// ---- 顏色 -------------------------------------------------------------------
inline const ImVec4 kBackground{0.075f, 0.078f, 0.090f, 1.00f};   // 視窗底色
inline const ImVec4 kPanel{0.102f, 0.106f, 0.122f, 1.00f};        // 面板
inline const ImVec4 kPanelRaised{0.145f, 0.153f, 0.173f, 1.00f};  // 按鈕、旋鈕底座
inline const ImVec4 kBorder{0.180f, 0.188f, 0.212f, 1.00f};
inline const ImVec4 kText{0.925f, 0.910f, 0.882f, 1.00f};
inline const ImVec4 kAccent{1.00f, 0.55f, 0.24f, 1.00f};         // 主色（橘）
inline const ImVec4 kAccentHover{1.00f, 0.66f, 0.38f, 1.00f};
inline const ImVec4 kStepOff{0.150f, 0.157f, 0.180f, 1.00f};      // 關著的格子
inline const ImVec4 kStepOffBeat{0.190f, 0.198f, 0.224f, 1.00f};  // 關著、但是每拍第一格（1、5、9、13）
inline const ImVec4 kStepHover{0.250f, 0.260f, 0.290f, 1.00f};
inline const ImVec4 kPlayhead{1.00f, 1.00f, 1.00f, 0.90f};        // 播放位置
inline const ImVec4 kPlayButton{0.24f, 0.74f, 0.42f, 1.00f};      // 播放（綠）
inline const ImVec4 kStopButton{0.90f, 0.28f, 0.23f, 1.00f};      // 停止 / 錄音（紅）
inline const ImVec4 kMuteOn{0.95f, 0.76f, 0.20f, 1.00f};          // Mute 按下（黃）
inline const ImVec4 kMutedText{0.55f, 0.565f, 0.60f, 1.00f};
inline const ImVec4 kLcdBackground{0.047f, 0.051f, 0.047f, 1.00f};
inline const ImVec4 kInset{0.058f, 0.061f, 0.070f, 1.00f};        // 凹進去的地方：輸入框、LCD、播放模式的槽
inline const ImVec4 kLcdText{1.00f, 0.71f, 0.28f, 1.00f};         // LCD 的琥珀色字
inline const ImVec4 kLcdDim{1.00f, 0.71f, 0.28f, 0.22f};

// 第 index 條音軌的顏色（8 色循環）
ImVec4 trackColor(int index);
// 第 group 組（每 4 格一組，0~3）的 808 顏色：紅、橘、黃、米白
ImVec4 beatGroupColor(int group);
// 第 index 個 Pattern 的顏色（Pattern 列表和歌曲列用同一個；和音軌用同一組 8 色，只是順序錯開）
ImVec4 patternColor(int index);

ImVec4 mix(const ImVec4& a, const ImVec4& b, float t);   // t = 0 → a，t = 1 → b
ImVec4 lighten(const ImVec4& c, float amount);
ImVec4 withAlpha(const ImVec4& c, float alpha);
inline ImU32 u32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

// 套用深色主題與圓角等樣式。程式開始時呼叫一次。
void apply();

// 載入介面字型：Windows 上用系統的 Segoe UI，再合併微軟正黑體顯示中文；找不到就用 ImGui 內建字型。
// 另外載入 LCD 用的等寬字（Consolas）和小字（旋鈕標籤）。
// 呼叫之後，SFML 那邊要再呼叫 ImGui::SFML::UpdateFontTexture()。
// density：介面縮放倍數（1.5 = 150%）。字型照這個密度畫，畫面放大後一樣清楚（組員 B）
void loadFonts(float density = 1.f);
ImFont* lcdFont();        // LCD 大字（BPM），沒有的話是預設字型
ImFont* lcdSmallFont();   // LCD 小字
ImFont* smallFont();      // 旋鈕、欄位標籤的小字（只有英文）

// 讓按鈕在 hover / 按下時也維持同一個色系（PushStyleColor 3 個，用完要 PopStyleColor(3)）
void pushButtonColors(const ImVec4& color);

}  // namespace theme
