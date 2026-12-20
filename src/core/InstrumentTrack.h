#pragma once

#include "core/Step.h"

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

// 只做前置宣告：SFML 的音訊物件完全封裝在 InstrumentTrack.cpp 裡，
// 使用這個標頭的人（Pattern、GUI、Exporter）不需要 include SFML。
namespace sf {
class SoundBuffer;
class Sound;
}  // namespace sf

// 音軌的種類：鼓（16 格開 / 關）或旋律（piano roll 上的音符）
enum class TrackKind { Drum, Melody };

// 旋律音軌上的一個音符
struct Note {
    int step     = 0;                        // 從第幾格開始 (0~15)
    int row      = 0;                        // 第幾個半音 (0~23)，0 = 這條音軌最低的 C
    int length   = 1;                        // 長度幾格 (1~16)，不會超過第 16 格
    int velocity = Step::kDefaultVelocity;   // 力度 0~127
};

// =============================================================================
// InstrumentTrack —— 單一樂器音軌（負責人：組員 A 徐偉瀞）
//
// 封裝：軌道名稱、.wav 路徑、音量 (0~100)、16 個 Step，以及 SFML 的
// SoundBuffer / Sound。外部只要呼叫 playStep(i) 就會依照目前音量發聲。
//
// 兩種音軌（getKind()）：
//  * Drum：  16 個 Step 開 / 關，跟原本一樣
//  * Melody：兩個八度 (24 個半音) × 16 格的音符，可以拉長。只要一個「單音」取樣，
//            其他音高用變調播放（setPitch）做出來；取樣本身是什麼音高由 rootNote 決定。
//            播放引擎的用法完全一樣：每一格呼叫 playStep(step)。
//
// 注意：
//  * 這個類別「只能移動、不能複製」(move-only)，因為 sf::Sound 綁定在
//    SoundBuffer 的記憶體位址上。放進 std::vector 沒問題（會用 move）。
//  * 所有帶 index 的函式，index 超出 0~15 會丟 std::out_of_range，
//    方便在開發時立刻抓到播放引擎算錯步數的 bug。
//  * 字串（名稱、路徑）一律是 UTF-8，中文路徑也可以載入。
// =============================================================================
class InstrumentTrack {
public:
    static constexpr int   kStepCount     = 16;
    static constexpr float kMinVolume     = 0.f;
    static constexpr float kMaxVolume     = 100.f;
    static constexpr float kDefaultVolume = 80.f;

    static constexpr int kNoteRows        = 24;   // 兩個八度
    static constexpr int kMinOctave       = 1;    // 最低那個 C 的八度：C1 ~ C6
    static constexpr int kMaxOctave       = 6;
    static constexpr int kDefaultOctave   = 3;    // C3 ~ B4
    static constexpr int kDefaultRootNote = 60;   // 取樣的音高，MIDI 60 = C4
    static constexpr int kMaxVoices       = 8;    // 一條旋律音軌最多同時響幾個音（和弦）

    explicit InstrumentTrack(std::string name = "Track");
    ~InstrumentTrack();

    InstrumentTrack(InstrumentTrack&&) noexcept;
    InstrumentTrack& operator=(InstrumentTrack&&) noexcept;
    InstrumentTrack(const InstrumentTrack&)            = delete;
    InstrumentTrack& operator=(const InstrumentTrack&) = delete;

    // ---- 名稱 ---------------------------------------------------------------
    const std::string& getTrackName() const;
    void               setTrackName(std::string name);

    // ---- 種類 ---------------------------------------------------------------
    TrackKind getKind() const;
    void      setKind(TrackKind kind);   // 換種類時會先停止所有聲音
    bool      isMelody() const;

    // ---- 音色 ---------------------------------------------------------------
    // 載入音檔（.wav；SFML 也支援 .ogg/.flac）。
    // 成功回傳 true 並取代舊音色；失敗回傳 false，舊音色與路徑保持不變。
    bool               loadWavFile(const std::string& utf8Path);
    bool               hasSample() const;
    const std::string& getWavFilePath() const;   // 尚未載入時為空字串
    // 組員 B：同一個音檔被複製到別的地方了（存檔時收進專案資料夾），只更新記住的路徑，不重新讀檔。
    // 不重新讀檔，播放中存檔也不會中斷聲音
    void relocateSample(std::string newPath);
    float              getSampleDuration() const; // 秒；尚未載入時為 0

    // ---- 音量 (0~100) -------------------------------------------------------
    void  setVolume(float vol);   // 超出範圍會被夾住
    float getVolume() const;

    // ---- Mute / Solo（組員 B 加的）----------------------------------------------
    // 只是記錄狀態；真正「誰發聲」由 Pattern::playStep 決定（有任何 Solo 時只播 Solo 的音軌）
    bool isMuted() const;
    void setMuted(bool on);
    bool isSoloed() const;
    void setSoloed(bool on);

    // ---- 音色調整（組員 B 加的，TR-808 每軌的 TUNE / DECAY 旋鈕，加上 PAN）----------------
    // tune：變調 -12 ~ +12 半音（旋律音軌是整條一起移調）
    // decay：聲音最長響多久，取樣長度的 5% ~ 100%；100% = 原本的長度。後半段淡出，不會「喀」一聲
    // pan：左右聲道 -100（全左）~ +100（全右）
    // chokeGroup：0 = 沒有；1~3 = 同一組的音軌互相切斷（closed hat 切掉 open hat）
    static constexpr int kMinTune = -12, kMaxTune = 12;
    static constexpr int kMinDecay = 5, kMaxDecay = 100;
    static constexpr int kMinPan = -100, kMaxPan = 100;
    static constexpr int kChokeGroups = 3;
    int  getTune() const;
    void setTune(int semitones);   // 超出範圍會被夾住（以下同）
    int  getDecay() const;
    void setDecay(int percent);
    int  getPan() const;
    void setPan(int pan);
    // FILTER（組員 B 加的）：雙向濾波旋鈕 -100（低通，越轉越悶）~ 0（關）~ +100（高通，越轉越薄）。
    // 播放中轉也會馬上聽到；濾波器本身在 core/Filter（WAV 匯出用同一個）
    int  getFilter() const;
    void setFilter(int amount);
    // Release 秒數（內建樂器由 instruments.json 決定）。
    // 目前音符一律在結束時停止（20 ms 淡出），release 只保存在專案檔裡、不影響聲音
    double getRelease() const;
    void   setRelease(double seconds);
    // 還按著的音符全部「放開」：20 ms 淡出後停止（換 Pattern 時用）
    void releaseNotes();
    int  getChokeGroup() const;
    void setChokeGroup(int group);
    float tuneRatio() const;       // 2^(tune / 12)：播放速度要乘上的倍數

    // 聲音響了 age 秒、最多響 limit 秒時的音量倍數（0~1）：前半段 1，後半段直線淡出到 0。
    // 現場播放和 WAV 匯出都用這個函式，兩邊聽起來才會一樣
    static float decayEnvelope(double age, double limit);
    // 用 pitch 倍速播放時，這個音最多響幾秒（考慮 decay）；decay 100% 時是取樣本身的長度
    double decayLimit(float pitch) const;

    // 每一幀呼叫一次（播放引擎會呼叫）：照 decay 讓正在響的聲音淡出、到時間就停；
    // 被切掉的聲音在這裡用 kVoiceFadeSeconds 淡出
    void update(double deltaSeconds);

    // 音量和力度 → 實際的音量倍數（0~1）。照 General MIDI / DLS 的規定：
    // 衰減 dB = 40 × log10(值 / 最大值)，也就是振幅 = (音量 / 100)² × (力度 / 127)²。
    // 線性的話，力度 64 聽起來只小一點點；平方之後才符合人耳的感覺（力度 64 ≈ −12 dB）
    float gainFor(int velocity) const;
    static float gainFor(float volume, int velocity);

    // 聲音被切掉時（同一軌下一下、Choke、旋律音符結束、靜音）不是瞬間停止，而是用這段時間淡出，
    // 避免「喀」一聲。20 ms 是取樣器常見的預設值（例如 HISE 的 voice fade time）
    static constexpr double kVoiceFadeSeconds = 0.020;
    // Release（組員 B 加的）：旋律音符「放開」之後還響多久才淡出完。
    // 組員 A 改成：音符結束就停（一樣用上面的 20 ms），所以 release 目前只存在專案檔裡，不影響聲音
    static constexpr double kDefaultRelease = 0.25;
    static constexpr double kMinRelease     = 0.02;
    static constexpr double kMaxRelease     = 3.0;
    // 讓正在響的聲音淡出（Choke、換 Pattern 時的旋律尾音用）；stop() 是馬上停止
    void fadeOut();

    // ---- 步進 ---------------------------------------------------------------
    void        toggleStep(int index);
    void        setStepActive(int index, bool state);
    bool        isStepActive(int index) const;
    Step&       getStep(int index);
    const Step& getStep(int index) const;
    int         getActiveStepCount() const;   // 鼓：打開的格數；旋律：音符數
    void        clearSteps();                 // 鼓：關掉所有格子；旋律：清除所有音符

    // ---- 旋律：音高範圍 -----------------------------------------------------
    // piano roll 顯示的範圍是 C{octave} ~ B{octave+1}，換八度會整條音軌一起移調。
    int  getOctave() const;
    void setOctave(int octave);            // 夾在 kMinOctave ~ kMaxOctave
    int  getLowestNote() const;            // 最低那個 C 的 MIDI 編號
    int  rowToMidi(int row) const;         // 第 row 列對應的 MIDI 編號
    // 取樣本身的音高（例如錄的是吉他彈 C4 就設 60）。播放時用它算要升降幾個半音。
    int  getRootNote() const;
    void setRootNote(int midiNote);        // 夾在 0 ~ 127
    // MIDI 編號 → "C4"、"F#3"
    static std::string noteName(int midiNote);

    // ---- 旋律：音符 ---------------------------------------------------------
    const std::vector<Note>& getNotes() const;
    // 找出「蓋住」(step, row) 這一格的音符，回傳它在 getNotes() 的 index；沒有回傳 -1
    int  findNoteAt(int step, int row) const;
    // 新增音符，回傳它的 index。同一列被它蓋到的舊音符會先刪掉。
    int  addNote(int step, int row, int length = 1, int velocity = Step::kDefaultVelocity);
    // 刪除蓋住 (step, row) 的音符；沒有音符回傳 false
    bool removeNoteAt(int step, int row);
    // 改長度：至少 1 格，不會超過第 16 格，也不會蓋到同一列的下一個音符
    void setNoteLength(int noteIndex, int length);
    void setNoteVelocity(int noteIndex, int velocity);
    void clearNotes();

    // ---- 發聲 ---------------------------------------------------------------
    // 若第 index 步為 ON 且已載入音色，就以「音量 × 力度」播放一次。
    // 回傳是否真的有發聲（給播放引擎 / GUI 做視覺回饋用）。
    // 旋律音軌：開始播放從這一格開始的音符，並停止長度已經到了的音符。
    // 播放引擎每一格都會呼叫，所以音符長度不需要播放引擎另外處理。
    bool playStep(int index);
    // 不看步進狀態，直接試聽音色（GUI 的「試聽」按鈕用）。
    void preview();
    void previewNote(int row);   // 旋律：試聽第 row 列的音高（piano roll 點琴鍵用）
    void stop();
    int  getSoundingNoteCount() const;   // 旋律：長度還沒到、還在響的音符數（測試 / 畫面用）
    int  getReleasingNoteCount() const;  // 旋律：已經結束、正在照 release 淡出的音符數（測試用）

private:
    static void checkIndex(int index);
    static void checkRow(int row);
    void        checkNoteIndex(int noteIndex) const;
    void        trigger(int velocity);
    bool        playMelodyStep(int step);
    void        startVoice(int midiNote, int lengthInSteps, int velocity);
    void        stopVoices();
    // 建立一個 sf::Sound，並且接上這條音軌的濾波器（組員 B）。每個 sf::Sound 都要從這裡建立
    std::unique_ptr<sf::Sound> makeSound();

    // 旋律用的發聲器：每個音符佔一個，記錄還要響幾格
    struct Voice {
        std::unique_ptr<sf::Sound> sound;
        int                        stepsLeft = 0;
        double                     age       = 0.0;   // 響了幾秒（decay 用，組員 B 加的）
        float                      gain      = 0.f;   // 開始時的音量
        float                      pitch     = 1.f;
        double                     fadeLeft  = -1.0;  // ≥ 0：正在淡出，還剩幾秒（組員 B 加的）
        double                     fadeTotal = kVoiceFadeSeconds;   // 這次淡出總共幾秒（20 ms 或 release）
    };

    std::string                       trackName;
    std::string                       wavFilePath;
    float                             volume = kDefaultVolume;
    bool                              muted  = false;
    int                               tune   = 0;      // 組員 B：音色調整
    int                               decay  = kMaxDecay;
    int                               pan    = 0;
    int                               chokeGroup = 0;
    // 組員 B：濾波旋鈕的位置。音訊執行緒（濾波器）也會讀，所以用 atomic；
    // 用 shared_ptr 是因為每個 sf::Sound 的濾波器都要拿著它（音軌搬家時位址會變）
    std::shared_ptr<std::atomic<int>> filterAmount = std::make_shared<std::atomic<int>>(0);
    double                            release      = kDefaultRelease;   // 組員 B：音符放開後的淡出
    double                            drumAge  = 0.0;  // 鼓的聲音響了幾秒
    float                             drumGain = 0.f;
    float                             drumPitch = 1.f;
    // 鼓再打一下時，上一下換到這裡淡出（同一軌最多兩個聲音重疊 20 ms）
    std::unique_ptr<sf::Sound>        tailSound;
    float                             tailGain = 0.f;
    double                            tailFadeLeft = -1.0;
    bool                              soloed = false;
    std::array<Step, kStepCount>      steps{};
    TrackKind                         kind     = TrackKind::Drum;
    int                               octave   = kDefaultOctave;
    int                               rootNote = kDefaultRootNote;
    std::vector<Note>                 notes;
    std::unique_ptr<sf::SoundBuffer>  soundBuffer;
    std::unique_ptr<sf::Sound>        sound;
    std::vector<Voice>                voices;            // 宣告在 soundBuffer 之後：先釋放
    int                               lastStep = -1;     // 上一次 playStep 的格子，-1 = 剛開始
};
