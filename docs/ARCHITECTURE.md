# 程式架構（16-Step Drum Machine）

給報告和組員看的「整體怎麼組起來」。各類別的詳細用法在 [README](../README.md)。

- 組員 A：徐偉瀞（`Step`、`InstrumentTrack`、旋律音軌、`Arrangement`、Pattern 編輯畫面、piano roll、編曲列）
- 組員 B：邱禹峰（`Pattern`、`Project`、`PlaybackEngine`、主畫面、存檔 / 匯出、打擊墊、復原、中英文、專業鼓機功能、自動測試）

---

## 1. 分層：資料、畫面、平台分開

```mermaid
flowchart TB
    subgraph app["app/  ── 把全部接起來"]
        App["App<br/>SFML 視窗 + 主迴圈"]
    end
    subgraph gui["gui/  ── 只用 ImGui 畫畫面"]
        MainScreen --> TopBar & PatternListPanel & ArrangementPanel & PatternEditorPanel & PadPanel
        TopBar & PatternListPanel & ArrangementPanel & PatternEditorPanel & PadPanel --> Widgets["Widgets + Theme<br/>（設計系統）"]
    end
    subgraph core["core/  ── 資料與規則（不知道畫面長怎樣）"]
        Project --> Pattern --> InstrumentTrack --> Step
        Project --> Arrangement
        PlaybackEngine --> Project
        PlaybackEngine --> Metronome
        DrumPads
        UndoHistory
        Kit["Kit（內建鼓組，讀 kit.json）"]
        Instruments["Instruments（內建樂器，讀 instruments.json）"]
        Templates["Templates（風格範本）"] --> Kit
        Templates --> Instruments
        InstrumentTrack --> Filter["Filter（每軌濾波器）"]
    end
    subgraph export["export/  ── 檔案格式"]
        Exporter
    end
    subgraph platform["platform/  ── 作業系統相關"]
        FileDialog & Paths
    end
    App --> MainScreen
    App --> PlaybackEngine
    App --> Exporter
    App --> UndoHistory
    App --> FileDialog
    gui --> core
    export --> core
```

**規則：箭頭只往下。** `core/` 不 include 任何 ImGui 或視窗的東西，所以：

- 單元測試可以直接測 `core/` 和 `export/`，不用開視窗、不用音效卡（GitHub 上的 Windows 機器就是這樣跑測試的）。
- 畫面要改版、甚至換一套 GUI，資料和播放的程式完全不用動。
- `platform/` 把 Windows 專用的東西（檔案視窗、找執行檔路徑）關在一個地方。

---

## 2. 類別圖（UML）

只列重要的成員；`+` public、`-` private、`#` protected，斜體 / `<<abstract>>` 是抽象類別。

```mermaid
classDiagram
    direction LR

    class Step {
        -bool isActive
        -int velocity
        -int probability
        +toggle()
        +setVelocity(int)
        +setProbability(int)
    }

    class InstrumentTrack {
        -string trackName
        -float volume
        -bool muted
        -bool soloed
        -array~Step,16~ steps
        -TrackKind kind
        -vector~Note~ notes
        -unique_ptr~SoundBuffer~ soundBuffer
        +loadWavFile(path) bool
        +playStep(int) bool
        +addNote(step,row,length,velocity)
        +rowToMidi(row) int
    }
    note for InstrumentTrack "move-only：sf::Sound 綁定 SoundBuffer 的位址"

    class Note {
        +int step
        +int row
        +int length
        +int velocity
    }

    class Pattern {
        -string name
        -vector~InstrumentTrack~ tracks
        +addTrack(name) InstrumentTrack&
        +playStep(int) int
        +isTrackAudible(int) bool
        +duplicate(newName) Pattern
        +makeDefault()$ Pattern
    }

    class Arrangement {
        -vector~int~ bars
        +appendBar(pattern) bool
        +onPatternRemoved(int)
        +onPatternMoved(from,to)
    }

    class Project {
        -int bpm
        -int swing
        -vector~Pattern~ patterns
        -int currentIndex
        -Arrangement song
        +addPattern() Pattern&
        +duplicatePattern(int) Pattern&
        +removePattern(int) bool
        +movePattern(from,to)
        +getSong() Arrangement&
    }

    class PlaybackEngine {
        -Project* project
        -Mode mode
        -int currentStep
        -double elapsedInStep
        -Metronome metronome
        +play() / stop()
        +update(deltaSeconds) int
        +setMode(Mode)
        +swungStepDuration(bpm,swing,step)$ double
    }

    class Metronome {
        +load(folder) bool
        +onStep(int)
    }

    class DrumPads {
        -bool recording
        +hit(pad, project, engine) HitResult
        +padForKey(char)$ int
    }

    class UndoHistory {
        -deque~string~ undoStack
        -deque~string~ redoStack
        +record(snapshot) bool
        +undo() string
        +redo() string
        +isModified() bool
    }

    class Exporter {
        <<abstract>>
        +formatName()* string
        +fileExtension()* string
        +write(project, out)* void
        +saveToFile(project, path) void
        +barsToExport(project)$ vector~int~
    }
    class JsonExporter {
        +write(project, out) void
        +read(in, samplesDir) Project
    }
    class MidiExporter {
        +write(project, out) void
        +drumNoteFor(name, position)$ int
    }
    class WavExporter {
        +write(project, out) void
        +render(project) vector~int16~
    }

    class App {
        -RenderWindow window
        -Project project
        -PlaybackEngine engine
        -MainScreen screen
        -DrumPads pads
        -UndoHistory history
        +run() int
        -exportWith(const Exporter&, type)
    }

    class MainScreen {
        -TopBar topBar
        -PatternListPanel patternList
        -ArrangementPanel songPanel
        -PatternEditorPanel patternEditor
        -PadPanel padPanel
        +draw(size, project, engine, pads) MenuAction
    }

    Pattern "1" *-- "*" InstrumentTrack
    InstrumentTrack "1" *-- "16" Step
    InstrumentTrack "1" *-- "*" Note
    Project "1" *-- "1..*" Pattern
    Project "1" *-- "1" Arrangement
    Arrangement ..> Project : 存 Pattern 的 index
    PlaybackEngine --> Project : 播放（不擁有）
    PlaybackEngine *-- Metronome
    DrumPads ..> PlaybackEngine : 錄音對齊
    DrumPads ..> Project : 寫入格子

    Exporter <|-- JsonExporter
    Exporter <|-- MidiExporter
    Exporter <|-- WavExporter
    Exporter ..> Project

    App *-- Project
    App *-- PlaybackEngine
    App *-- MainScreen
    App *-- DrumPads
    App *-- UndoHistory
    App ..> Exporter : 多型
    UndoHistory ..> JsonExporter : 快照 = JSON 文字
```

- **組合（實心菱形）**：`Project` 擁有 `Pattern`，`Pattern` 擁有 `InstrumentTrack`。外面的人拿到的都是參考（`Pattern&`），不會有兩個地方同時管同一份資料。
- **`PlaybackEngine` 只「指向」`Project`**：引擎不擁有資料，所以開新專案、讀檔、復原時，只要換掉 `App` 裡那個 `Project` 的內容，引擎完全不用重建。

---

## 3. 每一個畫面更新（一幀）發生什麼事

程式一秒更新 120 次。播放時間不是用另一個執行緒算，而是每一幀把「經過幾秒」交給播放引擎。

```mermaid
sequenceDiagram
    participant W as SFML 視窗
    participant A as App
    participant E as PlaybackEngine
    participant P as Pattern
    participant T as InstrumentTrack
    participant S as MainScreen (ImGui)

    A->>W: pollEvent()（鍵盤、滑鼠、關閉視窗）
    A->>E: update(這一幀經過的秒數)
    loop 累積的時間超過一格（算進 swing）
        E->>E: 決定這一格播哪個 Pattern（循環 / 全部 / Song）
        E->>P: playStep(step)
        P->>P: isTrackAudible()？擲機率骰子？
        P->>T: playStep(step)
        T-->>T: sf::Sound::play()（音量 × 力度）
        E->>E: Metronome::onStep()
    end
    A->>S: draw(project, engine, pads)
    S-->>A: 使用者選的選單動作（存檔、匯出、復原…）
    A->>A: 有修改就記一步復原
    A->>W: display()
```

**為什麼這樣設計：** `update()` 收的是「秒數」而不是去讀時鐘，所以測試可以直接餵 `update(0.125)`，一瞬間就測完「播了一格」，結果每次都一樣。

---

## 4. 用到的物件導向觀念（對照程式）

| 觀念 | 在哪裡 | 說明 |
|---|---|---|
| **封裝** | `Step::setVelocity()`、`Project::setBpm()` | 資料都是 private；所有 setter 會把超出範圍的值夾住，所以物件永遠是合法的狀態 |
| **繼承 + 抽象類別** | `Exporter` ← `JsonExporter` / `MidiExporter` / `WavExporter` | 基底類別有純虛擬函式 `write()`，不能直接建立 |
| **多型** | `App::exportWith(const Exporter&, …)` | 選單上的 MIDI 和 WAV 走同一段程式；呼叫的是哪個 `write()` 執行時才決定 |
| **Template Method 設計模式** | `Exporter::saveToFile()` | 「開檔 → `write()` → 檢查錯誤」的固定流程寫在基底類別，只有內容交給子類別 |
| **RAII / 智慧指標** | `InstrumentTrack` 的 `unique_ptr<sf::SoundBuffer>` | 音檔記憶體跟著物件走，物件消失自動釋放，不用自己 `delete` |
| **Move semantics** | `InstrumentTrack`、`Pattern`、`Project` 只能移動 | `sf::Sound` 綁著 `SoundBuffer` 的位址，複製會出錯，所以刪掉複製建構子；要複製用明確的 `duplicate()` |
| **例外處理** | `ProjectFileError`（繼承 `std::runtime_error`） | 檔案壞掉時丟出，畫面接住後顯示訊息，程式不會當掉 |
| **STL** | `vector`、`deque`、`unordered_map`、`array`、`std::function`、`<algorithm>` | 例如 `UndoHistory` 用 `deque` 當堆疊，超過 100 步從最舊的丟掉 |
| **namespace** | `euclid::`、`lang::`、`theme::`、`platform::` | 不屬於任何物件的工具函式放在命名空間，不硬塞成類別 |
| **觀察者式的同步** | `Project::removePattern()` → `Arrangement::onPatternRemoved()` | 刪 / 移動 / 複製 Pattern 時通知歌曲，歌曲裡的編號自動跟著改 |

---

## 5. 幾個重要的設計決定

| 問題 | 做法 | 為什麼 |
|---|---|---|
| 復原 / 重做怎麼做？ | 每次修改後把整個專案存成 JSON 文字當「快照」 | 不用為每一種操作寫一個「反向操作」；存檔的程式本來就有，而且測試保證「存 → 讀 → 存」完全一樣 |
| 怎麼知道有沒有沒存的修改？ | 比較「目前的快照」和「上次存檔時的快照」 | 改了又改回去，就不算修改，不會亂問要不要存 |
| 中英文怎麼切換？ | `tr("Save")` 用英文原文當 key 查表 | 程式碼一看就知道是哪個字；表裡沒有就直接顯示英文，不會出現空白 |
| Swing 會不會讓 BPM 跑掉？ | 每兩格一組：前一格變長、後一格變短，總長不變 | 一小節的長度不變，Song 模式小節還是對得上 |
| Mute / Solo 規則寫在哪？ | 只寫在 `Pattern::isTrackAudible()` | 播放、MIDI 匯出、WAV 匯出都呼叫同一個函式，三個地方的結果保證一樣 |
| Decay 現場和匯出怎麼一樣？ | 淡出曲線只有一個函式 `InstrumentTrack::decayEnvelope()` | 現場每一幀用它調音量，WAV 每個取樣點也用它算；Choke 同理只寫在 `Pattern::chokeTargets()` |
| Ratchet 怎麼準時？ | 引擎每一幀算「這一格走了多少（0~1）」，補上這段時間內 1/n、2/n… 的連打 | 和格子用同一個時鐘，一次跳過整格也不會漏；只有第一下真的響了才連打 |
| 介面風格怎麼統一？ | 設計系統：顏色、圓角、按鈕、凹槽、標題列只在 `Theme` / `Widgets` 定義一次 | 每個畫面都用同一組元件，改一個地方全部一起變；元件介面跟 ImGui 一樣，換外觀不用改邏輯 |
| 匯入的音檔換電腦怎麼辦？ | 存檔時 `SampleCollector` 把它們複製到「專案名稱_sounds」，.json 記相對路徑 | 和 DAW 的「收集檔案」一樣：整個資料夾帶走就能開；存檔只改路徑不重新讀檔，播放中存檔也不會斷音 |
| 內建鼓組從哪來？ | 每套鼓組一個資料夾 + `kit.json`；808 / 909 和近代鼓組用 `tools/make_kits.py` 合成，真機錄音只用 Public Domain / CC0（`tools/import_kits.py`） | 資料和程式分開：加鼓組不用改程式；授權每一套都查得到，README 有一覽表 |
| 換鼓組時怎麼知道音軌是什麼？ | 看音軌載入的**音檔**，查 `kit.json` 的角色（16 種） | 原本看名字：改了名字就認不得、自己的音檔叫「Kick」會被蓋掉。看音檔就沒有這兩個問題，自己的音檔一定不動 |
| 樂器的音高怎麼保證準？ | `tools/make_instruments.py` 寫檔前量音高（subharmonic summation），差太多就報錯、差一點就重新取樣修準 | 每個樂器只錄一個音、其他音靠變調，root 錯了整個樂器就走音 |
| 濾波器現場和匯出怎麼一樣？ | 同一個 `Filter` 類別：現場掛在每個 `sf::Sound` 後面（SFML 3 effect processor），WAV 匯出每一下也過一次 | 跟 Decay、Choke 一樣「規則只寫一次」；旋鈕值用 atomic，音訊執行緒讀才安全 |
| 條件觸發（1:2…）現場和匯出怎麼一樣？ | `Step::conditionMet(第幾次)`；現場由 `Pattern` 數自己播了幾次，匯出時每個 Pattern 各自數 | 同一首歌，現場聽到的和 WAV / MIDI 匯出的一模一樣 |
| 機率格怎麼測試？ | `Pattern::setRandomSeed()` 固定亂數種子 | 隨機的功能也能寫出「每次結果都一樣」的測試 |
| WAV 怎麼匯出？ | 離線混音：直接讀取樣算出每個取樣點 | 不用等播完、不需要音效卡，GitHub 的測試機器也能測；測試逐個取樣點和原始音檔比對 |
| 換成 Song 模式時，旋律的長音會不會一直響？ | 換 Pattern 時只停掉上一個 Pattern 的旋律音軌 | 鼓的尾音自然結束比較好聽，旋律長音則要停掉 |

---

## 6. 測試

| | 數量 |
|---|---|
| 程式碼（src/） | 約 7,500 行 |
| 測試程式碼（tests/） | 約 3,900 行、18 個測試程式、約 2,060 個檢查 |

- 每次 push 到 GitHub，**Windows 機器會自動編譯、跑所有測試**，再打包可以直接下載的 `DrumMachine.exe`（見 README 的「自動測試與下載」）。
- 畫面的部分在開發時用「無視窗的 ImGui」：把真正的 `MainScreen` 畫進記憶體再存成圖片，模擬滑鼠點擊，檢查按鈕位置、文字有沒有被切掉、對話框按下去回傳的動作對不對。
- 每加一個測試，都故意把程式改壞一次，確認測試真的會失敗（不是永遠通過的假測試）。

開發過程與分工見 [PROCESS.md](PROCESS.md)。
