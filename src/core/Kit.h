#pragma once

#include <string>
#include <vector>

class Pattern;
class Project;

// =============================================================================
// Kit —— 內建鼓組（負責人：組員 B 邱禹峰）
//
// 一套鼓組 = assets/samples/kits/<id>/ 底下的一組音檔：
//   kick / snare / closed_hat / open_hat / clap / tom .wav
// （用 tools/make_kits.py 合成，沒有版權問題）。「預設」用 assets/samples/ 本來的四個聲音。
//
// 換鼓組時看音軌的「名稱」決定換成哪個聲音（Kick → kick.wav、Hi-Hat → closed_hat.wav…），
// 所以使用者自己改過音色、或名稱認不出來的音軌不會被動到。
// =============================================================================
namespace kit {

enum class Role { Kick, Snare, ClosedHat, OpenHat, Clap, Tom, Unknown };

struct KitInfo {
    const char* id;     // 資料夾名稱（"default" = assets/samples/ 本身）
    const char* name;   // 顯示名稱
};

const std::vector<KitInfo>& builtInKits();

// 音軌名稱 → 角色（不分大小寫；"Open Hat" 要在 "Hat" 之前判斷）
Role roleOf(const std::string& trackName);
// 這個角色在新增音軌時用的名稱（"Kick"、"Open Hat"…）
const char* defaultName(Role role);

// 這套鼓組裡這個角色的音檔；鼓組沒有這個聲音時回傳空字串
std::string sampleFor(const std::string& samplesDir, const std::string& kitId, Role role);

// 整個專案換成這套鼓組：每個 Pattern 的鼓音軌依名稱換聲音。
// 同一個 Pattern 裡有 Closed Hat 和 Open Hat、而且都還沒分組時，自動放進 choke 第 1 組。
// 回傳換了幾條音軌
int apply(Project& project, const std::string& kitId);

// 把這套鼓組有、但這個 Pattern 還沒有的聲音加成新的音軌（例如 Open Hat、Tom）。回傳加了幾條
int addMissing(Pattern& pattern, const std::string& samplesDir, const std::string& kitId);

}  // namespace kit
