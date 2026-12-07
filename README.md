# 16-Step Drum Machine & Pattern Manager

AOOP 期末專題 — 113511166 徐偉瀞（組員 A）、112511121 邱禹峰（組員 B）

C++17 · SFML 3.0.2 · Dear ImGui 1.91.1 · ImGui-SFML 3.0

## 建置與執行（Windows + VS Code）

第三方函式庫由 CMake 在第一次設定時自動下載，**不需要手動安裝 SFML / ImGui**。

需要：Visual Studio 2022 或 Build Tools 2022（勾選「使用 C++ 的桌面開發」）、VS Code 的 **CMake Tools** 擴充。

1. VS Code 開啟 repo 資料夾。
2. `Ctrl+Shift+P` → **CMake: Select a Kit** → 選 **Visual Studio … 2022 Release - amd64**。
3. 等 CMake 跑完（第一次要下載，約 1~3 分鐘）。
4. 狀態列按 **Build**。

### 新增檔案不用改 CMakeLists.txt

CMake 會自動收集以下位置的 `.cpp`：

| 位置 | 編進 |
|---|---|
| `src/core/`、`src/export/` | `drum_core` 函式庫（不含 GUI） |
| `src/main.cpp`、`src/gui/`、`src/app/`、`src/platform/` | `DrumMachine` 主程式 |
| `tests/*.cpp` | 每個檔案各自是一個測試程式 |

`DrumMachine` 只有在 `src/main.cpp` 存在時才會建立。**第一次新增 `main.cpp` 後，請執行一次 `CMake: Configure`**（`Ctrl+Shift+P`）。

### 單元測試

共有 4 個測試程式：`track_tests`、`pattern_tests`、`project_tests`、`playback_tests`。
Build 完之後在 VS Code 終端機（PowerShell）直接執行，每個最後都應該顯示 `0 failure(s)`：

```powershell
.\build\bin\Debug\track_tests.exe
.\build\bin\Debug\pattern_tests.exe
.\build\bin\Debug\project_tests.exe
.\build\bin\Debug\playback_tests.exe
```

如果電腦有另外安裝 CMake（終端機打得出 `ctest`），也可以一次跑全部：

```bat
ctest --test-dir build -C Debug --output-on-failure
```

> VS Code 預設用的是 Visual Studio 內建的 CMake，它沒有加進 PATH，所以終端機打 `ctest` 會說找不到，這是正常的，直接執行上面的 .exe 就好。

## 目前的程式結構

```
src/core/
├─ Step.h/.cpp             [A] 單一步進：ON/OFF + 力度 (0~127)
├─ InstrumentTrack.h/.cpp  [A] 單一樂器音軌：名稱、.wav、音量、16 個 Step、發聲
├─ Pattern.h/.cpp          [B] 一段 16 步節奏：管理多條 InstrumentTrack、整排播放、複製
├─ Project.h/.cpp          [B] 整個專案：多個 Pattern、目前選取、BPM
└─ PlaybackEngine.h/.cpp   [B] 播放引擎：照 BPM 計時，「循環目前 Pattern / 依序播放全部」兩種模式
tests/track_tests.cpp      [A] Step / InstrumentTrack 單元測試
tests/pattern_tests.cpp    [B] Pattern 單元測試
tests/project_tests.cpp    [B] Project 單元測試
tests/playback_tests.cpp   [B] PlaybackEngine 單元測試
assets/samples/            預設音色 kick / snare / hihat / clap
```

### 分工

| 組員 A 徐偉瀞 | 組員 B 邱禹峰 |
|---|---|
| ✅ `Step`、`InstrumentTrack` | ✅ `Pattern`（管理多條 InstrumentTrack） |
| 新增 / 刪除音軌（加進 B 的 Pattern） | ✅ `Project`、播放引擎（BPM 計時） |
| 單一 Pattern 編輯畫面 | 主視窗 `main.cpp`、頂部控制列、所有 Pattern 模式 |
| 匯入 .wav（Windows 檔案總管） | `Exporter` / `JsonExporter` 存檔讀檔 |

## InstrumentTrack 使用說明（給組員 B 實作 Pattern 用）

```cpp
#include "core/InstrumentTrack.h"

std::vector<InstrumentTrack> tracks;          // Pattern 裡可以這樣存

tracks.emplace_back("Kick");                  // 建立音軌（用 emplace_back，不能複製）
InstrumentTrack& kick = tracks.back();
kick.loadWavFile("assets/samples/kick.wav");  // 成功回傳 true
kick.setVolume(80.f);                         // 0~100
kick.setStepActive(0, true);                  // 第 1 步打開
kick.toggleStep(8);                           // 切換第 9 步

// 播放引擎每走到一步，就讓每條音軌播放這一步：
for (InstrumentTrack& t : tracks) {
    t.playStep(currentStep);                  // 該步 ON 且有音色才會發聲
}
```

### 完整介面

| 函式 | 說明 |
|---|---|
| `InstrumentTrack(std::string name)` | 建立音軌 |
| `getTrackName()` / `setTrackName(name)` | 名稱 |
| `bool loadWavFile(path)` | 載入音色；失敗回傳 false，舊音色保留。路徑為 UTF-8，中文可 |
| `hasSample()` / `getWavFilePath()` | 是否已載入、檔案路徑（存檔用） |
| `setVolume(v)` / `getVolume()` | 音量 0~100，超出會被夾住 |
| `toggleStep(i)` / `setStepActive(i, on)` / `isStepActive(i)` | 步進開關，`i` 為 0~15 |
| `getStep(i)` | 取得 `Step&`，可用 `getVelocity()` / `setVelocity(0~127)` |
| `clearSteps()` / `getActiveStepCount()` | 清除全部步進 / 計算 ON 的步數 |
| `bool playStep(i)` | 播放第 `i` 步；回傳是否真的發聲（音量 = 音量 × 力度） |
| `preview()` / `stop()` | 不看步進直接試聽 / 停止 |
| `InstrumentTrack::kStepCount` | 常數 16 |

### 注意事項

- **InstrumentTrack 只能移動、不能複製**（move-only），因為 `sf::Sound` 綁定在 `sf::SoundBuffer` 的位址上。
  - 放進 `std::vector` 沒問題，請用 `emplace_back` 或 `std::move`。
  - 傳給函式請用參考：`void f(InstrumentTrack& t)`。
  - 包含它的類別（例如 Pattern）也會自動變成 move-only，這是正常的。
- `std::vector` 新增元素後，之前拿到的 `InstrumentTrack&` 可能失效，請用 index 重新取得。
- 步進 index 超出 0~15 會丟 `std::out_of_range`，方便抓出播放引擎算錯步數的 bug。
- 音色檔路徑是相對於執行檔的位置；`assets/` 會在建置後自動複製到執行檔旁邊。

## Pattern 使用說明（給組員 A 做新增 / 刪除音軌、編輯畫面用）

```cpp
#include "core/Pattern.h"

// 建立預設鼓組：Kick / Snare / Hi-Hat / Clap（步進全空）
Pattern pattern = Pattern::makeDefault("Pattern 1");

// 新增音軌（匯入 .wav 時）：
InstrumentTrack& t = pattern.addTrack("My Sound");   // 名稱留空會自動叫 "Track N"
if (!t.loadWavFile(path)) {
    pattern.removeTrack(pattern.getTrackCount() - 1);  // 載入失敗就把剛加的刪掉
}

// 刪除 / 調換順序
pattern.removeTrack(2);
pattern.moveTrack(0, 3);   // 第 1 條移到第 4 個位置

// 編輯畫面：用 index 走過每條音軌
for (int i = 0; i < pattern.getTrackCount(); ++i) {
    InstrumentTrack& track = pattern.getTrack(i);
    // ... 畫 track 的 16 格 ...
}
// 或直接 range-for
for (InstrumentTrack& track : pattern) { /* ... */ }

// 播放引擎每走一步：
int sounded = pattern.playStep(currentStep);   // 回傳這一步有幾條音軌真的發聲
```

### 完整介面

| 函式 | 說明 |
|---|---|
| `Pattern(name)` | 建立空的 Pattern（預設名稱 "Pattern 1"） |
| `getName()` / `setName(name)` | 名稱 |
| `InstrumentTrack& addTrack(name = "")` | 在最後新增一條空音軌並回傳它 |
| `removeTrack(i)` | 刪除第 `i` 條，後面的往前補 |
| `moveTrack(from, to)` | 把第 `from` 條移到第 `to` 個位置 |
| `getTrackCount()` / `getTrack(i)` | 音軌數量 / 取得第 `i` 條 |
| `begin()` / `end()` | 讓 `for (InstrumentTrack& t : pattern)` 可以用 |
| `int playStep(step)` | 每條音軌播放第 `step` 步（0~15），回傳發聲的音軌數 |
| `stopAll()` | 所有音軌停止發聲 |
| `clearAllSteps()` | 所有步進設為 OFF（音色、音量保留） |
| `Pattern duplicate(newName) const` | 複製出一份內容一樣的新 Pattern（兩份互不影響） |
| `static makeDefault(name, samplesDir)` | 預設四軌鼓組；`samplesDir` 預設 `"assets/samples"` |
| `Pattern::kStepCount` | 常數 16 |

### 注意事項

- **Pattern 也是 move-only**（因為裡面的 InstrumentTrack 不能複製）。放進 `std::vector<Pattern>` 沒問題；要複製一份請用 `duplicate()`。
- `addTrack()` 回傳的 `InstrumentTrack&` 只在下一次 `addTrack` / `removeTrack` / `moveTrack` 之前有效，之後請用 `getTrack(i)` 重新取得。
- 音軌 index 或步數超出範圍會丟 `std::out_of_range`。
- `makeDefault` 找不到音檔時不會出錯，只是那條音軌沒有音色（`hasSample()` 為 false）。

## Project 使用說明（整個專案的資料）

一個 `Project` = 好幾個 `Pattern` + 目前選取的 Pattern + BPM。**永遠至少有一個 Pattern**，所以 `getCurrentPattern()` 一定拿得到東西。

```cpp
#include "core/Project.h"

Project project;                                 // 自動建立預設鼓組的 "Pattern 1"，BPM 120
Pattern& editing = project.getCurrentPattern();  // 編輯畫面編輯的就是這個

project.setBpm(140);                  // 40~300，超出會被夾住
project.addPattern();                 // 新增預設鼓組的 "Pattern 2"，並自動選取它
project.duplicatePattern(0);          // 複製第 1 個，放在它後面，名稱 "Pattern 1 copy"，並選取
project.selectPattern(0);             // 切換到第 1 個
if (!project.removePattern(2)) { /* 只剩一個時不能刪 */ }
project.movePattern(1, 0);            // 第 2 個移到最前面（「播放全部」照這個順序播）

for (int i = 0; i < project.getPatternCount(); ++i) {   // 畫 Pattern 列表
    const bool selected = (i == project.getCurrentPatternIndex());
    // ... project.getPattern(i).getName() ...
}
```

| 函式 | 說明 |
|---|---|
| `Project(samplesDir = "assets/samples")` | 建立專案，內含一個預設鼓組的 "Pattern 1" |
| `getBpm()` / `setBpm(bpm)` | 速度，40~300（`kMinBpm` / `kMaxBpm`），預設 120 |
| `getPatternCount()` / `getPattern(i)` | Pattern 數量 / 第 `i` 個 |
| `Pattern& addPattern(name = "")` | 新增預設鼓組 Pattern 並選取；名稱留空自動取 "Pattern N"（不重複） |
| `Pattern& addPattern(Pattern p)` | 放入一個做好的 Pattern 並選取（讀檔時用） |
| `Pattern& duplicatePattern(i)` | 複製第 `i` 個放在它後面並選取，名稱「原名 copy」 |
| `bool removePattern(i)` | 刪除；只剩一個時回傳 false |
| `movePattern(from, to)` | 調整順序 |
| `getCurrentPatternIndex()` / `selectPattern(i)` / `getCurrentPattern()` | 目前選取 |
| `begin()` / `end()` | `for (Pattern& p : project)` |
| `stopAll()` | 所有聲音停止 |

- 刪除 / 移動 Pattern 時，「目前選取」會跟著同一個 Pattern 走；刪掉的是選取的那個，就改選原位置的下一個（或最後一個）。
- `addPattern` / `duplicatePattern` 回傳的 `Pattern&`，在下一次新增 / 刪除 / 移動 Pattern 之前有效。

## PlaybackEngine 使用說明（播放引擎）

一格的時間 = **60 ÷ BPM ÷ 4 秒**（16 格 = 4 拍 = 一小節）。120 BPM 時一格 0.125 秒。

引擎不開執行緒：**主迴圈每個畫面呼叫一次 `update(經過秒數)`**，引擎自己判斷時間到了沒、該播哪一格。

```cpp
#include "core/PlaybackEngine.h"

Project        project;
PlaybackEngine engine(project);   // project 必須比 engine 活得久（兩個都放在 main 裡）
sf::Clock      clock;

while (window.isOpen()) {
    // ... 處理事件；例如按空白鍵 → engine.togglePlay(); ...

    const sf::Time dt = clock.restart();
    engine.update(dt.asSeconds());           // ← 每個畫面一次

    // ... 畫 GUI ...
    // 正在播的那一格要亮起來：
    //   engine.isPlaying() && patternIndex == engine.getPlayingPatternIndex()
    //                      && step == engine.getCurrentStep()
}
```

| 函式 | 說明 |
|---|---|
| `PlaybackEngine(project)` | 建立引擎 |
| `play()` / `stop()` / `togglePlay()` / `isPlaying()` | 播放控制。`play()` 從第 0 格開始並立刻播出第 0 格；`stop()` 停止所有聲音並歸零 |
| `setMode(mode)` / `getMode()` | `Mode::LoopPattern`：循環目前選取的 Pattern（播放中切換選取會跟著換）<br>`Mode::PlayAll`：從第 1 個 Pattern 開始依序播放全部，播完回到第 1 個 |
| `int update(seconds)` | 主迴圈每個畫面呼叫；回傳這次走了幾格 |
| `getCurrentStep()` | 目前播到第幾格（0~15），給 GUI 亮燈用 |
| `getPlayingPatternIndex()` | 正在播哪一個 Pattern |
| `getLastSoundedTrackCount()` | 最近一格有幾條音軌發聲 |
| `static stepDurationSeconds(bpm)` | 某個 BPM 下一格的秒數 |

- 播放中改 BPM、切換模式、切換選取都會從下一格開始生效，不用重新播放。
- 程式卡住很久（例如拖動視窗）時，引擎會直接跳到正確的格子，只播最後一格，不會一口氣補播一堆聲音。
- 計時精準度取決於畫面更新率：60 FPS 時每格最多差約 16 毫秒，鼓機使用上聽不太出來。
