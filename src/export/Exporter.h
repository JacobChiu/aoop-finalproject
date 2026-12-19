#pragma once

#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

class Project;

// =============================================================================
// Exporter —— 「把 Project 寫成某種檔案格式」的抽象介面（負責人：組員 B 邱禹峰）
//
// 每一種檔案格式寫一個子類別，覆寫 write()：
//
//            Exporter（抽象類別）
//               △
//               │ 繼承
//     ┌─────────┼──────────┐
//  JsonExporter  MidiExporter  WavExporter
//   (.json 專案)  (.mid 音符)   (.wav 混好的聲音)
//
// 使用的人只需要拿著 Exporter&，不用知道實際是哪一種格式（多型）：
//
//     void exportWith(const Exporter& exporter, const Project& p) {
//         exporter.saveToFile(p, "song." + exporter.fileExtension());
//     }
//
// saveToFile() 不是 virtual：「開檔、檢查錯誤」的流程每種格式都一樣，寫在基底類別；
// 只有「內容要怎麼寫」交給子類別的 write() 決定（Template Method 設計模式）。
// =============================================================================
class Exporter {
public:
    virtual ~Exporter() = default;

    // 給使用者看的格式名稱，例如 "Drum machine project (JSON)"
    virtual std::string formatName() const = 0;
    // 副檔名（不含點），例如 "json"
    virtual std::string fileExtension() const = 0;
    // 把 project 的內容寫進 out。發生錯誤時丟出 ProjectFileError。
    virtual void write(const Project& project, std::ostream& out) const = 0;

    // 開啟檔案（UTF-8 路徑，中文也可以）→ 呼叫 write() → 檢查有沒有寫成功。
    // 失敗時丟出 ProjectFileError，訊息裡會說明原因。
    void saveToFile(const Project& project, const std::string& utf8Path) const;

    // MIDI / WAV 匯出「一首歌」時要播哪些小節（每一小節是第幾個 Pattern）：
    // 有排歌曲就照歌曲，沒有就只有目前選取的 Pattern 一小節
    static std::vector<int> barsToExport(const Project& project);

protected:
    Exporter()                           = default;
    Exporter(const Exporter&)            = default;
    Exporter& operator=(const Exporter&) = default;
};

// 存檔 / 讀檔失敗時丟出的例外，what() 是可以直接顯示給使用者看的訊息。
class ProjectFileError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
