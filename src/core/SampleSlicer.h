#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Pattern;

namespace sf {
class SoundBuffer;
class Sound;
}  // namespace sf

// =============================================================================
// SampleSlicer —— 把一段較長的音檔切成好幾段（負責人：組員 A 徐偉瀞）
//
// 例如一段一小節的鼓 loop：平均切成 8 段，再手動拖曳切點對準每一下鼓，
// 每一段變成一條鼓音軌，就能用 16 格重新排出新的節奏。
//
// 切點 (marker) 用「第幾個 frame」表示（1 frame = 每個聲道各一個取樣點）。
// 第 0 個切點永遠在 0；第 i 段 = 第 i 個切點 ~ 第 i+1 個切點（最後一段到檔案結尾）。
// SFML 的物件只在 .cpp 裡用，畫面程式不需要 include SFML。
// =============================================================================
class SampleSlicer {
public:
    static constexpr int    kMaxSlices       = 16;
    static constexpr double kMinSliceSeconds = 0.01;   // 兩個切點至少相隔 10 ms

    SampleSlicer();
    ~SampleSlicer();
    SampleSlicer(SampleSlicer&&) noexcept;
    SampleSlicer& operator=(SampleSlicer&&) noexcept;
    SampleSlicer(const SampleSlicer&)            = delete;
    SampleSlicer& operator=(const SampleSlicer&) = delete;

    // ---- 音檔 ---------------------------------------------------------------
    // 載入要切的音檔（UTF-8 路徑）。失敗回傳 false，原本載入的保持不變。
    // 成功後切點重設成「整段一塊」。
    bool               load(const std::string& utf8Path);
    bool               isLoaded() const;
    const std::string& getSourcePath() const;
    std::string        getSourceName() const;   // 檔名去掉副檔名
    unsigned           getSampleRate() const;
    unsigned           getChannelCount() const;
    std::size_t        getFrameCount() const;
    double             getDuration() const;     // 秒
    std::size_t        secondsToFrame(double seconds) const;

    // 畫波形用：把整段分成 columns 欄，每一欄的最低 / 最高振幅（-1 ~ 1，多聲道取平均）
    void computePeaks(int columns, std::vector<float>& lows, std::vector<float>& highs) const;

    // ---- 切點 ---------------------------------------------------------------
    const std::vector<std::size_t>& getMarkers() const;
    int         getSliceCount() const;
    void        sliceEvenly(int count);                    // 平均切成 count 段（1 ~ 16）
    int         addMarker(std::size_t frame);              // 回傳新切點的 index；太近 / 已滿 / 超出範圍回傳 -1
    bool        removeMarker(int index);                   // 第 0 個不能刪
    void        moveMarker(int index, std::size_t frame);  // 夾在前後兩個切點之間；第 0 個不能動
    std::size_t sliceStart(int slice) const;               // 第 slice 段的第一個 frame
    std::size_t sliceEnd(int slice) const;                 // 第 slice 段結束的位置（不含）
    int         sliceAt(std::size_t frame) const;          // 這個 frame 落在第幾段
    // 把整段音檔當成一小節時，第 slice 段落在 16 格的哪一格
    int         stepOf(int slice) const;

    // ---- 輸出 ---------------------------------------------------------------
    // 第 slice 段的取樣點（交錯排列），頭尾各加一點點淡入 / 淡出，切開的地方不會有爆音
    std::vector<std::int16_t> extractSlice(int slice) const;
    // 存成 .wav；失敗回傳 false
    bool writeSlice(int slice, const std::string& utf8Path) const;
    // 把每一段存成 folder 裡的 .wav，並各新增一條鼓音軌到 pattern（名稱 = 檔名 1、檔名 2…）。
    // placeOnSteps = true：每一段在它原本的位置那一格打開，整段 loop 照原樣播出來。
    // 回傳新增了幾條音軌；有段落存檔失敗時把原因寫進 error 並停止。
    int addSlicesToPattern(Pattern& pattern, const std::string& folder, bool placeOnSteps,
                           std::string* error = nullptr) const;

    // ---- 試聽 ---------------------------------------------------------------
    void previewSlice(int slice);
    void stopPreview();

private:
    void checkSlice(int slice) const;
    std::size_t minGap() const;   // 兩個切點最少相隔幾個 frame

    std::string                      sourcePath;
    std::unique_ptr<sf::SoundBuffer> source;
    std::vector<std::size_t>         markers;   // 由小到大，第一個永遠是 0
    std::unique_ptr<sf::SoundBuffer> previewBuffer;
    std::unique_ptr<sf::Sound>       previewSound;   // 宣告在 previewBuffer 之後：先釋放
};
