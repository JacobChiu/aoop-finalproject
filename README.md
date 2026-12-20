# 16-Step Drum Machine & Pattern Manager

[![Windows build & tests](https://github.com/JacobChiu/aoop-finalproject/actions/workflows/windows.yml/badge.svg)](https://github.com/JacobChiu/aoop-finalproject/actions/workflows/windows.yml)

AOOP 期末專題 — 113511166 徐偉瀞（組員 A）、112511121 邱禹峰（組員 B）

C++17 · SFML 3.0.2 · Dear ImGui 1.91.1 · ImGui-SFML 3.0 · nlohmann/json 3.12.0

一台照真正鼓機（Roland TR、Akai MPC、Elektron）設計的 16 步進鼓機：做節奏、寫旋律、編成一首歌、匯出。

| 做節奏 | 聲音 | 寫旋律、編曲 | 現場演奏 | 存檔與匯出 |
|---|---|---|---|---|
| 16 格步進、力度 | 內建 808 / 909 / Lo-fi 鼓組 | 旋律音軌 + 鋼琴捲軸 | 4×4 鍵盤打擊墊 | 專案檔 .json |
| Swing | 每軌 Tune / Decay / Pan 旋鈕 | 多個 Pattern、複製 | 即時錄音（自動對齊） | 匯出 MIDI (.mid) |
| 機率格、Ratchet 連打 | Choke（hi-hat 互切） | 歌曲（Song）編排 | Mute / Solo | 匯出音檔 (.wav) |
| Euclidean 節奏產生器、風格範本 | 匯入自己的 .wav | 循環 / 全部 / 歌曲三種播放 | 節拍器、Tap tempo | 復原 / 重做、未存檔提醒 |

介面預設中文，可切換英文；外觀參考 Roland TR-808 / TR-8S、Akai MPC、Elektron、Maschine 設計（見下方「介面設計」）。

**文件**
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) —— 分層、UML 類別圖、播放流程、用到的物件導向觀念
- [docs/PROCESS.md](docs/PROCESS.md) —— 分工、時間軸、怎麼測試、AI 的角色
- [docs/DEMO.md](docs/DEMO.md) —— 上台 3 分半 demo 腳本（附備案歌曲 `assets/examples/demo-song.json`）
- 下面是建置方式與各個類別的使用說明

## 建置與執行（Windows + VS Code）

第三方函式庫由 CMake 在第一次設定時自動下載，**不需要手動安裝 SFML / ImGui / JSON 函式庫**。

需要：Visual Studio 2022 或 Build Tools 2022（勾選「使用 C++ 的桌面開發」）、VS Code 的 **CMake Tools** 擴充。

1. VS Code 開啟 repo 資料夾。
2. `Ctrl+Shift+P` → **CMake: Select a Kit** → 選 **Visual Studio … 2022 Release - amd64**。
3. 等 CMake 跑完（第一次要下載，約 1~3 分鐘）。
4. 狀態列 **Build** 旁邊的建置目標選 **`all`**（才會把主程式和所有測試一起編），再按 **Build**。
5. 執行主程式：終端機輸入 `.\build\bin\Debug\DrumMachine.exe`，或狀態列的執行目標選 `DrumMachine` 再按 ▶。

> 剛 pull 到新的 `.cpp` 檔（尤其是第一次出現 `src/main.cpp`）時，先 `Ctrl+Shift+P` → **CMake: Configure** 再 Build。

### 新增檔案不用改 CMakeLists.txt

CMake 會自動收集以下位置的 `.cpp`：

| 位置 | 編進 |
|---|---|
| `src/core/`、`src/export/` | `drum_core` 函式庫（不含 GUI） |
| `src/main.cpp`、`src/gui/`、`src/app/`、`src/platform/` | `DrumMachine` 主程式 |
| `tests/*.cpp` | 每個檔案各自是一個測試程式 |

`DrumMachine` 只有在 `src/main.cpp` 存在時才會建立。**第一次新增 `main.cpp` 後，請執行一次 `CMake: Configure`**（`Ctrl+Shift+P`）。

### 單元測試

共有 24 個測試程式（`tests/*.cpp`，每個檔案自動變成一個程式），約 3,450 個檢查。
Build 完之後在 VS Code 終端機（PowerShell）可以一行全部跑完，每個最後都應該顯示 `0 failure(s)`：

```powershell
Get-ChildItem .\build\bin\Debug\*_tests.exe | ForEach-Object { Write-Host "== $($_.Name)"; & $_.FullName | Select-Object -Last 1 }
```

或是單獨跑一個，例如 `.\build\bin\Debug\pattern_tests.exe`。

如果電腦有另外安裝 CMake（終端機打得出 `ctest`），也可以一次跑全部：

```bat
ctest --test-dir build -C Debug --output-on-failure
```

> VS Code 預設用的是 Visual Studio 內建的 CMake，它沒有加進 PATH，所以終端機打 `ctest` 會說找不到，這是正常的，直接執行上面的 .exe 就好。

## 自動測試與下載（GitHub Actions）

每次 push 到 main，GitHub 會自動開一台 Windows 電腦（`.github/workflows/windows.yml`）：

1. **Build (Debug) and run unit tests**：用 Visual Studio 編譯整個專案（含主程式），跑全部單元測試。
2. **Package the app (Release)**：編出 Release 版 `DrumMachine.exe`（C++ 執行階段靜態連結），連同 `assets/` 打包。

- 結果看 README 最上面的徽章，或 repo 的 **Actions** 分頁（綠勾 = 全部通過，紅叉 = 有錯，點進去看哪一步）。
- **不用自己編譯就能下載程式**：[下載 DrumMachine-windows.zip](https://github.com/JacobChiu/aoop-finalproject/releases/download/latest/DrumMachine-windows.zip)（Releases 頁面的「latest」，每次推到 main 自動更新，不用登入、不會過期）。解壓縮後執行 `DrumMachine.exe`，`assets` 資料夾要跟 exe 放在一起；Windows 跳出藍色警告時點「其他資訊 → 仍要執行」。

## 目前的程式結構

```
src/core/
├─ Step.h/.cpp             [A] 單一步進：ON/OFF + 力度 (0~127)
├─ InstrumentTrack.h/.cpp  [A] 單一樂器音軌：名稱、.wav、音量、16 個 Step、發聲
├─ Arrangement.h/.cpp      [A] 歌曲排序：第幾小節播哪個 Pattern（Song 模式用）
├─ SampleSlicer.h/.cpp     [A] 切取樣：載入較長的 .wav、切點、輸出每一段成為鼓音軌
├─ Pattern.h/.cpp          [B] 一段 16 步節奏：管理多條 InstrumentTrack、整排播放、複製
├─ Project.h/.cpp          [B] 整個專案：多個 Pattern、目前選取、BPM
├─ PlaybackEngine.h/.cpp   [B] 播放引擎：照 BPM 計時，「循環目前 Pattern / 依序播放全部 / Song」三種模式
├─ DrumPads.h/.cpp         [B] 鍵盤打擊墊 + 即時錄音（敲下去馬上響，錄進去對齊 1/16、1/8 或 1/4）
├─ Metronome.h/.cpp        [B] 節拍器：每拍一聲，第 1 拍重音
├─ TapTempo.h/.cpp         [B] 跟著按鍵算 BPM
├─ Euclidean.h/.cpp        [B] Euclidean 節奏產生器：k 下平均分散在 16 格
├─ Kit.h/.cpp              [B] 內建鼓組：讀每套鼓組的 kit.json、16 種角色、依音檔認出音軌的角色
├─ Settings.h/.cpp         [B] 使用者設定（介面大小、語言），存在 %APPDATA%
├─ Filter.h/.cpp           [B] 每軌濾波器（RBJ biquad，現場播放和 WAV 匯出共用）
├─ Instruments.h/.cpp      [B] 內建旋律樂器：讀 instruments.json（名稱、分類、音高、GM 音色）
├─ Templates.h/.cpp        [B] 風格範本：節奏 + 該風格的鼓組 + 旋律音軌（808 低音、和弦…）
├─ UndoHistory.h/.cpp      [B] 復原 / 重做 / 有沒有沒存的修改（整個專案的快照）
└─ Lang.h/.cpp             [B] 中文 / English 介面：tr() 與翻譯表
src/main.cpp               [B] 程式進入點：建立 App 並執行
src/app/
└─ App.h/.cpp              [B] SFML 視窗 + 主迴圈：事件（空白鍵播放）、呼叫播放引擎、畫畫面
src/gui/                   （只用 ImGui，不碰 SFML）
├─ Theme.h/.cpp            [B] 設計系統：一組 8 色、808 四色、三種圓角、字型
├─ Widgets.h/.cpp          [B] 鼓機外觀的元件：鍵帽按鈕、LED 開關、旋鈕、步進格子、LCD、面板標題
├─ MainScreen.h/.cpp       [B] 主畫面版面：上方控制列 + 左邊 Pattern 列表 + 右邊編輯區
├─ TopBar.h/.cpp           [B] 頂部控制列：播放鍵、LCD、BPM / Swing 旋鈕、TAP、節拍器、播放模式
├─ PatternListPanel.h/.cpp [B] 所有 Pattern：列表、新增、複製、刪除、排序、改名
├─ ArrangementPanel.h/.cpp [A] 編曲列：排列 Pattern 成一首歌（拖曳、右鍵刪除）
├─ SlicerWindow.h/.cpp     [A] 切取樣視窗：波形、拖曳切點、試聽、加成音軌
├─ PadPanel.h/.cpp         [B] 左下角 4×4 打擊墊 + Rec 錄音開關
└─ PatternEditorPanel.h/.cpp [A] 單一 Pattern 編輯畫面：音軌、旋鈕、16 格 + 力度 / 機率 / 連打、新增 / 刪除 / 移動音軌
src/export/
├─ Exporter.h/.cpp         [B] 抽象類別：「把 Project 寫成某種檔案格式」的共同介面
├─ JsonExporter.h/.cpp     [B] 繼承 Exporter：存成 .json，也能讀回來
├─ MidiExporter.h/.cpp     [B] 繼承 Exporter：匯出標準 MIDI 檔（.mid）
├─ WavExporter.h/.cpp      [B] 繼承 Exporter：離線混音成 .wav
└─ SampleCollector.h/.cpp  [B] 存檔時把匯入的 .wav 收進「專案名稱_sounds」資料夾
src/platform/
├─ Paths.h/.cpp            [B] 找到執行檔旁邊的 assets/（不管從哪裡執行都找得到音檔）
├─ FileDialog.h/.cpp       [B] Windows 開啟舊檔 / 另存新檔視窗
├─ Display.h/.cpp          [B] DPI aware、讀 Windows 的縮放比例、設定檔位置
└─ WavPicker.h/.cpp        [A] 匯入 .wav 用的檔案視窗（包裝 FileDialog，自動找主視窗當父視窗）
tests/track_tests.cpp      [A] Step / InstrumentTrack 單元測試
tests/melody_tests.cpp     [A] 旋律音軌單元測試（音符、發聲、複製、存檔）
tests/arrangement_tests.cpp [A] 歌曲排序單元測試（含對真正的 Project 做 600 次隨機操作）
tests/pattern_switch_tests.cpp [A] Play all 獨立播放開關（Pattern、存檔、播放引擎）
tests/track_sound_tests.cpp [A] 音色設定在移動 / 複製後保留、旋律音符 release、Step 選項
tests/slicer_tests.cpp     [A] 切取樣（切點、淡入淡出、輸出 .wav、加成音軌）
tests/pattern_tests.cpp    [B] Pattern 單元測試
tests/project_tests.cpp    [B] Project 單元測試
tests/playback_tests.cpp   [B] PlaybackEngine 單元測試
tests/exporter_tests.cpp   [B] Exporter / JsonExporter 單元測試
tests/pads_tests.cpp       [B] DrumPads 單元測試（按鍵對應、錄音對齊）
tests/history_tests.cpp    [B] UndoHistory 單元測試（含快照讀回來完全一樣）
tests/lang_tests.cpp       [B] Lang 單元測試
tests/tempo_tests.cpp      [B] Metronome / TapTempo / Swing 單元測試
tests/midi_tests.cpp       [B] MidiExporter 單元測試（用小小的 MIDI 讀取器讀回來比對每個音符）
tests/wav_tests.cpp        [B] WavExporter 單元測試（和原本的音檔一個取樣點一個取樣點比對）
tests/sound_tests.cpp      [B] Tune / Decay / Pan / Choke / Ratchet 單元測試（WAV 逐個取樣點比對）
tests/kit_tests.cpp        [B] 內建鼓組單元測試
tests/instrument_tests.cpp [B] 內建旋律樂器單元測試
tests/filter_tests.cpp     [B] 濾波器單元測試
tests/settings_tests.cpp   [B] 使用者設定單元測試
tests/template_tests.cpp   [B] 風格範本單元測試
tests/collect_tests.cpp    [B] SampleCollector 單元測試（存檔 → 搬走整個資料夾 → 再打開）
tests/euclid_tests.cpp     [B] Euclidean 單元測試（每一種打擊數都「最平均」）
assets/samples/            預設音色 kick / snare / hihat / clap；旋律音色 bass（C3）/ guitar（C4）
assets/samples/instruments/ 內建旋律樂器：instruments.json + 音檔
tools/make_instruments.py  [B] 產生旋律樂器的音檔（下載公開授權的錄音、量音高、修到準）和 instruments.json
assets/samples/kits/<id>/  內建鼓組：kit.json（名稱、年份、介紹、來源、授權、聲音清單）+ 音檔
tools/audio.py             [B] 產生音檔的共用小工具（讀寫 wav、剪空白、濾波、降精度）
tools/make_kits.py         [B] 用 NumPy / SciPy 合成的鼓組（808、909、Trap、House、Amapiano、Phonk，可重新產生）
tools/import_kits.py       [B] 下載公開授權的真實錄音、整理成鼓組（Rhythm King、CR-78、LinnDrum、TR-505、原聲鼓、SP-1200 風格、Lo-fi）
```

### 分工

| 組員 A 徐偉瀞 | 組員 B 邱禹峰 |
|---|---|
| ✅ `Step`、`InstrumentTrack` | ✅ `Pattern`（管理多條 InstrumentTrack） |
| ✅ 新增 / 刪除 / 移動音軌（編輯畫面，使用 B 的 `Pattern` 介面） | ✅ `Project`、播放引擎（BPM 計時） |
| ✅ 單一 Pattern 編輯畫面（`src/gui/PatternEditorPanel`，見下方「Pattern 編輯畫面」） | ✅ 主視窗 `main.cpp`、頂部控制列、所有 Pattern 模式 |
| ✅ 匯入 .wav（Windows 檔案總管，`src/platform/WavPicker`） | ✅ `Exporter` / `JsonExporter` 存檔讀檔 |
| ✅ 旋律音軌 + piano roll（擴充 `InstrumentTrack`，見下方「旋律音軌與 piano roll」） | |
| ✅ 歌曲排序資料 `Arrangement` + 編曲列 `ArrangementPanel` | ✅ Song 模式：接進 Project、播放引擎、頂部列、主畫面、存檔（見下方「歌曲排序」） |
| ✅ Play all 的獨立播放開關（Pattern 開關、播放引擎跳過、列表勾選框、存檔） | |
| ✅ 切取樣（Sample slicer）：把一段 loop 切成好幾條鼓音軌 | |

## 主程式畫面（DrumMachine）

```
┌ 檔案  編輯  鼓組  語言 Language ────────────────────────────────────────────────────────────────┐
│ (▶)  ┌ LCD ─────────────────────────────┐ (BPM) (SWING) [• TAP  ] ┌────────────────────────────┐ │
│      │ 120 BPM   BAR 02/05   SONG        │               [• 節拍器] │ •循環 Pattern  •全部  •歌曲 │ │
│      │ SW 58%    STEP 05/16  Pattern 1   │                          └────────────────────────────┘ │
│      │ ▮▯▯▯ ▯▯▯▯ ▯▯▯▯ ▯▯▯▯               │                                                          │
├ ▍Pattern 列表 ───────────┬ ▍歌曲                          5 小節 - 點小節：換成選取的 Pattern …  ┤
│ [+新增] [⧉複製] [🗑刪除]  │ ▔1 Pattern 1 ▔2 Pattern 1 ▔3 Chorus …              [+加入小節] [清空] │
│ [▲上移]   [▼下移]         ├ ▍Pattern 編輯 · Pattern 1             4 條音軌 - 左鍵點格子：開 / 關 … ┤
│ ■ Pattern 1          12  │ 音軌                VOL TUNE DECAY PAN   1 2 3 4  5 6 7 8  9 … 16     │
│ ■ Chorus              0  │ ▌🔈[Kick    ][M][S]  ◔   ◔    ◔    ◔    ■ □ ■ ■  □ ■ ■ □  …       [⋯] │
│ 選取的 Pattern           │ ▌🔈[Snare   ][M][S]  ◔   ◔    ◔    ◔    □ □ □ □  ■ □ □ □  …       [⋯] │
│ [Pattern 1          ]    │ ▌🔈[Hi-Hat  ][M][S]  ◔   ◔    ◔    ◔    ■ □ ◩ □  ■ □ ◩ □  … ■⋯    [⋯] │
├ ▍打擊墊   按鍵 1-4 Q-R … ┤   ◩ = 機率格　■⋯ = 連打（幾個點就是幾下）                             │
│ [•        錄音         ] │                                                                       │
│ [1 Kick][2 Snare][3 Hat]…│ [+新增音軌] [從 .wav 新增音軌…] [♪新增旋律音軌] [🗑清除所有格子]       │
└──────────────────────────┴───────────────────────────────────────────────────────────────────────┘
```

| 操作 | 說明 |
|---|---|
| **File → New project**（Ctrl+N） | 開新專案 |
| **File → Open...**（Ctrl+O） | 開啟 `.json` 專案檔 |
| **File → Save**（Ctrl+S） | 存檔；還沒存過的話會先問要存在哪裡 |
| **File → Save as...**（Ctrl+Shift+S） | 另存新檔 |
| **File → Export MIDI / Export audio** | 匯出 .mid / .wav（見下方「匯出 MIDI / 音檔」） |
| **Edit → Undo**（Ctrl+Z） | 復原上一個修改（最多 100 步）：點格子、改音量、排歌曲、錄音……全部都可以 |
| **Edit → Redo**（Ctrl+Y 或 Ctrl+Shift+Z） | 重做 |
| **鼓組** 選單 | 鼓組照年代分組（1970 年代、1980 年代…最後是原聲），右邊是廠牌和年份，滑過去看介紹。選一套，目前的 Pattern 就換成它的**完整組成**：原本的聲音換掉（步驟不動）、缺的聲音補上、新鼓組沒有又是空的音軌刪掉，再照鼓組的順序排好。子選單「每個 Pattern 只換聲音」保留原本的做法。播放中不能換，換完可以 Ctrl+Z |
| **▶ / ■**、鍵盤 **空白鍵** | 播放 / 停止（在輸入框打字時空白鍵不會觸發）。播放中按鍵外圈會跟著拍子亮 |
| **BPM**、**SWING** 旋鈕 | 上下拖曳改值，按住 Shift 微調，雙擊回到預設（BPM 120、Swing 50%） |
| **TAP**、鍵盤 **T** | 跟著音樂按幾下，自動算出 BPM；TAP 上的燈會照目前的 BPM 一直閃 |
| **節拍器（Click）**、**Swing** | 見下方「專業鼓機功能」 |
| **Rec**（Ctrl+R）、鍵盤 1~4 / Q~R / A~F / Z~V | 打擊墊與即時錄音，見下方「打擊墊與即時錄音」 |
| **Loop pattern** | 一直循環「目前選取」的 Pattern；播放中點別的 Pattern 會立刻換過去 |
| **Play all** | 從列表第一個 Pattern 開始依序播放，播完回到第一個（列表順序 = 播放順序）；只播列表裡**有打勾**的 Pattern |
| **Song** | 照編曲列（歌曲）一小節一小節播，播完回到第一小節；歌曲還沒有小節時是灰色的。播放中右上角多顯示「Bar 2/5」 |
| LCD | BPM、Swing、第幾小節（Song 模式）、第幾格、播放狀態、正在播的 Pattern，最下面 16 個小燈 |
| **New** | 新增一個預設鼓組（Kick / Snare / Hi-Hat / Clap）的 Pattern |
| **Copy** | 複製選取的 Pattern（格子、音色、音量都一樣），放在它下面 |
| **Delete** | 刪除選取的 Pattern（會先跳出確認視窗）；只剩一個時不能刪 |
| **Move up / Move down** | 調整順序（影響 Play all 的播放順序） |
| 列表中的 ▶ | 正在播放的 Pattern |
| 列表中的勾選框 | 獨立播放開關：打勾的 Pattern 才會在 Play all 時播，沒勾的名稱變暗；播放中也能切換（下一小節生效）。全部都沒勾時改播目前選取的 Pattern。Loop pattern 和 Song 模式不受影響 |
| Selected pattern 輸入框 | 改名；清空的話會自動變成 "Untitled" |
| 編輯區 | 見下方「Pattern 編輯畫面」 |

- **中文 / English**：預設中文，選單「語言 Language」隨時切換。字型是 Segoe UI 再合併微軟正黑體，Pattern、音軌名稱也可以打中文。
  - 寫新的介面文字時一律寫英文並包 `tr("...")`，再到 `src/core/Lang.cpp` 的翻譯表加一行中文；沒加的話會顯示英文，不會壞掉。
  - 給 `ImGui::Text` 這類 printf 格式的函式時寫 `ImGui::Text("%s", tr("..."))`；有參數的格式字串可以直接 `ImGui::Text(tr("%d tracks"), n)`（翻譯保留一樣的 `%d`）。
- 畫面更新率設在 120 FPS（`src/app/App.cpp`），播放引擎計時誤差每格最多約 8 毫秒。
- **沒存檔提醒**：有沒存的修改時，視窗標題後面會有 `*`；這時開新專案、開檔、離開（或按視窗的 X）會先問「Save / Don't save / Cancel」。
- **復原怎麼做的**：`UndoHistory`（`src/core/`）在每次操作結束後，把整個專案存成一份 JSON 文字（跟存檔同一個格式，但不含「選取哪個 Pattern」），復原就是讀回上一份。所以任何修改都自動能復原，不用每個功能各寫一次。拖曳滑桿、打字的途中不記，放開 / 打完才算一步。

## 打擊墊與即時錄音（DrumPads，組員 B）

左下角是 MPC 風格的 4×4 打擊墊，用鍵盤敲：

```
[1] [2] [3] [4]      ← 第 1~4 條鼓音軌
[Q] [W] [E] [R]      ← 第 5~8 條
[A] [S] [D] [F]      ← 第 9~12 條
[Z] [X] [C] [V]      ← 第 13~16 條
```

| 操作 | 說明 |
|---|---|
| 按鍵 / 用滑鼠點打擊墊 | 播放那條鼓音軌（旋律音軌不算在打擊墊裡） |
| **Rec**（Ctrl+R） | 錄音開關。打開而且正在播放時，敲的節奏會寫進「正在播的 Pattern」 |
| **1/16 · 1/8 · 1/4** | 錄音對齊的格線：1/16 = 每一格、1/8 = 每兩格、1/4 = 只錄在拍子上（第 1、5、9、13 格）。格線越粗，敲早一點、晚一點越不容易錄到隔壁格 |

- **敲下去馬上響**：不管錄進哪一格，聲音都在敲的當下發出，手感跟著手。只有「錄進去的位置」會對齊到最近的格線（和 MPC 的 Timing Correct、SP-404 的 Quantize 一樣）。
- **不會連響兩下**：如果錄進的是「還沒播到」的格子（敲得稍微早），`Pattern::skipNextHit()` 讓播放引擎播到那一格時這條音軌跳過一次；下一圈開始照常響。跳過只在那幾格內有效，換 Pattern 或停止就作廢。
- 打擊墊敲下去會亮一下；播放中，這一格有打開的音軌也會跟著拍子亮。
- 正在輸入文字（例如改名稱）時，按鍵是打字，不會敲打擊墊。按住不放只算敲一次。

## 專業鼓機功能（組員 B）

照真正鼓機（Roland TR、Elektron、MPC）常見的功能做，全部都會存進專案檔、可以 Ctrl+Z 復原。

| 功能 | 在哪裡 | 說明 |
|---|---|---|
| **Swing** | 上方控制列 | 50% = 平均；往右拉，每拍裡第 2、4 個十六分音符會往後延，節奏變得「搖擺」（MPC 的經典手感），最多 75% |
| **Mute / Solo** | 每條音軌名稱旁的 **M** / **S** | M = 這軌靜音；S = 只聽有按 S 的音軌（可以按好幾軌）。播放中也可以按，現場一軌一軌疊上去 |
| **節拍器** | 上方「節拍器」按鈕 | 播放時每拍響一聲，第 1 拍比較高 |
| **Tap tempo** | 上方「Tap」按鈕，或鍵盤 **T** | 跟著音樂按幾下，用最近 5 下的間隔算出 BPM；停超過 2 秒重新開始算 |
| **機率格** | 右鍵格子 →「機率」 | Elektron 風格：這一格每次播到只有幾 % 的機會響，格子右上角會有小三角形。讓循環的鼓聽起來不死板（例如 hi-hat 加幾個 50% 的格子） |
| **Euclidean 節奏** | 右鍵鼓音軌的**名稱** | 選「打幾下」，程式把它們盡量平均分散在 16 格；「旋轉」換起點。邊播邊拉滑桿就能聽 |
| **Tune / Decay / Pan** | 每條音軌的 **TUNE / DECAY / PAN** 旋鈕 | TR-808 每軌都有的旋鈕：變調 ±12 半音、聲音長度（後半段淡出，不會「喀」一聲）、左右聲道 |
| **Ratchet 連打** | 右鍵格子 →「連打」x1~x4 | 一格平均連打 2~4 下（hi-hat 滾奏、鼓花），格子底部的小點數 = 幾下。只有第一下真的響了（機率骰中）才會連打 |
| **Choke 互切** | 每列最右邊的「⋯」→「Choke 互切」 | 同一組的音軌互相切斷：打 closed hat 會切掉正在響的 open hat，和真的鼓機一樣 |
| **介面大小** | 上方「顯示」選單 | 自動（跟著 Windows 的縮放比例）或 100% / 125% / 150% / 175% / 200%。畫面一律用螢幕真正的像素畫，所以放大也是清楚的，不會像被 Windows 放大的程式那樣糊糊的。選了馬上生效，關掉程式也會記住（語言也一起記住）。螢幕太矮放不下時（例如 1920×1080 筆電設 150%），「自動」會縮成放得下的大小（選單上會寫用了多少）；視窗變矮時打擊墊先縮小，Pattern 列表至少看得到 3 個 |
| **每軌濾波器** | 每條音軌的 FILTER 旋鈕 | 像 DJ 混音器的濾波旋鈕：往左低通（越轉越悶，最多只剩 150 Hz 以下）、往右高通（越轉越薄，最多只剩 4 kHz 以上），中間是關。播放中轉也聽得到，做 build-up 很好用；WAV 匯出聽起來一樣 |
| **條件觸發** | 右鍵格子 →「條件」 | Elektron 的 trig condition：A:B = 這個 Pattern 每播 B 次，只有第 A 次響。1:2 = 單數次、2:2 = 雙數次、4:4 = 每 4 次的最後一次（做過門）。格子左上角會寫「1:2」。現場播放、WAV、MIDI 匯出都照同一個規則，存檔也會記住 |
| **Pattern 排隊** | 上方「小節結束才換」（預設打開） | 循環播放時點別的 Pattern，會等這一小節播完才換過去，節奏不會被切斷；排隊中的 Pattern 在列表裡是閃爍的空心三角形。Elektron、TR-8S 換 pattern 都是這樣。關掉就是下一格馬上換 |
| **整排移動、複製貼上** | 音軌最右邊的「⋯」選單 | 整排往左 / 右移一格（超出的從另一頭繞回來，力度、機率、連打跟著走），複製一條音軌的格子貼到另一條（像 TR-8S 的 SHIFT、COPY）。旋律音軌移動 / 複製的是音符 |
| **風格範本** | 「風格範本」選單 | 一鍵新增一個寫好經典節奏的 Pattern：House、Boom bap、Trap（hi-hat 用連打做滾奏）、Reggaeton（dembow）、Disco、Funk、Techno、UK Garage、Drum & Bass、Afrobeats、Amapiano、Lo-fi hip-hop、Synthwave、Rock、Phonk（一共 15 個），並設定該風格的 BPM 和 Swing。每個風格用自己的鼓組（Boom bap = SP-1200 風格、Trap = Trap 鼓組…，選單右邊有寫），取消勾選「用每個風格自己的鼓組」就用上一次選的鼓組。有些範本附旋律音軌（Trap 的 808 低音、Disco 的八度貝斯、Funk 的 Clavi、Techno 的 acid 低音、UK Garage 的和弦打擊、Amapiano 的 log drum、Lo-fi 的 Rhodes 和弦、Synthwave 的貝斯和 Pad、Phonk 的 cowbell 旋律）。原本的 Pattern 不會被動到 |
| **內建鼓組** | 「鼓組」選單 | 選一套鼓組，目前的 Pattern 就變成那台鼓機的完整組成（例如 808 的 15 個聲音），打擊墊 1 = Kick。有音符的音軌一定保留；自己匯入的音色不會被動到；Open Hat 自動和 Hi-Hat 互切 |

### 這些功能怎麼做的

- **Swing**：`PlaybackEngine::swungStepDuration()` 讓每兩格一組，前一格變長、後一格變短，兩格加起來的時間不變，所以 BPM 不會被影響。
- **Mute / Solo**：`InstrumentTrack` 多兩個旗標（組員 A 的類別，只加欄位），`Pattern::playStep()` 決定誰可以發聲：只要有一軌 Solo，就只播 Solo 的軌；Mute 的軌永遠不播。
- **機率格**：`Step` 多一個 `probability`（0~100，預設 100，組員 A 的類別，只加欄位）。`Pattern::playStep()` 在鼓音軌打開的格子「擲骰子」；100% 不擲骰，所以舊專案聽起來完全一樣。測試用 `Pattern::setRandomSeed()` 固定種子，結果才能重現。旋律音軌不受影響。
- **Euclidean**：第 i 格要打，若且唯若 `(i × k) mod 16 < k`（和 Bresenham 畫直線同一個概念）。測試檢查 k = 1~16 時，相鄰兩下的間隔最多只差 1 格。8 格打 3 下就是古巴的 tresillo，16 格打 4 下就是四拍大鼓。
- **節拍器**：`Metronome` 由播放引擎在每一格呼叫 `onStep()`，第 0、4、8、12 格發聲；音檔是 `assets/samples/metronome_hi.wav` / `metronome_lo.wav`。
- **Tune / Decay / Pan**：`InstrumentTrack` 多四個欄位（含 choke group）。Decay 的淡出曲線寫成一個函式 `InstrumentTrack::decayEnvelope()`：現場播放每一幀用它調音量，WAV 匯出也用它算每個取樣點，所以兩邊聽起來一樣。
- **Ratchet**：`Step` 多一個 `ratchet`（1~4）。播放引擎每一幀算出「這一格走到哪裡（0~1）」，呼叫 `Pattern::playRatchetHits(step, 從, 到)` 補上 1/n、2/n… 位置的連打；一次跳過整格也不會漏。
- **Choke**：規則只寫在 `Pattern::chokeTargets()`，播放、打擊墊、WAV 匯出都用它。
- **內建鼓組**：每套鼓組是 `assets/samples/kits/<id>/` 一個資料夾，裡面一個 `kit.json`（名稱、廠牌、年份、介紹、來源、授權、有哪些聲音）和幾個 .wav。程式啟動時讀所有 `kit.json`（`kit::loadCatalog()`），所以加一套鼓組只要放一個資料夾，不用改程式。
  - 聲音的「角色」有 16 種：Kick、Snare、Rim、Clap、Hi-Hat、Open Hat、Crash、Ride、Low / Mid / High Tom、Cowbell、Hi / Low Conga、Shaker、Clave。換鼓組就是同一個角色換成新鼓組的聲音。
  - 一條音軌是什麼角色，**看它載入的音檔**（`kit::roleOfTrack()`）：是內建鼓組的音檔就查 `kit.json`，所以音軌改了名字也認得；使用者自己匯入的音檔不屬於任何角色，換鼓組時不會被動到；還沒有音檔的音軌才看名字猜。原本只看名字，在叫「Kick」的音軌上匯入自己的音檔，換鼓組時會被蓋掉。
  - 808 / 909 用 `tools/make_kits.py` 合成（頻率見下表），沒有版權問題、可以重新產生。

### 內建鼓組一覽

鼓組選單照年份排。真實錄音只用標明公開授權的（Public Domain / CC0）；找不到可靠授權的（例如網路上流傳的 808 / 909 取樣）就自己合成。

| 鼓組 | 年份 | 聲音 | 怎麼來的 | 授權 |
|---|---|---|---|---|
| 預設 | — | 4 | 專案一開始的四個聲音 | 原創 |
| Maestro Rhythm King MRK-2 | 1971 | 9 | 真機錄音（[oramics/sampled](https://github.com/oramics/sampled/tree/master/DM/MRK-2)） | Public Domain |
| Roland CR-78 | 1978 | 10 | 真機錄音（oramics/sampled DM/CR-78） | Public Domain |
| Roland TR-808 | 1980 | 15 | 照 Service Notes 的頻率合成（`make_kits.py`） | 原創 |
| LinnDrum | 1982 | 15 | 真機錄音（oramics/sampled DM/LM-2） | Public Domain |
| Roland TR-909 | 1983 | 11 | 合成，hi-hat / 銅鈸降成 6-bit | 原創 |
| Roland TR-505 | 1986 | 14 | 真機錄音（oramics/sampled DM/TR-505） | Public Domain |
| SP-1200 風格 | 1987 | 16 | 原聲鼓 → 12-bit、26.04 kHz、drop-sample（不是 E-mu 的音色，是模仿它的「髒」） | CC0 |
| Lo-fi | 2016 | 9 | 原聲鼓 → 22.05 kHz、10-bit、飽和、4.5 kHz 低通，像舊卡帶 | CC0 |
| Trap | 2010 年代 | 8 | 合成：清脆的拍手、很緊的 hi-hat、短而有力的大鼓。長長的 808 低音放在旋律軌（有音高才能跟調） | 原創 |
| Modern House | 2010 年代 | 10 | 合成：短而厚的大鼓、有空間感的拍手、沙鈴、邦哥 | 原創 |
| Amapiano | 2020 年代 | 10 | 合成：圓潤的大鼓、很多沙鈴和木頭聲。招牌的 log drum 是有音高的低音，放在旋律軌 | 原創 |
| Phonk | 2020 年代 | 7 | 合成：破音的 808 大鼓、推到很髒的 808 cowbell | 原創 |
| 原聲鼓 Studio Drums | — | 16 | 真的爵士鼓錄音（[Versilian Community Sample Library](https://github.com/sgossner/VCSL)）。VCSL 只有高、低兩顆 Tom，中 Tom 用低的升 4 個半音 | CC0 |

近代的四套沒有「原廠」，年份代表那個風格流行起來的時間，聲音照各風格的常見做法：Amapiano 的 log drum 是有音高的打擊低音，來自 FL Studio 合成器 Fruity DX10 的「Log Drum」音色，由 MDU aka TRP 帶紅（[Mixmag](https://mixmag.net/feature/amapiano-second-wave-black-south-africa-culture-innovation-townships)、[Wikipedia](https://en.wikipedia.org/wiki/Amapiano)）；Phonk 的招牌是破音的 808 cowbell，drift phonk 甚至拿它當旋律（[Wikipedia](https://en.wikipedia.org/wiki/Phonk)、[Native Instruments](https://blog.native-instruments.com/phonk-music/)）。

年份：MRK-2 1971 年（[Reverb](https://reverb.com/news/gear-tribute-the-maestro-rhythm-king-mrk2-sly-stones-favorite-drum-machine)）、CR-78 1978 年（[Roland](https://articles.roland.com/?p=75463)）、TR-808 1980 年、TR-909 1983 年（Wikipedia）、LinnDrum 1982 年（[Wikipedia](https://en.wikipedia.org/wiki/LinnDrum)）、TR-505 1986 年（[Wikipedia](https://en.wikipedia.org/wiki/Roland_TR-505)）。

### 內建旋律樂器一覽

「新增旋律音軌」選單依分類列出。每個樂器只錄一個音（root），其他音高用變調做出來，所以 `tools/make_instruments.py` 寫檔前會量一次音高：跟 root 差超過半個半音就報錯，差一點點就重新取樣修到剛好（例如卡林巴本來就不是十二平均律，原本高了 21 音分），跟別的樂器一起彈才不會走音。

| 分類 | 樂器 | 來源 | 授權 |
|---|---|---|---|
| Bass | Bass（原本的）、Upright Bass（低音大提琴撥奏） | 專案原本的音檔；[D. Smolken](https://github.com/sfzinstruments/dsmolken.double-bass) | 原創；CC0 |
| Keys | Rhodes | [jRhodes3d](https://github.com/sfzinstruments/jlearman.jRhodes3d)，作者 Jeff Learman | **CC BY 4.0**（要標作者，就是這一行） |
| Keys | Grand Piano、FM Piano（Yamaha TX81Z）、Clavi（TX81Z）、Pipe Organ | [VCSL](https://github.com/sgossner/VCSL) | CC0 |
| Mallets & plucks | Vibraphone、Marimba、Glockenspiel、Kalimba | VCSL | CC0 |
| Lead & other | Guitar（原本的）、Tenor Sax | 專案原本的音檔；VCSL | 原創；CC0 |
| 合成（原創） | **Bass**：808 Bass、Acid Bass（TB-303 風格）、Log Drum（Amapiano 的 FM 低音）；**Keys**：Drawbar Organ（Hammond 拉桿 888000000）；**Mallets**：FM Bell（1 : 3.5 的 FM）；**Synth**：Pad（7 個鋸齒波的 supersaw）、Pluck（Karplus-Strong 撥弦）、Chord Stab（一個音符 = 一個小七和弦）；**Lead**：Synth Lead、808 Cowbell（808 的 540 : 800 Hz 兩個方波，可以彈旋律） | `tools/make_instruments.py` | 原創 |

### 聲音的參數怎麼來的（查資料，不是隨便選）

| 參數 | 值 | 根據 |
|---|---|---|
| 力度 / 音量 → 實際大小 | 振幅 = (音量/100)² × (力度/127)²，也就是 dB = 40·log₁₀(值/最大值) | General MIDI 規格對音量 / Expression 的定義，DLS 規格對力度的定義也是同一條曲線（[MIDI.org 說明](https://midi.org/community/midi-specifications/how-do-controllers-calculate-velocity)）。原本是線性，力度 64 只小 6 dB，ghost note 聽起來幾乎一樣大；改完是 −11.9 dB |
| 聲音被切掉時的淡出 | 20 ms | 同一軌再打一下、Choke、旋律音符結束時，前一個聲音不是瞬間停（會「喀」一聲），而是 20 ms 內淡出。取樣器的常見預設值，例如 HISE 的 voice fade time 預設 20 ms（[HISE 文件](https://docs.hise.audio/working-with-hise/hise-interface/sampler-workspace/sample-settings.html)）；808 低音只要 1~2 ms 就能消掉大部分的喀聲，20 ms 比較保險又聽不出來 |
| 每一下要響多久 | 響到自己結束，或同一軌的下一下 / Choke 才淡出 | 真的鼓機（TR-808、MPC 的 one-shot）都是這樣：一下打出去就響完 |
| Swing 範圍 | 50% ~ 75% | MPC3000 說明書：50% 沒有搖擺、66% 是三連音、75% 最大（[說明書](https://www.manualslib.com/manual/207365/Akai-Mpc-3000.html?page=63)）。延後的是每拍裡第 2、4 個十六分音符，和 Roger Linn 的做法一樣 |
| 範本的 Swing | House / Funk 54%、Boom bap / UK Garage / Lo-fi 58%，其他 50% | Roger Linn（MPC 的設計者）：54% 是「幾乎直的、帶一點點搖擺」，58% 是「鬆而自然」（[MusicRadar 訪問](https://www.musicradar.com/news/music-tech-legend-roger-linn-i-rarely-listen-to-anything-with-drum-machines-in-it)）。Boom bap 原本設 62%，查完改成 58%（90 年代 MPC hip-hop 最常見的值） |
| 範本的 BPM | House 124、Boom bap 90、Trap 140、Reggaeton 95、Disco 120、Funk 100、Techno 130、UK Garage 132、Drum & Bass 174、Afrobeats 108、Amapiano 112、Lo-fi 80、Synthwave 100、Rock 120、Phonk 110 | 各風格常見範圍的中間：House 120~128、Boom bap 85~95、Trap 130~170（聽起來是半速）、Reggaeton 90~100、Disco 110~130、Techno 125~140、UK Garage 130~135、Drum & Bass 170~175（[audio.com 整理](https://audio.com/blog/bpm-by-genre)）、Amapiano 110~115、Lo-fi 70~90；Funk 90~110、Synthwave 80~110（[mixgraph](https://www.mixgraph.io/tools/edm-genre-chart)）；Afrobeats 105~115（[SampleFocus](https://blog.samplefocus.com/blog/ultimate-guide-to-tempo-and-bpm-the-best-bpms-for-hip-hop-trap-dnb-and-more)）；Rock 110~140（[Musical U](https://www.musical-u.com/?p=34906)）；Phonk 90~120（[Native Instruments](https://blog.native-instruments.com/phonk-music/)） |
| 808 鼓組的頻率 | 大鼓 56 Hz；小鼓 238 / 476 Hz；Tom 90 / 135 / 185 Hz；Conga 185 / 400 Hz；Rim shot 455 + 1667 Hz；Claves 2500 Hz；Cowbell 540 + 800 Hz；Hi-hat / 銅鈸 六個方波 205.3 / 304.4 / 369.6 / 522.7 / 540 / 800 Hz | Roland TR-808 Service Notes（1981）裡每個聲音電路的振盪頻率（[整理](https://scrapbox.io/0b5vr/TR-808)）；六個方波的頻率見 Werner、Abel、Smith〈The TR-808 Cymbal〉（ICMC 2014，[論文](https://speech.di.uoa.gr/ICMC-SMC-2014/images/VOL_2/1453.pdf)）。原本的 hi-hat 把頻率乘了 2，已改回原廠值 |
| 909 鼓組的 hi-hat 和銅鈸 | 合成後降成 6-bit | 909 的大鼓、小鼓、Tom 是類比電路，hi-hat、crash、ride 是 6-bit 取樣（[Wikipedia](https://en.wikipedia.org/wiki/Roland_TR-909)），所以只有這幾個聲音做 6-bit |
| SP-1200 風格 | 12-bit、26.04 kHz、drop-sample | E-mu SP-1200 的規格（[Wikipedia](https://en.wikipedia.org/wiki/E-mu_SP-1200)、Rossum 復刻版的[規格表](https://www.rossum-electro.com/products/sp-1200/)）：它的「粗糙、溫暖」來自低取樣率和 12-bit。drop-sample = 重複同一個取樣值、不做內插，跟原機變調的方式一樣，會有疊頻 |
| 濾波器 | 二階 biquad、Q = 0.707；低通 20 kHz → 150 Hz、高通 20 Hz → 4 kHz，旋鈕對截止頻率是對數的 | 係數公式照 Robert Bristow-Johnson 的〈Audio EQ Cookbook〉（[W3C 版本](https://www.w3.org/TR/audio-eq-cookbook/)）；Q = 1/√2 是 Butterworth，通帶最平、沒有共振突起。人耳對音高是對數感覺，所以旋鈕每一段聽起來變化差不多。音訊引擎的取樣率 SFML 沒有公開，濾波器自己數每秒處理幾個 frame，對到最近的標準取樣率 |
| 旋律音符的 release | Rhodes、鋼琴 0.4 秒；低音大提琴 0.3 秒；管風琴 0.05 秒；管樂、Synth Lead 0.15 秒；馬林巴、鐵琴、卡林巴等 3 秒（讓它響完） | Rhodes 和低音大提琴直接用原作者 SFZ 檔裡的 `ampeg_release`（jRhodes3d：G3 附近 0.4；Smolken pizz：0.3）；其他照樂器構造：有制音器的鍵盤跟 Rhodes 一樣、風琴放開就停、沒有制音器的敲擊樂器放開還會響。原本一律 20 ms，小節最後的長音一到小節線就被切掉。這是預設值，每條音軌可以在 piano roll 的「餘音」自己調 |
| WAV 匯出的尾巴 | 最多 4 秒，到上限還沒響完就在最後 0.3 秒淡出 | 原本 2 秒、直接截斷：2.5 秒的 crash 會在檔案結尾「喀」一聲斷掉 |
| 介面縮放 | 程式宣告 Per-Monitor DPI aware（V2），ImGui 用邏輯座標排版、算圖時乘上縮放（`DisplayFramebufferScale`），字型用同樣的密度畫（`RasterizerDensity`） | 沒宣告 DPI aware 的程式，Windows 會把整個畫面當成圖片放大 125% / 150%，比例對但看起來糊。ImGui-SFML 3.0 在縮放不是 1 時會把裁切範圍乘兩次，`cmake/PatchImGuiSFML.cmake` 下載時修掉 |
| 字型繪製 | FreeType（有 hinting） | ImGui 內建的 stb_truetype 不做 hinting，筆畫不會對齊像素，18 px 的中文看起來糊糊的；原本中文字還關掉了水平超取樣（OversampleH = 1）。FreeType 本來就是 SFML 的依賴，`IMGUI_ENABLE_FREETYPE` 打開就能用 |
| 錄音對齊的選項 | 1/16、1/8、1/4 | MPC 的 Timing Correct 有 1/8、1/16、1/32 和三連音（[MPC1000 說明書](https://www.manualsdir.com/manuals/720738/akai-mpc-1000.html?page=25)），SP-404 有 GRID 4 / 8 / 16 / 32。這台機器一小節 16 格，所以取 16 格放得下的三種 |

### 組員 B 對組員 A 檔案的改動（全部都是「加功能」，沒有改寫原本的邏輯）

| 檔案 | 改了什麼 | 為什麼 |
|---|---|---|
| `Step.h/.cpp` | 加 `probability`、`ratchet` 欄位與 get / set；加條件觸發 `conditionA` / `conditionB`、`setCondition()`、`conditionMet()` | 機率格、連打、條件觸發 |
| `InstrumentTrack.h/.cpp` | 加 Release：`release`、`getRelease()` / `setRelease()`、`releaseNotes()`；音符正常結束改用 release 淡出（原本一律 20 ms），每個發聲器記住這次淡出的總長 `fadeTotal` | 小節最後的長音不會被硬切 |
| `InstrumentTrack.h/.cpp` | 加 FILTER：`filterAmount`（`shared_ptr<atomic<int>>`，音訊執行緒也會讀）、`getFilter()` / `setFilter()`；所有 `sf::Sound` 改由 `makeSound()` 建立，接上 `core/Filter` 的濾波器（SFML 3 effect processor） | 每軌濾波器 |
| `InstrumentTrack.h/.cpp` | 加 `muted` / `soloed` 旗標；加 `tune` / `decay` / `pan` / `chokeGroup` 與 `update()`（淡出），發聲時套用變調與左右（move assignment 也一起複製）；加 `relocateSample()`（只改記住的路徑）；加 `gainFor()`（GM / DLS 力度曲線）和 `fadeOut()`，再打一下時舊的聲音換到第二個 `sf::Sound` 淡出 20 ms、旋律音符結束也淡出（原本是瞬間停止） | Mute / Solo、Tune / Decay / Pan、Choke、存檔收集音檔、聲音不「喀」、大小聲符合規格 |
| `ArrangementPanel.h/.cpp` | 固定高度 78 改成 `preferredHeight()`，依字型大小計算 | 中文字型比較高，原本小節會被切掉 |
| `PatternEditorPanel.h/.cpp` | 名稱旁加 M / S 按鈕；右鍵格子多「機率」「連打」；右鍵名稱開 Euclidean 視窗；「⋯」選單多「Choke 互切」 | Mute / Solo、機率格、連打、Euclidean、Choke |
| `PatternEditorPanel.h/.cpp`（介面改版，**只改外觀**） | 格子改成自己畫的發光按鍵、每軌一個顏色；音量滑桿改成旋鈕，並加 TUNE / DECAY / PAN；試聽改成名稱前的喇叭鍵；「載入音色、編輯音符、上移、下移、刪除」收進每列最右邊的「⋯」選單（功能完全一樣，16 格才不會被擠出畫面）；說明文字移到面板標題列 | 介面改版（見「介面設計」） |
| `ArrangementPanel.h/.cpp`（介面改版，**只改外觀**） | 小節方塊改成深色鍵帽 + 上緣 Pattern 顏色，寬 64 → 88，編號和名稱不再重疊；說明文字移到標題列 | 介面改版 |
| `PatternEditorPanel.h/.cpp` | 旋鈕欄多第 5 顆 FILTER（雙向，雙擊歸零） | 每軌濾波器 |
| `PatternEditorPanel.h/.cpp` | 右鍵格子的視窗多「條件」下拉選單（每次都響、1:2…4:4），格子左上角顯示條件 | 條件觸發 |
| `PatternEditorPanel.h/.cpp` | 「⋯」選單多「整排往左 / 右移一格」「複製 / 貼上格子」，呼叫 `Pattern::shiftTrack()` / `copySteps()` / `pasteSteps()` | 鼓機常用的編輯工具 |
| `PatternEditorPanel.h/.cpp` | 「新增旋律音軌」選單的內建音色改成讀 `instruments.json`，依分類放進子選單（Bass / Keys / Mallets / Synth / Lead），右邊顯示 piano roll 的範圍；`addMelodyPreset()` 改成呼叫 `instruments::addTo()`（設定名稱、root、八度的方式跟原本一樣） | 內建樂器變多，要分類才好找 |
| 組員 A 的所有畫面 | 畫面上的英文字包進 `tr()` | 中文 / English 切換 |

## 介面設計（Theme / Widgets，組員 B）

參考幾台以「好看、好用」出名的鼓機，混合成一個統一的風格：

| 來源 | 借用的地方 |
|---|---|
| Native Instruments Maschine、Elektron Digitakt | 深色、乾淨、分區清楚的版面 |
| Roland TR-808 | 16 格每 4 格一組的紅、橘、黃、米白色帶；每軌 TUNE / DECAY 旋鈕的叫法 |
| Roland TR-8S | 每條音軌一個自己的顏色：格子、打擊墊、色條都用它 |
| Akai MPC | 琥珀色的 LCD 資訊窗、4×4 打擊墊 |
| 實體機器的面板 | 鍵帽按鈕（上亮下暗、按下會沉）、LED 指示燈、刻度旋鈕 |

**統一的規則**（全部寫在 `src/gui/Theme.h` 和 `src/gui/Widgets.h`，其他畫面只呼叫它們）：

- **一組 8 色**：音軌和 Pattern 都從同一組顏色取，整個畫面只有一個色系；主色橘色只用在「選到 / 主要動作」。
- **三種圓角**：小（格子、M/S）、中（按鈕、打擊墊、輸入框）、大（LCD、彈出視窗）。
- **一種按鈕**：深色鍵帽；主要動作用橘色鍵帽、會刪東西的用紅字。開關一律是「鍵帽 + LED」。
- **一種凹槽**：輸入框、列表、歌曲列、音軌表格、LCD、播放模式的槽都是同一個深色 + 細框。
- **一種標題列**：每個面板左邊標題、右邊灰色說明；播放中被鎖住時說明變成橘色提示。
- 小巧思：播放鍵跟著拍子「呼吸」、TAP 的燈照 BPM 閃、格子用力度決定亮度、播放位置整欄亮起。

元件都和 ImGui 的用法一樣（按下 / 改值時回傳 `true`），所以改外觀時，畫面原本的邏輯不用改。

## Pattern 編輯畫面（PatternEditorPanel，組員 A）

右邊編輯區顯示「目前選取的 Pattern」，每條音軌一列（組員 B 介面改版後的樣子，操作和原本一樣，只是換了位置）：

```
音軌                        VOL TUNE DECAY PAN    1   2   3   4    5 ...  16
▌🔈 [Kick   ] [M][S]         ◔   ◔    ◔    ◔     ■   □   □   □    □ ...  □     [⋯]
▌🔈 [Snare  ] [M][S]         ◔   ◔    ◔    ◔     □   □   □   □    ■ ...  □     [⋯]
▌🔈 [Bass   ] [M][S]         ◔   ◔    ◔    ◔     ▬▬▬    ▬     ▬▬▬▬ ...         [⋯]
[新音軌名稱] [+ 新增音軌] [從 .wav 新增音軌…] [♪ 新增旋律音軌] [🗑 清除所有格子]
```

| 操作 | 說明 |
|---|---|
| 左鍵點格子 | 開 / 關這一步；白框 = 正在播放的那一格 |
| **右鍵**點格子 | 調整這一步的力度 (0~127)、機率、連打；打開的格子力度越大顏色越亮 |
| 名稱欄 | 直接打字改音軌名稱；左邊的色條 = 這條音軌的顏色（打擊墊也用同一個顏色） |
| 🔈 | 試聽這條音軌的音色（播放中也可以按） |
| VOL / TUNE / DECAY / PAN 旋鈕 | 音量、變調、聲音長度、左右；上下拖曳，Shift 微調，雙擊回到預設 |
| **⋯ → 載入 .wav…** | 叫出 Windows 檔案總管選 .wav，換成這條音軌的音色（載入後自動試聽一次；失敗時舊音色保留） |
| **⋯ → 音符** | 旋律音軌才有：打開 piano roll 視窗編輯音符（也可以直接點音符縮圖） |
| **⋯ → Choke 互切** | 鼓音軌：同一組的音軌互相切斷 |
| **⋯ → 上移 / 下移** | 把音軌往上 / 往下移 |
| **⋯ → 刪除** | 刪除音軌，會先跳出確認視窗 |
| **+ 新增音軌** | 新增空白音軌（名稱空白會自動叫 "Track N"），之後從 ⋯ 載入音色 |
| **從 .wav 新增音軌…** | 選一個 .wav 直接新增一條音軌，名稱 = 檔名；載入失敗不會留下空音軌 |
| **新增旋律音軌** | 新增旋律音軌：內建 Bass / Guitar、匯入一個單音 .wav，或先建空的 |
| **清除所有格子** | 這個 Pattern 的所有格子 / 音符全部清掉（音色、音量保留） |

**播放中鎖定（防呆）：** 正在播放的 Pattern 裡，新增 / 刪除 / 移動音軌、Load 換音色都會變成灰色不能按，避免播放到一半音軌消失。步進、力度、音量、試聽仍然可以即時調整。停止播放後就能再編輯。

`draw(pos, size, pattern, highlightStep)` 的參數跟 MainScreen 約定好，沒有改變。

## 旋律音軌與 piano roll（組員 A）

除了鼓，還可以加入貝斯、吉他等**旋律樂器**。旋律音軌在編輯區的 Steps 欄顯示音符縮圖（越高的音畫得越上面），按 **Notes** 打開 piano roll：

```
Piano roll - Bass                                         [x]
Range [C2 - B3]   Sample pitch [C3]   [Clear notes]
       | 1   2   3   4 | 5   6   7   8 | 9 ...         16
  B3   |               |               |
  ...  |               |               |
  C3   | ▬▬▬▬▬▬▬       |     ▬▬▬       |
  ...  |               |               |
  C2   |               | ▬▬            |
```

| 操作 | 說明 |
|---|---|
| 左鍵點空格 | 放一個 1 格長的音符，並試聽那個音 |
| 按住往右拖 | 把音符拉長（最長到第 16 格，不會蓋到同一列的下一個音） |
| 點在音符上往右 / 左拖 | 改變那個音符的長度 |
| **右鍵**點音符 | 刪除 |
| 點左邊琴鍵 | 試聽那個音高 |
| **Range** | 兩個八度的範圍往上 / 往下移（整條音軌一起移調） |
| **Sample pitch** | 匯入的 .wav 本身是什麼音。錄的是吉他彈 A3 就設 A3，程式才能算對其他音高 |
| **Release（餘音）** | 音符結束後還會響多久，0.02~3 秒。預設是每種樂器自己的值（見下方「聲音的參數怎麼來的」）；**拉到最左邊 = 音符結束就停**。存檔會記住，可以 Ctrl+Z，WAV 匯出也照這個設定 |
| **Clear notes** | 清除這條音軌的所有音符 |

- 同一格可以放好幾個音（和弦），一條音軌最多同時響 8 個音。
- 播放中也可以編輯音符，會即時聽到。
- 內建音色：**Bass**（取樣 C3，範圍 C2~B3）、**Guitar**（取樣 C4，範圍 C3~B4）。
- **自己的旋律音色**：錄 / 找一個「只有一個音」的 .wav（例如吉他彈一個 C4，2~3 秒），用「+ Add melody track → From a single-note .wav...」匯入，再到 piano roll 設定 Sample pitch。
- 原理：其他音高用變調播放（`sf::Sound::setPitch`，升一個半音 = 速度 × 2^(1/12)）做出來，所以離取樣音高越遠，音色變化越大、聲音也越短。兩個八度內效果都還可以。
- 播放中換到別的 Pattern（任何模式）時，舊 Pattern 的旋律長音會立刻停；鼓的尾音（例如銅鈸）讓它自然響完。

## 切取樣（Sample slicer，組員 A）

把一段較長的 .wav（例如一小節的鼓 loop）切成好幾段，**每一段變成一條鼓音軌**，再用 16 格重新排出新的節奏。從編輯區下方的 **+ Slice a sample...** 打開：

```
切取樣 - breakbeat                                                   [x]
2.00 s - 44100 Hz - 立體聲
平均切成：[2] [4] [8] [16]   共 8 段
┌─────────────────────────────────────────────────────────────────────┐
│▼      ▼       ▼       ▼       ▼       ▼       ▼       ▼             │  ← 切點（三角形 = 可以拖）
│█▃▁    █▃▁     █▃▁     █▃▁     █▃▁     █▃▁     █▃▁     █▃▁           │  ← 波形
│1      2       3       4       5       6       7       8             │
└─────────────────────────────────────────────────────────────────────┘
[x] 每一段放在它原本的格子上（照原樣播出整段 loop）
[把 8 段加成音軌]  [Cancel]
```

| 操作 | 說明 |
|---|---|
| **2 / 4 / 8 / 16** | 平均切成幾段（打開時預設 8 段） |
| 點波形上的一段 | 試聽那一段 |
| 拖曳直線 | 移動切點（兩個切點至少相隔 10 ms） |
| **雙擊**波形 | 在那裡加一個切點（最多 16 段） |
| **右鍵**直線 | 刪除那個切點 |
| 「每一段放在它原本的格子上」 | 打勾：把整段當成一小節，每一段在它原本的位置那一格打開，按 Play 會照原樣播出 loop；不勾：全部空白，自己排 |
| **把 N 段加成音軌** | 每一段變成一條鼓音軌（名稱 = 檔名 1、檔名 2…），加進目前的 Pattern；播放中不能加 |

- 每一段的頭尾各有很短的淡入 / 淡出（0.5 ms / 2 ms），從聲音中間切開也不會有「啪」的爆音。
- 切好的段落先存在系統暫存資料夾；**存檔時會跟其他匯入的音檔一起複製到「專案名稱_sounds」**，整個資料夾帶走也能打開。
- 切出來的就是一般的鼓音軌：Tune、Decay、Pan、濾波、力度、機率、連打都能用。

## 歌曲排序（Song，組員 A 資料與畫面 / 組員 B 接上播放）

把 Pattern 排成一首歌，例如 `A A B A C`，一格 = 一小節 = 一個 Pattern 的 16 格：

```
Song  [Pattern 1][Pattern 1][Pattern 2][Pattern 1][Fill]          [+ Add bar] [Clear]
         1          2          3          4         5     ← 小節編號；播放中白框 = 正在播的小節
```

| 操作 | 說明 |
|---|---|
| **+ Add bar** | 把左邊「目前選取」的 Pattern 加到歌曲最後（最多 64 小節） |
| 左鍵點小節 | 換成目前選取的 Pattern |
| 拖曳小節 | 調整順序 |
| **右鍵**點小節 | 刪除那一小節 |
| **Clear** | 清空整首歌 |

- 每個 Pattern 有固定的顏色，重複的段落一眼就看得出來。
- 播放中鎖定編輯（防呆）；播到看不到的小節時會自動捲過去。
- 刪除一個 Pattern 時，歌曲裡用到它的小節會一起刪掉；移動、複製 Pattern 時歌曲會自動對應。

### Song 模式怎麼運作（組員 B 接上的部分）

- **Project** 擁有一份歌曲：`project.getSong()`。刪除 / 移動 / 複製 Pattern 時，`Project` 會自動呼叫 `onPatternRemoved / onPatternMoved / onPatternInserted`，歌曲裡的小節永遠指向同一個 Pattern。
- **PlaybackEngine** 的 `Mode::Song`：從第 1 小節開始，每播完 16 格換下一小節，播完最後一小節回到第 1 小節。`getPlayingBar()` 回傳正在播的小節（不是 Song 模式或沒在播放時是 -1）。
  - 歌曲是空的時候跟 Loop pattern 一樣；播放中有小節或 Pattern 被刪掉，下一格就自動調整，不會出錯。
- **TopBar**：多一個 `Song` 選項，歌曲沒有小節時是灰色的；歌曲被清空時自動改回 Loop pattern。
- **MainScreen**：編曲列放在編輯區上方，高度用 `ArrangementPanel::preferredHeight()`（依字型計算；原本固定 78 px 會把小節切掉），播放中鎖定編輯。
- **JsonExporter**：存成 `"song": [0, 0, 1, 0, 2]`（Pattern 的 index），舊檔案沒有這個欄位就是空的歌。

`Arrangement` 介面：`getBarCount()`、`getPatternAt(bar)`、`getBars()`、`appendBar(p)`、`insertBar(bar, p)`、`setBar(bar, p)`、`removeBar(bar)`、`moveBar(from, to)`、`clear()`、`isEmpty()`、`isFull()`，以及上面三個 `onPattern...()`。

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
| `getKind()` / `setKind(TrackKind::Drum / Melody)` / `isMelody()` | 鼓或旋律音軌（預設是鼓）；旋律音軌一樣用 `playStep(i)` 播放 |
| `getNotes()` / `addNote(step, row, length, velocity)` / `removeNoteAt(step, row)` / `findNoteAt(step, row)` | 旋律音符；`row` 0~23 = 兩個八度的半音 |
| `setNoteLength(i, len)` / `setNoteVelocity(i, v)` / `clearNotes()` | 改音符長度 / 力度、清除音符 |
| `getOctave()` / `setOctave(1~6)` / `rowToMidi(row)` | 範圍：C{octave} ~ B{octave+1} |
| `getRootNote()` / `setRootNote(midi)` / `noteName(midi)` | 取樣本身的音高（MIDI，60 = C4）、MIDI 轉 "C4" |
| `previewNote(row)` / `getSoundingNoteCount()` | 試聽某個音高 / 還在響的音符數 |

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
| `setMode(mode)` / `getMode()` | `Mode::LoopPattern`：循環目前選取的 Pattern（播放中切換選取會跟著換）<br>`Mode::PlayAll`：從第 1 個 Pattern 開始依序播放全部，播完回到第 1 個；跳過 `Pattern::isEnabled() == false` 的 Pattern |
| `int update(seconds)` | 主迴圈每個畫面呼叫；回傳這次走了幾格 |
| `getCurrentStep()` | 目前播到第幾格（0~15），給 GUI 亮燈用 |
| `getPlayingPatternIndex()` | 正在播哪一個 Pattern（一定是有效的 index，就算播放中有 Pattern 被刪掉） |
| `getLastSoundedTrackCount()` | 最近一格有幾條音軌發聲 |
| `static stepDurationSeconds(bpm)` | 某個 BPM 下一格的秒數 |

- 播放中改 BPM、切換模式、切換選取都會從下一格開始生效，不用重新播放。
- 程式卡住很久（例如拖動視窗）時，引擎會直接跳到正確的格子，只播最後一格，不會一口氣補播一堆聲音。
- 計時精準度取決於畫面更新率：60 FPS 時每格最多差約 16 毫秒，鼓機使用上聽不太出來。

## 匯出 MIDI / 音檔（MidiExporter / WavExporter，組員 B）

「檔案」選單 →「匯出 MIDI (.mid)...」或「匯出音檔 (.wav)...」。
**有排歌曲就匯出整首歌，沒有就匯出目前選取的 Pattern 一小節。** 聽到什麼就匯出什麼：BPM、Swing、Mute / Solo 都算進去。

| | MIDI（.mid） | 音檔（.wav） |
|---|---|---|
| 內容 | 音符（什麼時候、哪個音、多大力） | 混好的聲音 |
| 用途 | 拖進 FL Studio、Ableton、GarageBand、MuseScore 繼續編輯、換音色 | 直接放給別人聽、上傳 |
| 鼓 | 全部放在第 10 頻道（General MIDI 鼓組）。內建鼓組的聲音看角色對應（GM 鼓組音符表）：Kick 36、Rim 37、Snare 38、Clap 39、Hi-Hat 42、Low Tom 45、Open Hat 46、Mid Tom 47、Crash 49、High Tom 50、Ride 51、Cowbell 56、Conga 63 / 64、Shaker 70、Clave 75；自己的音檔看名字，認不出來照位置 | 用每條音軌自己的音色 |
| 旋律 | 內建樂器用 instruments.json 寫的 GM 音色（Rhodes 4、Upright Bass 32…）；每條旋律音軌各一軌、各一個頻道，音高照 piano roll；自己的音檔從名字猜（Bass、Guitar、Pad…） | 用變調做出音高，音符多長就響多長 |
| 機率格 | MIDI 沒有「機率」：機率不是 0% 的格子都匯出 | 照機率擲骰子，就像錄下一次現場播放 |

- **WAV 是「離線混音」**：不是錄音，而是直接讀每個音色的取樣，照播放引擎的規則算好每一下在哪個取樣點、多大聲、變調多少，再加起來。所以不用等它播完，也不需要音效卡，同一首歌幾乎一瞬間就匯出好。
- 同一條鼓音軌再打一下，前一下會被切掉（鼓機的 choke），和現場播放一樣。
- 很多聲音疊在一起太大聲時，整首一起調小，不會削波破音。
- 輸出格式：44.1 kHz、16-bit、立體聲；最後一下之後讓聲音自然響完（最多 2 秒）。

### 三種 Exporter 的關係（多型）

```
             Exporter（抽象類別）
   saveToFile()：開檔 → write() → 檢查錯誤     ← 共同流程寫在基底類別（Template Method）
   write() = 0                                 ← 每種格式自己決定內容
                    △
       ┌────────────┼─────────────┐
  JsonExporter  MidiExporter  WavExporter
```

`App::exportWith(const Exporter&, ...)` 只拿著 `Exporter&`：開「另存新檔」視窗、呼叫 `saveToFile()`、顯示結果。
選單上的 MIDI 和 WAV 走的是同一段程式，新增一種格式只要再寫一個子類別。

## 存檔 / 讀檔（Exporter / JsonExporter）

```
          Exporter（抽象類別）
            · formatName() / fileExtension() / write()   ← 純虛擬函式，子類別一定要實作
            · saveToFile()                                ← 開檔 → 呼叫 write() → 檢查錯誤（每種格式都一樣）
              △
              │ 繼承
          JsonExporter
            · write()          存成 JSON
            · read() / loadFromFile()   從 JSON 讀回 Project（只有 JSON 能完整讀回來）
```

- **多型**：存檔的程式只需要拿著 `const Exporter&`，呼叫 `saveToFile()` 時會自動用到實際子類別的 `write()`。之後要加新格式（例如匯出 MIDI），只要再寫一個繼承 `Exporter` 的類別。
- **Template Method 設計模式**：`saveToFile()` 不是 virtual，「開檔、檢查寫入成功」的流程寫在基底類別；只有「內容怎麼寫」交給子類別。
- 失敗時丟出 `ProjectFileError`（繼承 `std::runtime_error`），`what()` 是可以直接顯示給使用者看的英文訊息。

```cpp
#include "export/JsonExporter.h"

JsonExporter json;
json.saveToFile(project, "D:/beats/my beat.json");          // 存檔（路徑是 UTF-8，中文可）

std::vector<std::string> missing;                            // 找不到的音檔會放在這裡
Project loaded = json.loadFromFile("D:/beats/my beat.json", project.getSamplesDir(), &missing);
```

### 自己匯入的音檔：存檔時自動收進專案資料夾（SampleCollector，組員 B）

存檔時，程式會把「自己匯入的 .wav」複製一份到專案檔旁邊的資料夾，.json 裡記相對路徑：

```
D:/作業/my beat.json
D:/作業/my beat_sounds/我的大鼓.wav      ← 存檔時自動複製進來
```

**換電腦、交作業、帶去 demo：把 `.json` 和 `_sounds` 資料夾一起複製就好**，打開就有聲音（像 DAW 的「收集檔案」）。

- 內建音色（預設、808、909、Lo-fi）不複製，本來就跟著程式走。
- 同一個檔案用在好幾條音軌只複製一次；不同檔案但同名時，第二個變成「kick (2).wav」，不會互相覆蓋。
- 原本的檔案不動，程式也不會刪除任何檔案；另存新檔到別的地方時，聲音也會複製到新位置。
- 複製失敗（例如磁碟滿了）會照樣存檔，那條音軌繼續用原本的位置，並跳出提示說是哪個檔案。
- 以前存的（記完整路徑的）.json 照樣打得開，下次存檔時才收進資料夾。
- 存檔只改「記住的路徑」，不會重新讀音檔，所以播放中按 Ctrl+S 聲音也不會斷；這個改變也不算一步復原。

### 檔案格式（.json，第 1 版）

```json
{
  "app": "16-step-drum-machine",
  "version": 1,
  "bpm": 120,
  "currentPattern": 0,
  "patterns": [
    {
      "name": "Pattern 1",
      "tracks": [
        { "name": "Kick", "volume": 80.0, "builtinSample": "kick.wav",
          "steps": "x...x...x...x...",
          "velocity": [127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127] },
        { "name": "My sound", "volume": 70.0, "sampleFile": "my beat_sounds/my.wav",
          "steps": "....x.......x...",
          "velocity": [127, 127, 127, 127, 100, 127, 127, 127, 127, 127, 127, 127, 90, 127, 127, 127] },
        { "name": "Bass", "volume": 80.0, "builtinSample": "bass.wav",
          "steps": "................", "velocity": [127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127],
          "kind": "melody", "octave": 2, "rootNote": 48,
          "notes": [ { "step": 0, "row": 12, "length": 3, "velocity": 127 },
                     { "step": 4, "row": 7,  "length": 2, "velocity": 100 } ] }
      ]
    }
  ]
}
```

| 欄位 | 說明 |
|---|---|
| `builtinSample` | 內建音色（`assets/samples/` 裡的檔案），只記檔名，**換電腦開也找得到** |
| `sampleFile` | 自己匯入的音色：在專案資料夾裡（`_sounds`）記相對路徑，其他記完整路徑；沒有音色的音軌兩個都不寫 |
| `steps` | 16 個字，`x` = 打開、`.` = 關閉，用文字編輯器打開也看得懂 |
| `velocity` | 每一格的力度 0~127 |
| `ratchet` | 每一格連打幾下 1~4；全部 1 就不寫 |
| `tune` / `decay` / `pan` / `choke` | 音色調整；是預設值（0 / 100 / 0 / 0）就不寫 |
| `filter` | 濾波旋鈕 -100~100（負 = 低通、正 = 高通）；0 就不寫 |
| `release` | 旋律音軌：音符放開後還響幾秒；預設 0.25 就不寫 |
| `chance` | 每一格的機率 0~100；全部 100% 就不寫 |
| `condition` | 每一格的條件觸發 `"A:B"`（例如 `"1:2"`）；全部 `"1:1"` 就不寫，舊存檔沒有這個欄位 = 每次都響 |
| `mute` / `solo` | 只有打開時才寫 `true` |
| `enabled` | Pattern 的獨立播放開關（Play all 要不要播）；只有關掉時才寫 `false`，沒有這個欄位 = 打開 |
| `swing` | 50~75；50 = 沒有 swing |
| `song` | 歌曲：每一小節播第幾個 Pattern（從 0 開始的 index）；沒有這個欄位 = 空的歌 |
| `kind` | 只有旋律音軌才寫 `"melody"`；沒有這個欄位 = 鼓音軌（舊的存檔照樣能開） |
| `octave` / `rootNote` | 旋律音軌的範圍（C{octave} 起兩個八度）和取樣音高（MIDI 編號） |
| `notes` | 旋律音符：`step` 第幾格 0~15、`row` 第幾個半音 0~23、`length` 幾格、`velocity` 力度 |

- 找不到音檔**不算錯誤**：那條音軌沒有聲音，程式會跳出視窗列出找不到哪些檔案。（注意：這時再存檔，找不到的音檔路徑不會被保留。）
- 數值超出範圍（例如手動改成 `"bpm": 999`）會自動修正；格式不對、檔案壞掉會顯示錯誤訊息，不會當掉。
