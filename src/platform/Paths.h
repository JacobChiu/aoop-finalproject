#pragma once

#include <string>

// =============================================================================
// 路徑工具（負責人：組員 B 邱禹峰）
//
// 程式的音檔放在「執行檔旁邊的 assets/」（CMake build 時會自動複製過去）。
// 但從 VS Code、終端機、檔案總管執行時，「目前工作資料夾」可能都不一樣，
// 所以這裡直接找執行檔所在的資料夾，不管從哪裡執行都找得到音檔。
// =============================================================================
namespace platform {

// 執行檔所在的資料夾（UTF-8）。找不到時回傳空字串。
std::string executableDirectory();

// 預設鼓組音檔的資料夾：優先用「執行檔旁邊的 assets/samples」，
// 不存在的話退回相對路徑 "assets/samples"。
std::string samplesDirectory();

}  // namespace platform
