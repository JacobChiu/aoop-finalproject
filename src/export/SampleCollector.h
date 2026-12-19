#pragma once

#include <string>
#include <vector>

class Project;

// =============================================================================
// SampleCollector —— 存檔時把自己匯入的音檔收進專案資料夾（負責人：組員 B 邱禹峰）
//
// 存成 D:/作業/my beat.json 時：
//   D:/作業/my beat.json
//   D:/作業/my beat_sounds/我的大鼓.wav   ← 匯入的 .wav 複製一份到這裡
// 之後 .json 記相對路徑（"my beat_sounds/我的大鼓.wav"），
// 只要 .json 和 _sounds 資料夾一起帶走，換電腦也能直接打開（像 DAW 的「收集檔案」）。
//
// 規則：
//  * 內建音色（assets/samples/ 裡的）不複製
//  * 已經在這個 _sounds 資料夾裡的不再複製
//  * 同一個音檔用在好幾條音軌：只複製一次
//  * 不同的音檔但同名：第二個改名成「kick (2).wav」，不會互相覆蓋；內容一樣的就直接共用
//  * 原本的檔案不動，也不會刪除任何檔案
//  * 複製失敗（例如磁碟滿了）的音軌保持原本的路徑，記在 failed 裡
// =============================================================================
class SampleCollector {
public:
    struct Result {
        int                      copied = 0;   // 這次複製了幾個檔案
        std::vector<std::string> failed;       // 複製失敗的原始檔案
    };

    // 專案檔 projectPath（UTF-8）旁邊的音色資料夾：「檔名（不含副檔名）_sounds」
    static std::string soundsFolderFor(const std::string& projectPath);

    // 把 project 用到的外部音檔收進 soundsFolderFor(projectPath)，並把音軌記住的路徑改成新位置
    static Result collect(Project& project, const std::string& projectPath);
};
