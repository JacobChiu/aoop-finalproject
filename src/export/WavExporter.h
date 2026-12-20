#pragma once

#include "export/Exporter.h"

#include <cstdint>
#include <string>
#include <vector>

// =============================================================================
// WavExporter —— 把整首歌「混音」成一個 .wav 音檔（負責人：組員 B 邱禹峰）
//
// 繼承 Exporter，只覆寫 formatName() / fileExtension() / write()。
//
// 不是用錄音的方式，而是「離線混音」：直接讀每個音色的取樣，照播放引擎的規則
// 算出每一下在第幾個取樣點開始、多大聲、變調多少，再全部加起來。
// 所以不需要音效卡、不用等它播完，一首歌幾乎一瞬間就匯出好，而且每次結果都一樣。
//
// 規則和現場播放一樣：
//  * 有歌曲照歌曲，沒有就是目前的 Pattern 一小節；BPM、Swing 都算進去
//  * Mute / Solo、機率格（擲骰子）、力度 × 音量
//  * 同一條鼓音軌再打一下，前一下會被切掉（鼓機的 choke），和 SFML 重新 play() 一樣；
//    同一個 choke group 的音軌也互相切斷（closed hat 切掉 open hat）
//  * 旋律音符照 piano roll 的長度停止，用變調做出不同音高
//  * 每條音軌的 Tune（變調）、Decay（淡出，和現場播放同一條曲線）、Pan（左右）
//  * 最後一下之後讓聲音自然響完（最多 kTailSeconds 秒）
//  * 很多聲音疊在一起超過 16-bit 的範圍時，整首一起調小，不會削波破音
// 輸出：44.1 kHz、16-bit、立體聲。
// =============================================================================
class WavExporter : public Exporter {
public:
    static constexpr unsigned kSampleRate  = 44100;
    static constexpr unsigned kChannels    = 2;
    static constexpr double   kTailSeconds = 4.0;   // 歌曲結束後讓聲音響完，最多幾秒（2.5 秒的 crash 也放得下）
    static constexpr double   kEndFadeSeconds = 0.3;   // 到了上限還沒響完：最後這麼久淡出

    std::string formatName() const override;
    std::string fileExtension() const override;
    void        write(const Project& project, std::ostream& out) const override;

    // 混音結果（左右聲道交錯：L R L R …），write() 就是把它包上 WAV 標頭
    std::vector<std::int16_t> render(const Project& project) const;

    // 機率格擲骰子用的種子；測試時固定種子，結果才會每次都一樣
    void setRandomSeed(unsigned int seed);

private:
    unsigned int seed      = 0;
    bool         seedIsSet = false;
};
