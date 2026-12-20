#pragma once

#include <imgui.h>

// =============================================================================
// Widgets —— 鼓機外觀的小元件（負責人：組員 B 邱禹峰）
//
// ImGui 內建的是一般的按鈕和滑桿；這裡用 ImDrawList 自己畫出「像樂器」的元件：
// 旋鈕、圖示按鈕、步進格子、LCD 資訊窗。每個元件的操作方式和 ImGui 一樣
// （回傳 true 代表這一幀被按下 / 值有改變），所以呼叫的程式不用改寫邏輯。
// =============================================================================
namespace widgets {

enum class Icon { None, Play, Stop, Record, Speaker, More, Close, Up, Down, Plus, Copy, Trash, Wave, Note };

// 按鈕的種類：
//   Normal  —— 像實體機器的按鍵：上亮下暗的漸層、上緣一條反光、下面一點陰影，按下去會往下沉
//   Primary —— 主要動作（橘色鍵帽）
//   Danger  —— 會刪東西的動作（紅字，滑過去才帶紅色）
//   Ghost   —— 次要動作（平常只有字，滑過去才浮出底色）
enum class ButtonKind { Normal, Primary, Danger, Ghost };

// 「+ Add track」這種文字配上 Plus 圖示時，去掉前面重複的 "+ "
const char* withoutPlus(const char* label);

// 鍵帽按鈕（可以加圖示）。size 是 0 的那一邊自動算
bool button(const char* label, const ImVec2& size = ImVec2(0.f, 0.f), ButtonKind kind = ButtonKind::Normal,
            Icon icon = Icon::None);

// 只有圖示的方形鍵帽。active = 亮起（例如錄音中、播放中）
bool iconButton(const char* id, Icon icon, float size, const ImVec4& color, bool active = false);

// 開關：鍵帽左邊一顆 LED，打開時亮起並帶光暈（節拍器……）
bool ledToggle(const char* label, bool on, const ImVec4& ledColor, const ImVec2& size = ImVec2(0.f, 0.f));

// 小方形開關：打開時整顆鍵帽變成 onColor（Mute、Solo）
bool toggleButton(const char* label, bool on, const ImVec4& onColor, const ImVec2& size = ImVec2(0.f, 0.f));

// 面板標題（取代 ImGui 的標題列）：左邊一小條顏色、標題、右邊可以放一段灰色的說明
// 高度和原本的標題列一樣（字高 + FramePadding.y × 2），所以各面板的版面計算不用改
void panelHeader(const char* title, const ImVec4& accent, const char* note = nullptr,
                 const ImVec4& noteColor = ImVec4(0.f, 0.f, 0.f, 0.f));   // noteColor 透明 = 灰色

// 歌曲列的小節方塊：深色鍵帽，上緣一條 Pattern 的顏色（和音軌左邊的色條同一個語言）。
// 回傳 true = 左鍵按下；字由呼叫的人畫在 GetItemRect 上
bool colorKey(const char* id, const ImVec2& size, const ImVec4& color);

// 小標籤（全大寫英文、小字、灰色），像機器面板上印的字
void caption(const char* text);
inline constexpr ImGuiWindowFlags kHeaderlessPanel = ImGuiWindowFlags_NoTitleBar;

// 旋鈕：上下拖曳改值（按住 Shift 微調），雙擊回到預設值。bipolar = 從中間往兩邊（Pan）
// format 用來顯示提示，例如 "%.0f%%"。回傳 true 代表值改了。
bool knob(const char* id, float* value, float min, float max, float defaultValue, const char* format,
          const ImVec4& color, bool bipolar = false, float radius = 0.f);
bool knobInt(const char* id, int* value, int min, int max, int defaultValue, const char* format,
             const ImVec4& color, float radius = 0.f, bool bipolar = false);

// 一個步進格子的外觀
struct StepLook {
    ImVec4 color;               // 這條音軌的顏色
    bool   on        = false;
    float  strength  = 1.f;     // 力度 0~1：越大越亮
    int    beatGroup = 0;       // 第幾組（0~3），關著的時候帶一點 808 的顏色
    bool   playhead  = false;   // 正在播這一格
    bool   chance    = false;   // 機率低於 100%：右上角小三角形
    int    ratchet   = 1;       // 連打幾下：2~4 時底部畫幾個小點
    int    conditionA = 1;      // 條件觸發 A:B：B > 1 時左上角寫小小的「A:B」
    int    conditionB = 1;
};
// 回傳 true = 左鍵按下。右鍵選單照常用 ImGui::BeginPopupContextItem() 接在後面
bool stepPad(const char* id, const StepLook& look, const ImVec2& size);
// 只畫外觀（打擊墊也用同一個畫法，格子和打擊墊看起來是同一種按鍵）
void drawPadSurface(const ImVec2& min, const ImVec2& max, const StepLook& look, bool hovered, float rounding);

// 分段選擇（像實體機器上一排互斥的按鈕）。disabled、tooltips 可以是 nullptr
bool segmented(const char* id, const char* const* labels, int count, int* selected, const bool* disabled = nullptr,
               const char* const* tooltips = nullptr);

// 旋鈕下面加一行小標籤（像機器面板上印的字），整塊置中
bool labeledKnobInt(const char* id, const char* label, int* value, int min, int max, int defaultValue,
                    const char* format, const ImVec4& color, float radius = 0.f);

// LCD 資訊窗：在目前位置保留一塊 size 的區域，畫好底色，回傳左上角（給呼叫的人在裡面寫字）
ImVec2 beginLcd(const ImVec2& size);

// 在 LCD 裡畫 16 個小燈（目前那一格最亮）
void lcdStepLights(const ImVec2& pos, float width, int currentStep, bool playing);

}  // namespace widgets
