#include "core/Lang.h"

#include <string_view>
#include <unordered_map>

namespace lang {

namespace {

Language current = Language::Chinese;   // 預設中文

// 英文原文 → 中文。新增介面文字時，在這裡加一行就會翻譯；沒加就顯示英文。
const std::unordered_map<std::string_view, const char*>& table() {
    static const std::unordered_map<std::string_view, const char*> translations = {
        {"Play", "播放"},
        {"Stop", "停止"},
        {"Space", "空白鍵"},
        {"Drag to change tempo, Ctrl+click to type a value", "拖曳調整速度，Ctrl + 點一下可以直接輸入數字"},
        {"Loop pattern", "循環 Pattern"},
        {"Repeat the selected pattern", "一直重複播放選取的 Pattern"},
        {"Play all", "全部播放"},
        {"Play every pattern in list order, then start again", "照列表順序播放所有 Pattern，播完從頭再來"},
        {"Song", "歌曲"},
        {"Add bars to the song first (+ Add bar)", "請先在歌曲加入小節（+ 加入小節）"},
        {"Play the song bar by bar, then start again", "照歌曲一小節一小節播放，播完從頭再來"},
        {"Bar %d/%d  %s  %2d/16", "第 %d/%d 小節  %s  %2d/16"},
        {"Stopped", "已停止"},
        {"Tap tempo (T): tap along with the beat a few times to set the BPM", "Tap tempo（T 鍵）：跟著拍子敲幾下，自動設定 BPM"},
        {"Click", "節拍器"},
        {"Metronome: a click on every beat, higher on the first beat", "節拍器：每一拍響一聲，每小節第一拍比較高"},
        {"Mute: silence this track", "靜音：這條音軌不發聲"},
        {"Solo: hear only the soloed tracks", "獨奏：只聽按了 S 的音軌"},
        {"Swing: delays every second step for a shuffled groove. 50% = straight", "Swing 律動：每兩格的第二格晚一點出來，節奏有搖擺感。50% = 不搖擺"},
        {"Delete pattern?", "刪除 Pattern？"},
        {"Patterns", "Pattern 列表"},
        {"New", "新增"},
        {"Add a pattern with the default drum kit", "新增一個預設鼓組的 Pattern"},
        {"Copy", "複製"},
        {"Duplicate the selected pattern (steps, sounds and volumes)", "複製選取的 Pattern（格子、音色、音量都一樣）"},
        {"Delete", "刪除"},
        {"Move up", "上移"},
        {"Move down", "下移"},
        {"Selected pattern", "選取的 Pattern"},
        {"Rename the selected pattern", "幫選取的 Pattern 改名"},
        {"%d tracks, %d steps on", "%d 條音軌，%d 格打開"},
        {"Delete \"%s\"?", "刪除「%s」？"},
        {"You can undo this with Ctrl+Z.", "可以用 Ctrl+Z 復原。"},
        {"Cancel", "取消"},
        {"Pads", "打擊墊"},
        {"Rec ON", "錄音中"},
        {"Rec", "錄音"},
        {"Ctrl+R. While playing, pad hits are written into the playing pattern,\non the nearest step.", "Ctrl+R。播放中敲打擊墊，會寫進正在播的 Pattern\n（對齊到最近的格子）。"},
        {"keys 1-4 Q-R A-F Z-V", "按鍵 1-4 Q-R A-F Z-V"},
        {"Save changes?", "要儲存變更嗎？"},
        {"File", "檔案"},
        {"New project", "開新專案"},
        {"Open...", "開啟舊檔..."},
        {"Save", "儲存"},
        {"Save as...", "另存新檔..."},
        {"Exit", "結束"},
        {"Edit", "編輯"},
        {"Undo", "復原"},
        {"Redo", "重做"},
        {"Language", "語言"},
        {"Do you want to save the changes to \"%s\"?", "要儲存對「%s」的變更嗎？"},
        {"If you don't save, your changes will be lost.", "不儲存的話，這些變更會消失。"},
        {"Don't save", "不儲存"},
        {"OK", "確定"},
        {"Untitled", "未命名"},
        {"Not available", "無法使用"},
        {"Open / save dialogs are only available on Windows.", "開啟 / 儲存檔案的視窗只支援 Windows。"},
        {"These sound files could not be found, so their tracks are silent:\n", "找不到這些音檔，對應的音軌不會發出聲音：\n"},
        {"Some sounds are missing", "有些音檔找不到"},
        {"Could not open the project", "無法開啟專案"},
        {"Could not save the project", "無法儲存專案"},
        {"Could not undo", "無法復原"},
        {"  Playing: song editing is locked.", "  播放中：歌曲不能編輯。"},
        {"  %d bars  -  click a bar: use the selected pattern,  drag: reorder,  right-click: remove", "  %d 小節  -  點小節：換成選取的 Pattern，拖曳：調整順序，右鍵：刪除"},
        {"+ Add bar", "+ 加入小節"},
        {"Clear", "清空"},
        {"Add \"%s\" (the selected pattern) at the end of the song", "把「%s」（選取的 Pattern）加到歌曲最後"},
        {"No bars yet - select a pattern on the left, then press + Add bar.", "還沒有小節：先在左邊選一個 Pattern，再按「+ 加入小節」。"},
        {"Bar %d: %s", "第 %d 小節：%s"},
        {"Delete track?", "刪除音軌？"},
        {"Load .wav from path", "從路徑載入 .wav"},
        {"Pattern editor", "Pattern 編輯"},
        {"  %d tracks  -  left-click a square: on / off,  right-click: velocity", "  %d 條音軌  -  左鍵點格子：開 / 關，右鍵：力度和機率"},
        {"Playing: adding, deleting, moving and loading tracks is locked. Steps and volume stay live.", "播放中：新增、刪除、移動音軌和載入音色已鎖定；格子和音量可以即時調整。"},
        {"This pattern has no tracks yet. Add one below.", "這個 Pattern 還沒有音軌，請在下方新增。"},
        {"Track", "音軌"},
        {"Sound", "音色"},
        {"Volume", "音量"},
        {"Steps", "格子"},
        {"Load", "載入"},
        {"Choose a .wav file for this track", "幫這條音軌選一個 .wav 檔"},
        {"%s\n%.2f s\nRecorded pitch: %s", "%s\n%.2f 秒\n取樣音高：%s"},
        {"(no sound)", "（沒有音色）"},
        {"Vol %.0f", "音量 %.0f"},
        {"Notes", "音符"},
        {"Preview", "試聽"},
        {"Step %d  %s  velocity %d  chance %d%%", "第 %d 格  %s  力度 %d  機率 %d%%"},
        {"Chance", "機率"},
        {"Right-click: Euclidean rhythm", "右鍵：Euclidean 節奏產生器"},
        {"Euclidean rhythm - %s", "Euclidean 節奏 - %s"},
        {"Spread the hits as evenly as possible over 16 steps", "把幾下平均分散在 16 格裡"},
        {"Hits", "打幾下"},
        {"Rotate", "旋轉"},
        {"on", "開"},
        {"off", "關"},
        {"%s - step %d", "%s - 第 %d 格"},
        {"Velocity", "力度"},
        {"Turn off", "關閉"},
        {"Turn on", "打開"},
        {"New track name", "新音軌名稱"},
        {"+ Add track", "+ 新增音軌"},
        {"Added \"", "已新增「"},
        {"\". Click Load to give it a sound.", "」，按「載入」幫它選音色。"},
        {"+ Add track from .wav...", "+ 從 .wav 新增音軌..."},
        {"+ Add melody track", "+ 新增旋律音軌"},
        {"Clear all steps", "清除所有格子"},
        {"Cleared every step in \"", "已清除「"},
        {"\".", "」。"},
        {"Delete track \"%s\"?", "刪除音軌「%s」？"},
        {"Its sound, volume and all 16 steps will be removed.", "它的音色、音量和 16 格都會被移除（可以用 Ctrl+Z 復原）。"},
        {"Deleted \"", "已刪除「"},
        {"Loaded \"", "已把「"},
        {"\" into \"", "」載入到「"},
        {"Could not load \"", "無法載入「"},
        {"\". Is it a valid .wav file?", "」，它是正確的 .wav 檔嗎？"},
        {"Added melody track \"", "已新增旋律音軌「"},
        {"\". Its sample is treated as C4 - change \"Sample pitch\" in the piano roll if it is another note.", "」。取樣會被當成 C4，如果是別的音，請在鋼琴捲軸改「取樣音高」。"},
        {"\" from \"", "」，來自「"},
        {"Path to a .wav file:", ".wav 檔的路徑："},
        {"%d notes, %s - %s\nClick to edit in the piano roll", "%d 個音符，%s - %s\n點一下在鋼琴捲軸編輯"},
        {"Built-in sounds", "內建音色"},
        {"Bass     (C2 - B3)", "貝斯     (C2 - B3)"},
        {"Guitar   (C3 - B4)", "吉他     (C3 - B4)"},
        {"From a single-note .wav...", "從單音 .wav..."},
        {"Empty (load a sound later)", "空的（之後再載入音色）"},
        {"Added an empty melody track. Click Load to give it a sound.", "已新增空的旋律音軌，按「載入」幫它選音色。"},
        {"\". Click Notes to open the piano roll.", "」，按「音符」打開鋼琴捲軸。"},
        {"\", but the built-in sound ", "」，但是找不到內建音色 "},
        {" was not found.", "。"},
        {"Piano roll - %s###pianoRoll", "鋼琴捲軸 - %s###pianoRoll"},
        {"Range", "音域"},
        {"Moves the whole two-octave range (and every note) up or down", "把兩個八度的音域（連同所有音符）往上或往下移"},
        {"Sample pitch", "取樣音高"},
        {"Which note the loaded .wav plays by itself.\nBuilt-in: Bass = C3, Guitar = C4", "載入的 .wav 本身是什麼音。\n內建：貝斯 = C3，吉他 = C4"},
        {"Clear notes", "清除音符"},
        {"Left-click: add a note, drag right: longer, right-click: delete, click a key: listen", "左鍵：新增音符，往右拖：拉長，右鍵：刪除，點琴鍵：試聽"},
        {"This track has no sound yet - click Load in the editor.", "這條音軌還沒有音色：請在編輯區按「載入」。"},
        {"%s  -  step %d", "%s  -  第 %d 格"},
        {"%s  -  click to listen", "%s  -  點一下試聽"},
    };
    return translations;
}

}  // namespace

void setLanguage(Language language) { current = language; }

Language getLanguage() { return current; }

const char* tr(const char* english) {
    if (current == Language::English || english == nullptr) {
        return english;
    }
    const auto found = table().find(english);
    return found != table().end() ? found->second : english;
}

bool hasTranslation(const char* english) { return english != nullptr && table().count(english) > 0; }

}  // namespace lang
