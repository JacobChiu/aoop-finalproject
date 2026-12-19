#pragma once

#include <string>
#include <vector>

class InstrumentTrack;
class Pattern;
class Project;

// =============================================================================
// Kit —— 內建鼓組（負責人：組員 B 邱禹峰）
//
// 每套鼓組是 assets/samples/kits/<id>/ 底下的一個資料夾：一個 kit.json 加上幾個 .wav。
// kit.json 寫鼓組的名稱、廠牌、年份、介紹、音檔來源與授權，以及「有哪些聲音」：
//
//     { "name": "LinnDrum", "maker": "Linn Electronics", "year": 1982, ...,
//       "sounds": [ { "role": "kick", "file": "kick.wav", "name": "Kick" }, ... ] }
//
// 程式啟動時把所有 kit.json 讀進來（loadCatalog），所以新增鼓組只要放一個資料夾，不用改程式。
//
// 「角色」(Role) 是這個聲音在鼓組裡的位置：大鼓、小鼓、closed hat…一共 16 種。
// 換鼓組時，Kick 換成新鼓組的 Kick、Open Hat 換成新鼓組的 Open Hat。
//
// 一條音軌是什麼角色，看它「載入的音檔」決定（roleOfTrack）：
//  * 是內建鼓組的音檔 → 查 kit.json 就知道角色。音軌改了名字也認得。
//  * 是使用者自己匯入的音檔 → 不是任何角色，換鼓組時不會被動到。
//  * 還沒有音檔 → 才用音軌名稱猜（roleOf）。
// =============================================================================
namespace kit {

enum class Role {
    Kick, Snare, Rim, Clap, ClosedHat, OpenHat, Crash, Ride,
    LowTom, Tom, HighTom, Cowbell, HighConga, LowConga, Shaker, Clave,
    Unknown
};
constexpr int kRoleCount = 16;   // 不含 Unknown

// 角色 ↔ kit.json 裡寫的字（"kick"、"closed_hat"、"high_conga"…）
const char* roleId(Role role);
Role        roleFromId(const std::string& id);   // 認不得回傳 Unknown；"hihat" 也算 closed_hat
// 新增音軌時用的名稱（"Kick"、"Open Hat"、"Hi Conga"…）
const char* defaultName(Role role);
// 音軌名稱 → 角色（不分大小寫）。"BD"、"SD" 這類縮寫要是獨立的一個字才算，
// 所以 "Bdrum loop" 不會被誤認成大鼓
Role roleOf(const std::string& trackName);

struct Sound {
    Role        role = Role::Unknown;
    std::string relativePath;   // 相對 samplesDir 的路徑，例如 "kits/808/kick.wav"、預設鼓組是 "kick.wav"
    std::string name;           // 這台鼓機上的叫法（"Sidestick"、"Cabasa"…）
};

struct KitInfo {
    std::string        id;      // 資料夾名稱
    std::string        name;
    std::string        maker;
    int                year = 0;   // 0 = 不屬於某個年代（原聲鼓、預設鼓組）
    std::string        about;      // 一句介紹（英文）
    std::string        aboutZh;    // 一句介紹（中文）
    std::string        source;     // 音檔從哪裡來
    std::string        license;
    std::vector<Sound> sounds;     // 照 kit.json 的順序（也是換鼓組後音軌的順序）

    const Sound* find(Role role) const;   // 這套鼓組沒有這個聲音回傳 nullptr
    int          decade() const;          // 1982 → 1980；沒有年份回傳 0（鼓組選單用來分組）
    const char*  description() const;     // 依目前介面語言回傳 about / aboutZh
};

// 讀 samplesDir/kits/*/kit.json。順序：預設鼓組（"default"）第一個，其他照年份，沒有年份的放最後。
// 格式錯誤的 kit.json 會被跳過（不會讓程式當掉）
std::vector<KitInfo> loadCatalog(const std::string& samplesDir);
// 同上，但只讀一次（之後回傳同一份）
const std::vector<KitInfo>& builtInKits(const std::string& samplesDir);
const KitInfo*              findKit(const std::string& samplesDir, const std::string& kitId);

// 這套鼓組裡這個角色的音檔（samplesDir + "/" + 相對路徑）；鼓組沒有這個聲音時回傳空字串
std::string sampleFor(const std::string& samplesDir, const std::string& kitId, Role role);

// 這條音軌載入的是哪一套鼓組的哪個聲音；不是內建鼓組的音檔回傳 nullptr
const Sound* findSound(const InstrumentTrack& track, const std::string& samplesDir);
// 這條音軌是什麼角色（規則見最上面）。旋律音軌一律是 Unknown
Role roleOfTrack(const InstrumentTrack& track, const std::string& samplesDir);

// 整個專案只「換聲音」：每個 Pattern 的鼓音軌換成這套鼓組同一個角色的聲音，音軌組成不變。
// 同一個 Pattern 裡有 Closed Hat 和 Open Hat、而且都還沒分組時，自動放進 choke 第 1 組。
// 回傳換了幾條音軌
int apply(Project& project, const std::string& kitId);

// 換鼓組（鼓組選單用）：讓這個 Pattern 變成這套鼓組的完整組成。
//  1. 已經有的鼓聲（看音檔認角色）換成新鼓組同一個角色的聲音；步驟、力度、機率都不動。
//     名字還是原本鼓組的叫法（沒被使用者改過）時，跟著改成新鼓組的叫法（例如 "Sidestick"）
//  2. 新鼓組有、這個 Pattern 還沒有的聲音，加成新的音軌
//  3. 新鼓組沒有的內建鼓聲：一個音符都沒有就刪掉；有音符就保留（繼續用原本的聲音）
//  4. 鼓組的音軌照 kit.json 的順序排在最前面（打擊墊 1 = Kick…），其他音軌（旋律、
//     自己的音檔）維持原本的相對順序，排在後面
// 只改這一個 Pattern，其他 Pattern 不動
struct UseResult {
    int replaced = 0;   // 換了聲音
    int added    = 0;   // 新增
    int removed  = 0;   // 刪掉（新鼓組沒有、又是空的）
    int kept     = 0;   // 新鼓組沒有、但有音符所以保留
};
UseResult useKit(Pattern& pattern, const std::string& samplesDir, const std::string& kitId);

}  // namespace kit
