#pragma once

// =============================================================================
// Lang —— 介面語言：中文 / English（負責人：組員 B 邱禹峰）
//
// 程式碼裡的介面文字一律寫英文，外面包一層 tr("...")：
//
//     ImGui::Button(tr("Play"));          // 中文模式顯示「播放」，英文模式顯示「Play」
//     ImGui::Text(tr("%d tracks"), n);    // 格式字串也可以，翻譯保留一樣的 %d
//
// 中文模式時用英文原文去查翻譯表（Lang.cpp），查不到就直接顯示英文，所以漏翻也不會壞掉。
// 預設是中文。「Pattern」「BPM」這類專有名詞保留英文，跟大部分音樂軟體一樣。
// =============================================================================
namespace lang {

enum class Language { Chinese, English };

void     setLanguage(Language language);
Language getLanguage();

// 依目前語言回傳要顯示的文字（UTF-8）。回傳的指標一直有效，可以直接給 ImGui。
const char* tr(const char* english);

// 翻譯表裡有沒有這句（測試用）
bool hasTranslation(const char* english);

}  // namespace lang

using lang::tr;
