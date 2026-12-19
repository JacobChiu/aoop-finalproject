#pragma once

#include <deque>
#include <string>

// =============================================================================
// UndoHistory —— 復原 / 重做，以及「有沒有沒存的修改」（負責人：組員 B 邱禹峰）
//
// 做法是「快照」（snapshot）：每次有修改，就把整個專案的內容（存檔用的 JSON 文字）
// 記下來。復原 = 回到上一個快照，重做 = 再往前一個。這樣不管是哪個畫面、哪種修改
// （點格子、改音量、排歌曲、錄音……）都自動支援，不用每個功能各自寫復原。
//
// 這個類別只管理文字，不知道 Project 長什麼樣子；快照怎麼做、怎麼還原由 App 負責。
//
//     undo 堆疊           current          redo 堆疊
//   [ A ][ B ][ C ]  →    [ D ]     ←   [ E ][ F ]
// =============================================================================
class UndoHistory {
public:
    static constexpr int kMaxUndoSteps = 100;   // 太舊的步驟丟掉，避免吃太多記憶體

    // 開新專案 / 開檔之後：清空歷史，目前內容當作起點，也當作「已存檔」的狀態
    void reset(std::string snapshot);

    // 有可能修改過之後呼叫：內容真的不一樣才記成新的一步，回傳 true。
    // 記新的一步會清掉 redo（在復原之後又做了新修改，原本的「未來」就不存在了）。
    bool record(std::string snapshot);

    // 換掉「目前」這一份，但不算一步（存檔時音檔被收進專案資料夾，只有路徑變了，
    // 不應該讓使用者按一次 Ctrl+Z 卻什麼都沒看到變化）
    void replaceCurrent(std::string snapshot);

    bool canUndo() const;
    bool canRedo() const;
    // 回傳要還原的內容；不能復原 / 重做時回傳目前的內容
    const std::string& undo();
    const std::string& redo();
    const std::string& current() const;

    // 存檔成功後呼叫；之後內容跟那時候不一樣，isModified() 就是 true
    void markSaved();
    bool isModified() const;

private:
    std::deque<std::string> undoStack;
    std::deque<std::string> redoStack;
    std::string             present;
    std::string             saved;
};
