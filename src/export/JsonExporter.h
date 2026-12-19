#pragma once

#include "core/Project.h"
#include "export/Exporter.h"

#include <istream>
#include <string>
#include <vector>

// =============================================================================
// JsonExporter —— 把整個專案存成 .json，也能從 .json 讀回來（負責人：組員 B 邱禹峰）
//
// 繼承 Exporter，覆寫 formatName() / fileExtension() / write()。
// 讀檔只有 JSON 這種「完整記錄所有資料」的格式才做得到，
// 所以 read() / loadFromFile() 是 JsonExporter 自己的函式，不放在 Exporter 介面裡。
//
// 檔案內容（第 1 版）：
// {
//   "app": "16-step-drum-machine", "version": 1,
//   "bpm": 120, "currentPattern": 0,
//   "patterns": [
//     { "name": "Pattern 1",
//       "tracks": [
//         { "name": "Kick", "volume": 80.0,
//           "builtinSample": "kick.wav",          ← 內建音色：只記檔名，換電腦也找得到
//           "steps": "x...x...x...x...",           ← x = 打開，. = 關閉，共 16 個字
//           "velocity": [127, 127, ...] },         ← 每一格的力度 0~127，共 16 個
//         { "name": "My sound", "volume": 70.0,
//           "sampleFile": "D:/sounds/my.wav",      ← 自己匯入的音色：記完整路徑
//           ... } ] } ],
//   "song": [0, 0, 1, 0]                           ← 歌曲：每一小節播第幾個 Pattern（可以沒有）
// }
// =============================================================================
class JsonExporter : public Exporter {
public:
    static constexpr int kFormatVersion = 1;

    // 要不要把「目前選取哪個 Pattern」寫進去（預設要）。
    // 復原 / 「有沒有沒存的修改」用的快照不寫：只是點選別的 Pattern 不算修改。
    void setIncludeSelection(bool include);

    std::string formatName() const override;
    std::string fileExtension() const override;
    void        write(const Project& project, std::ostream& out) const override;

    // 從 JSON 讀出一個 Project。
    //  * samplesDir：內建音色所在的資料夾（讀檔後按 New 新增 Pattern 也會用到）
    //  * missingSamples：不是 nullptr 的話，會放入「找不到、所以沒有載入」的音檔路徑；
    //    找不到音檔不算錯誤，那條音軌只是沒有聲音。
    // 檔案格式不對 / 內容壞掉時丟出 ProjectFileError。
    Project read(std::istream& in, const std::string& samplesDir,
                 std::vector<std::string>* missingSamples = nullptr) const;

    // 開啟檔案（UTF-8 路徑）再呼叫 read()。
    Project loadFromFile(const std::string& utf8Path, const std::string& samplesDir,
                         std::vector<std::string>* missingSamples = nullptr) const;

private:
    bool includeSelection = true;
};
