#pragma once

#include "export/Exporter.h"

#include "core/Kit.h"

#include <string>
#include <vector>

// =============================================================================
// MidiExporter —— 匯出成標準 MIDI 檔（.mid）（負責人：組員 B 邱禹峰）
//
// 繼承 Exporter，只覆寫 formatName() / fileExtension() / write()；
// 開檔、檢查錯誤的流程直接用基底類別的 saveToFile()（Template Method）。
//
// 匯出的 .mid 可以拖進 FL Studio、Ableton、GarageBand、MuseScore 繼續編輯：
//  * 有排歌曲（Song）就照歌曲一小節一小節匯出；沒有就匯出目前選取的 Pattern 一小節
//  * 第 1 軌：速度（BPM）、4/4 拍
//  * 「Drums」軌：所有鼓音軌放在 MIDI 第 10 頻道（General MIDI 的鼓組），
//    依音軌名稱對應鼓組音符：Kick → 36、Snare → 38、Clap → 39、Hi-Hat → 42 …
//  * 每一條旋律音軌（依名稱）各自一軌、各自一個頻道，音高照 piano roll
//  * 聽到什麼就匯出什麼：Mute 的音軌不匯出、有 Solo 時只匯出 Solo 的音軌；Swing 也算進去
//  * 機率格：MIDI 沒有「機率」，打開的格子（機率不是 0%）一律匯出
//  * 旋律音軌的 Tune 直接移調、Pan 寫成 CC 10；鼓的 Tune / Decay 是音色本身的事，MIDI 不帶
// =============================================================================
class MidiExporter : public Exporter {
public:
    static constexpr int kTicksPerQuarter = 96;                      // 解析度：一拍 96 tick
    static constexpr int kTicksPerStep    = kTicksPerQuarter / 4;   // 一格 = 十六分音符 = 24 tick
    static constexpr int kDrumChannel     = 9;                       // 程式裡從 0 算，就是 MIDI 的第 10 頻道

    std::string formatName() const override;
    std::string fileExtension() const override;
    void        write(const Project& project, std::ostream& out) const override;

    // 鼓的角色 → General MIDI 鼓組音符（Kick 36、Snare 38、Low Tom 45…）；Unknown 回傳 -1
    static int drumNoteFor(kit::Role role);
    // 鼓音軌名稱 → General MIDI 鼓組音符；認不出來的名稱用第 position 條音軌的預設值
    static int drumNoteFor(const std::string& trackName, int position);

    // 第 step 格（0~15）在一小節裡從第幾個 tick 開始（算進 swing）
    static int stepTick(int step, int swing);
};
