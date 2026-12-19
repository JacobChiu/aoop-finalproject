#pragma once

#include <memory>
#include <string>

namespace sf {
class Sound;
class SoundBuffer;
}  // namespace sf

// =============================================================================
// Metronome —— 節拍器（負責人：組員 B 邱禹峰）
//
// 播放引擎每走一格就呼叫 onStep(step)；打開時在每一拍（第 1、5、9、13 格）響一聲，
// 每小節第一拍用比較高的聲音（重音），方便聽出小節從哪裡開始。
// 節拍器是個人的設定，不是歌曲的一部分，所以不存進專案檔。
// =============================================================================
class Metronome {
public:
    Metronome();
    ~Metronome();
    Metronome(Metronome&&) noexcept;
    Metronome& operator=(Metronome&&) noexcept;
    Metronome(const Metronome&)            = delete;
    Metronome& operator=(const Metronome&) = delete;

    // 載入 folder/metronome_hi.wav（重音）和 folder/metronome_lo.wav。兩個都成功才回傳 true。
    bool load(const std::string& folder);

    bool isEnabled() const;
    void setEnabled(bool on);

    // 播放引擎每一格呼叫一次
    void onStep(int step);

    int  getClickCount() const;   // 總共響了幾聲（測試 / 畫面用）
    bool wasLastAccent() const;   // 最後一聲是不是重音

private:
    bool                             enabled    = false;
    int                              clickCount = 0;
    bool                             lastAccent = false;
    std::unique_ptr<sf::SoundBuffer> accentBuffer;
    std::unique_ptr<sf::SoundBuffer> beatBuffer;
    std::unique_ptr<sf::Sound>       accentSound;   // 宣告在 buffer 後面：先釋放 sound
    std::unique_ptr<sf::Sound>       beatSound;
};
