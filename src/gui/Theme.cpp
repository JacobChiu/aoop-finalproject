#include "gui/Theme.h"

#include <algorithm>
#include <initializer_list>
#include <filesystem>
#include <system_error>

namespace theme {

namespace {
ImFont* gLcdFont      = nullptr;
ImFont* gLcdSmallFont = nullptr;
ImFont* gSmallFont    = nullptr;

ImVec4 rgb(int hex) {
    return ImVec4(static_cast<float>((hex >> 16) & 0xFF) / 255.f, static_cast<float>((hex >> 8) & 0xFF) / 255.f,
                  static_cast<float>(hex & 0xFF) / 255.f, 1.f);
}

// 介面縮放（組員 B）：字型用「縮放倍數」的密度畫，放大到螢幕上的真實像素時才不會糊
float gDensity = 1.f;

ImFontConfig fontConfig() {
    ImFontConfig config;
    config.RasterizerDensity = gDensity;
    return config;
}

// 載入第一個找得到的字型檔；都找不到回傳 nullptr
ImFont* loadFirst(std::initializer_list<const char*> paths, float size) {
    for (const char* path : paths) {
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) {
            ImFontConfig config = fontConfig();
            if (ImFont* font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path, size, &config)) {
                return font;
            }
        }
    }
    return nullptr;
}
}  // namespace

ImVec4 trackColor(int index) {
    static const ImVec4 kColors[] = {rgb(0xEF5350), rgb(0xFF9838), rgb(0xF5C842), rgb(0x66CC6E),
                                     rgb(0x3EC6C6), rgb(0x5B8DEF), rgb(0x9C6FEA), rgb(0xEA6AB0)};
    constexpr int kCount = static_cast<int>(sizeof(kColors) / sizeof(kColors[0]));
    return kColors[((index % kCount) + kCount) % kCount];
}

ImVec4 beatGroupColor(int group) {
    static const ImVec4 kColors[] = {rgb(0xE0483A), rgb(0xF08A24), rgb(0xF2C230), rgb(0xEBE4D2)};
    return kColors[((group % 4) + 4) % 4];
}

ImVec4 patternColor(int index) {
    // 整個介面只有一組 8 色。Pattern 從藍色開始、每次跳 3 色，相鄰的 Pattern 顏色差很多
    return trackColor(5 + index * 3);
}

ImVec4 mix(const ImVec4& a, const ImVec4& b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

ImVec4 lighten(const ImVec4& c, float amount) {
    return ImVec4(std::min(c.x + amount, 1.f), std::min(c.y + amount, 1.f), std::min(c.z + amount, 1.f), c.w);
}

ImVec4 withAlpha(const ImVec4& c, float alpha) { return ImVec4(c.x, c.y, c.z, alpha); }

ImFont* lcdFont() { return gLcdFont != nullptr ? gLcdFont : ImGui::GetFont(); }
ImFont* lcdSmallFont() { return gLcdSmallFont != nullptr ? gLcdSmallFont : ImGui::GetFont(); }
ImFont* smallFont() { return gSmallFont != nullptr ? gSmallFont : ImGui::GetFont(); }

void apply() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding    = 0.f;
    style.WindowBorderSize  = 1.f;
    style.ChildRounding     = kRadius;
    style.FrameRounding     = kRadius;
    style.GrabRounding      = kRadiusSmall;
    style.PopupRounding     = kRadiusLarge;
    style.ScrollbarRounding = kRadius;
    style.TabRounding       = kRadius;
    style.FrameBorderSize   = 1.f;    // 輸入框是「凹進去」的：深色 + 一圈細框
    style.PopupBorderSize   = 1.f;
    style.FramePadding      = ImVec2(10.f, 5.f);
    style.ItemSpacing       = ImVec2(8.f, 7.f);
    style.WindowPadding     = ImVec2(14.f, 10.f);
    style.ScrollbarSize     = 12.f;
    style.WindowTitleAlign  = ImVec2(0.f, 0.5f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = kText;
    c[ImGuiCol_TextDisabled]         = kMutedText;
    c[ImGuiCol_WindowBg]             = kPanel;
    c[ImGuiCol_ChildBg]              = kInset;   // 列表、歌曲列、音軌表格都是同一種「凹槽」
    c[ImGuiCol_PopupBg]              = rgb(0x1E2025);
    c[ImGuiCol_Border]               = kBorder;
    c[ImGuiCol_MenuBarBg]            = kBackground;
    c[ImGuiCol_TitleBg]              = kBackground;
    c[ImGuiCol_TitleBgActive]        = kBackground;
    c[ImGuiCol_TitleBgCollapsed]     = kBackground;
    c[ImGuiCol_Header]               = ImVec4(1.f, 1.f, 1.f, 0.07f);   // 選取的列：淡淡的亮底，不搶顏色
    c[ImGuiCol_HeaderHovered]        = ImVec4(1.f, 1.f, 1.f, 0.05f);
    c[ImGuiCol_HeaderActive]         = ImVec4(1.f, 1.f, 1.f, 0.10f);
    c[ImGuiCol_SliderGrab]           = kAccent;
    c[ImGuiCol_SliderGrabActive]     = kAccentHover;
    c[ImGuiCol_CheckMark]            = kAccent;
    c[ImGuiCol_FrameBg]              = kInset;
    c[ImGuiCol_FrameBgHovered]       = rgb(0x15171B);
    c[ImGuiCol_FrameBgActive]        = rgb(0x1A1C21);
    c[ImGuiCol_Button]               = kPanelRaised;
    c[ImGuiCol_ButtonHovered]        = rgb(0x30343C);
    c[ImGuiCol_ButtonActive]         = rgb(0x3A3F48);
    c[ImGuiCol_Separator]            = kBorder;
    c[ImGuiCol_TableHeaderBg]        = kPanel;
    c[ImGuiCol_TableBorderLight]     = kBorder;
    c[ImGuiCol_TableBorderStrong]    = kBorder;
    c[ImGuiCol_TableRowBg]           = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(1.f, 1.f, 1.f, 0.018f);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.f, 0.f, 0.f, 0.f);
    c[ImGuiCol_ScrollbarGrab]        = rgb(0x2E3238);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(0x3A3F47);
    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.f, 0.f, 0.f, 0.55f);
}

void loadFonts(float density) {
    gDensity    = std::clamp(density, 1.f, 3.f);
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    // 1. 英文字型
    const char* const latinFonts[] = {
        "C:/Windows/Fonts/segoeui.ttf",                       // Windows
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",    // Linux（測試用）
    };
    bool latinLoaded = false;
    for (const char* path : latinFonts) {
        std::error_code ec;
        ImFontConfig config = fontConfig();
        if (std::filesystem::exists(path, ec) && io.Fonts->AddFontFromFileTTF(path, 18.f, &config) != nullptr) {
            latinLoaded = true;
            break;
        }
    }
    if (!latinLoaded) {
        ImFontConfig config = fontConfig();
        config.SizePixels   = 16.f;
        io.Fonts->AddFontDefault(&config);   // 都找不到：用 ImGui 內建字型
    }

    // 2. 中文字型「合併」進去：英文字用上面的字型，中文字用這個（名稱、按鈕都能顯示中文）
    struct CjkFont {
        const char* path;
        int         index;   // .ttc 裡面的第幾個字型
    };
    const CjkFont cjkFonts[] = {
        {"C:/Windows/Fonts/msjh.ttc", 0},                                  // 微軟正黑體（Windows）
        {"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 3},     // Noto Sans CJK TC（Linux 測試用）
    };
    for (const CjkFont& font : cjkFonts) {
        std::error_code ec;
        if (!std::filesystem::exists(font.path, ec)) {
            continue;
        }
        ImFontConfig merge = fontConfig();
        merge.MergeMode    = true;
        merge.FontNo      = font.index;
        merge.PixelSnapH  = true;   // 字寬對齊整數像素（FreeType 繪製，不用超取樣）
        if (io.Fonts->AddFontFromFileTTF(font.path, 18.f, &merge, io.Fonts->GetGlyphRangesChineseFull()) !=
            nullptr) {
            break;
        }
    }

    // 3. LCD 用等寬字、旋鈕標籤用小字（只有英文和數字，字型貼圖很小）
    gLcdFont      = loadFirst({"C:/Windows/Fonts/consolab.ttf", "C:/Windows/Fonts/consola.ttf",
                               "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"},
                              32.f);
    gLcdSmallFont = loadFirst({"C:/Windows/Fonts/consola.ttf",
                               "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"},
                              14.f);
    gSmallFont    = loadFirst({"C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/segoeui.ttf",
                               "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"},
                              12.f);
}

void pushButtonColors(const ImVec4& color) {
    const auto lighten = [](const ImVec4& c, float amount) {
        return ImVec4(std::min(c.x + amount, 1.f), std::min(c.y + amount, 1.f),
                      std::min(c.z + amount, 1.f), c.w);
    };
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, lighten(color, 0.08f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, lighten(color, 0.16f));
}

}  // namespace theme
