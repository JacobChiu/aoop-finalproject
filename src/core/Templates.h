#pragma once

#include <string>
#include <vector>

class Project;

// =============================================================================
// Templates —— 風格範本：一鍵載入經典節奏（負責人：組員 B 邱禹峰）
//
// 每個範本是一段寫好的 16 格節奏（加上該風格常用的 BPM 和 Swing），
// 載入時新增一個 Pattern、用目前的鼓組音色建立音軌，然後選取它。
// 原本的 Pattern 都不會被動到，載入後也可以 Ctrl+Z 復原。
//
// 範本用到的都是這台鼓機本來就有的功能（力度、機率、連打、Choke），
// 所以也是很好的「功能示範」：例如 Trap 的 hi-hat 滾奏就是 Ratchet。
// =============================================================================
namespace templates {

struct Template {
    const char* id;
    const char* name;      // 顯示名稱（也是新 Pattern 的名稱）
    int         bpm;
    int         swing;     // 50 = 平均
    const char* description;
};

const std::vector<Template>& all();

// 載入範本：新增一個 Pattern 並選取它；同時把專案的 BPM / Swing 改成這個風格的。
// kitId：用哪一套鼓組的聲音（"808"、"909"、"lofi"、"default"）。回傳新 Pattern 的位置，找不到範本回傳 -1
int load(Project& project, const std::string& templateId, const std::string& kitId);

}  // namespace templates
