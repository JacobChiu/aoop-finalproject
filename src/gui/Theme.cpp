#include "gui/Theme.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace theme {

void apply() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding    = 0.f;
    style.WindowBorderSize  = 0.f;
    style.FrameRounding     = 4.f;
    style.GrabRounding      = 4.f;
    style.FramePadding      = ImVec2(10.f, 6.f);
    style.ItemSpacing       = ImVec2(8.f, 8.f);
    style.WindowPadding     = ImVec2(14.f, 12.f);
    style.Colors[ImGuiCol_WindowBg]         = ImVec4(0.13f, 0.13f, 0.16f, 1.f);
    style.Colors[ImGuiCol_ChildBg]          = ImVec4(0.11f, 0.11f, 0.13f, 1.f);
    style.Colors[ImGuiCol_TitleBg]          = ImVec4(0.09f, 0.09f, 0.11f, 1.f);
    style.Colors[ImGuiCol_TitleBgActive]    = ImVec4(0.09f, 0.09f, 0.11f, 1.f);
    style.Colors[ImGuiCol_Header]           = ImVec4(0.98f, 0.55f, 0.16f, 0.35f);
    style.Colors[ImGuiCol_HeaderHovered]    = ImVec4(0.98f, 0.55f, 0.16f, 0.50f);
    style.Colors[ImGuiCol_HeaderActive]     = ImVec4(0.98f, 0.55f, 0.16f, 0.65f);
    style.Colors[ImGuiCol_SliderGrab]       = kAccent;
    style.Colors[ImGuiCol_SliderGrabActive] = kAccentHover;
    style.Colors[ImGuiCol_CheckMark]        = kAccent;
    style.Colors[ImGuiCol_FrameBg]          = ImVec4(0.20f, 0.20f, 0.24f, 1.f);
    style.Colors[ImGuiCol_FrameBgHovered]   = ImVec4(0.26f, 0.26f, 0.31f, 1.f);
    style.Colors[ImGuiCol_FrameBgActive]    = ImVec4(0.30f, 0.30f, 0.36f, 1.f);
    style.Colors[ImGuiCol_Button]           = ImVec4(0.24f, 0.24f, 0.29f, 1.f);
    style.Colors[ImGuiCol_ButtonHovered]    = ImVec4(0.32f, 0.32f, 0.38f, 1.f);
    style.Colors[ImGuiCol_ButtonActive]     = ImVec4(0.38f, 0.38f, 0.45f, 1.f);
}

void loadFonts() {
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
        if (std::filesystem::exists(path, ec) && io.Fonts->AddFontFromFileTTF(path, 18.f) != nullptr) {
            latinLoaded = true;
            break;
        }
    }
    if (!latinLoaded) {
        ImFontConfig config;
        config.SizePixels = 16.f;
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
        ImFontConfig merge;
        merge.MergeMode   = true;
        merge.FontNo      = font.index;
        merge.OversampleH = 1;   // 中文字很多，不做水平超取樣，字型貼圖小一半、開程式比較快
        merge.PixelSnapH  = true;
        if (io.Fonts->AddFontFromFileTTF(font.path, 18.f, &merge, io.Fonts->GetGlyphRangesChineseFull()) !=
            nullptr) {
            break;
        }
    }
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
