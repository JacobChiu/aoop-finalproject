#pragma once

#include <string>
#include <vector>

class InstrumentTrack;
class Pattern;

// =============================================================================
// Instruments —— 內建旋律樂器（負責人：組員 B 邱禹峰）
//
// 所有內建旋律音色寫在 assets/samples/instruments/instruments.json，一個樂器一筆：
//
//     { "id": "rhodes", "name": "Rhodes", "category": "keys", "file": "rhodes.wav",
//       "root": 55, "octave": 3, "gm_program": 4, "about": "...", "about_zh": "...",
//       "source": "...", "license": "..." }
//
//  * file：音檔（相對 instruments/ 資料夾；原本的 bass.wav / guitar.wav 寫 "../bass.wav"）
//  * root：音檔錄的是哪個音（MIDI 編號，60 = C4），其他音高用變調做出來
//  * octave：piano roll 一開始顯示哪兩個八度（C{octave} ~ B{octave+1}），選在 root 附近，
//    變調不會太多、聽起來才自然
//  * gm_program：匯出 MIDI 時用的 General MIDI 音色編號（0 起算）
//  * release：音符放開後還響幾秒（秒）；沒寫用 InstrumentTrack::kDefaultRelease
//
// 跟鼓組（Kit）一樣：加一個樂器只要放音檔、加一筆 JSON，不用改程式。
// =============================================================================
namespace instruments {

// 選單上的分類，照這個順序顯示
enum class Category { Bass, Keys, Mallets, Synth, Lead };
constexpr int kCategoryCount = 5;
const char*   categoryId(Category category);     // "bass"、"keys"…（JSON 裡寫的字）
const char*   categoryName(Category category);   // "Bass"、"Keys"…（英文，畫面上再 tr()）

struct Instrument {
    std::string id;
    std::string name;
    Category    category  = Category::Lead;
    std::string relativePath;   // 相對 samplesDir，例如 "instruments/rhodes.wav"、"bass.wav"
    int         rootNote  = 60;
    int         octave    = 3;
    int         gmProgram = 0;
    double      release   = 0.25;
    std::string about;
    std::string aboutZh;
    std::string source;
    std::string license;

    const char* description() const;   // 依目前介面語言回傳 about / aboutZh
};

// 讀 samplesDir/instruments/instruments.json（照檔案裡的順序）。檔案不存在或格式錯誤回傳空的；
// 單一筆寫錯（沒有 id / file、分類不認得）只跳過那一筆
std::vector<Instrument> loadCatalog(const std::string& samplesDir);
// 同上，但只讀一次
const std::vector<Instrument>& builtIn(const std::string& samplesDir);
const Instrument*              find(const std::string& samplesDir, const std::string& id);
// 這條音軌用的是哪個內建樂器（看音檔）；不是內建樂器回傳 nullptr
const Instrument* findByTrack(const InstrumentTrack& track, const std::string& samplesDir);

// 在 Pattern 最後加一條這個樂器的旋律音軌：名稱、音色、root、八度都設好。
// 回傳新音軌的 index；音檔讀不到時音軌還是會加（沒有聲音），回傳值一樣，hasSample() 是 false
int addTo(Pattern& pattern, const Instrument& instrument, const std::string& samplesDir);

}  // namespace instruments
