#include "gui/Widgets.h"

#include "gui/Theme.h"

#include <imgui_internal.h>   // ImGui::GetItemFlags()：知道元件是不是被停用

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace widgets {

namespace {

constexpr float kPi = 3.14159265f;
// 旋鈕從左下（135°）轉到右下（405°），共 270°
constexpr float kKnobStart = kPi * 0.75f;
constexpr float kKnobSweep = kPi * 1.5f;

void drawIcon(ImDrawList* draw, Icon icon, const ImVec2& center, float s, ImU32 color) {
    const float line = std::max(1.5f, s * 0.11f);
    switch (icon) {
        case Icon::None:
            break;
        case Icon::Plus:
            draw->AddLine(ImVec2(center.x - s * 0.30f, center.y), ImVec2(center.x + s * 0.30f, center.y), color, line);
            draw->AddLine(ImVec2(center.x, center.y - s * 0.30f), ImVec2(center.x, center.y + s * 0.30f), color, line);
            break;
        case Icon::Copy:   // 兩張疊在一起的紙
            draw->AddRect(ImVec2(center.x - s * 0.34f, center.y - s * 0.20f), ImVec2(center.x + s * 0.14f, center.y + s * 0.34f),
                          color, s * 0.06f, 0, line);
            draw->AddRect(ImVec2(center.x - s * 0.14f, center.y - s * 0.38f), ImVec2(center.x + s * 0.34f, center.y + s * 0.14f),
                          color, s * 0.06f, 0, line);
            break;
        case Icon::Trash:
            draw->AddLine(ImVec2(center.x - s * 0.34f, center.y - s * 0.24f), ImVec2(center.x + s * 0.34f, center.y - s * 0.24f),
                          color, line);
            draw->AddLine(ImVec2(center.x - s * 0.10f, center.y - s * 0.34f), ImVec2(center.x + s * 0.10f, center.y - s * 0.34f),
                          color, line);
            draw->AddRect(ImVec2(center.x - s * 0.24f, center.y - s * 0.16f), ImVec2(center.x + s * 0.24f, center.y + s * 0.38f),
                          color, s * 0.06f, 0, line);
            break;
        case Icon::Wave:   // 聲音波形：幾條高低不同的直線
            for (int i = -2; i <= 2; ++i) {
                const float h = s * (i == 0 ? 0.36f : (i == -1 || i == 1) ? 0.24f : 0.12f);
                const float x = center.x + static_cast<float>(i) * s * 0.17f;
                draw->AddLine(ImVec2(x, center.y - h), ImVec2(x, center.y + h), color, line);
            }
            break;
        case Icon::Note:   // 音符
            draw->AddCircleFilled(ImVec2(center.x - s * 0.12f, center.y + s * 0.22f), s * 0.15f, color, 12);
            draw->AddLine(ImVec2(center.x + s * 0.02f, center.y + s * 0.22f), ImVec2(center.x + s * 0.02f, center.y - s * 0.36f),
                          color, line);
            draw->AddLine(ImVec2(center.x + s * 0.02f, center.y - s * 0.36f), ImVec2(center.x + s * 0.26f, center.y - s * 0.22f),
                          color, line);
            break;
        case Icon::Play:
            draw->AddTriangleFilled(ImVec2(center.x - s * 0.32f, center.y - s * 0.40f),
                                    ImVec2(center.x - s * 0.32f, center.y + s * 0.40f),
                                    ImVec2(center.x + s * 0.42f, center.y), color);
            break;
        case Icon::Stop:
            draw->AddRectFilled(ImVec2(center.x - s * 0.33f, center.y - s * 0.33f),
                                ImVec2(center.x + s * 0.33f, center.y + s * 0.33f), color, s * 0.06f);
            break;
        case Icon::Record:
            draw->AddCircleFilled(center, s * 0.34f, color, 24);
            break;
        case Icon::Speaker:
            draw->AddRectFilled(ImVec2(center.x - s * 0.42f, center.y - s * 0.16f),
                                ImVec2(center.x - s * 0.18f, center.y + s * 0.16f), color);
            draw->AddTriangleFilled(ImVec2(center.x - s * 0.20f, center.y - s * 0.16f),
                                    ImVec2(center.x + s * 0.08f, center.y - s * 0.42f),
                                    ImVec2(center.x + s * 0.08f, center.y + s * 0.42f), color);
            draw->AddTriangleFilled(ImVec2(center.x - s * 0.20f, center.y + s * 0.16f),
                                    ImVec2(center.x - s * 0.20f, center.y - s * 0.16f),
                                    ImVec2(center.x + s * 0.08f, center.y + s * 0.42f), color);
            draw->PathArcTo(ImVec2(center.x + s * 0.06f, center.y), s * 0.30f, -0.8f, 0.8f, 10);
            draw->PathStroke(color, 0, s * 0.08f);
            break;
        case Icon::More:
            for (int i = -1; i <= 1; ++i) {
                draw->AddCircleFilled(ImVec2(center.x + static_cast<float>(i) * s * 0.28f, center.y), s * 0.08f,
                                      color, 12);
            }
            break;
        case Icon::Close:
            draw->AddLine(ImVec2(center.x - s * 0.25f, center.y - s * 0.25f),
                          ImVec2(center.x + s * 0.25f, center.y + s * 0.25f), color, s * 0.09f);
            draw->AddLine(ImVec2(center.x + s * 0.25f, center.y - s * 0.25f),
                          ImVec2(center.x - s * 0.25f, center.y + s * 0.25f), color, s * 0.09f);
            break;
        case Icon::Up:
        case Icon::Down: {
            const float dir = icon == Icon::Up ? -1.f : 1.f;
            draw->AddTriangleFilled(ImVec2(center.x - s * 0.26f, center.y - dir * s * 0.13f),
                                    ImVec2(center.x + s * 0.26f, center.y - dir * s * 0.13f),
                                    ImVec2(center.x, center.y + dir * s * 0.17f), color);
            break;
        }
    }
}


// 鍵帽：上亮下暗的漸層 + 上緣反光 + 下方陰影；按住時整顆往下沉 1 像素
// 回傳鍵帽實際的範圍（按下時往下移），給呼叫的人在上面畫字或圖示
ImRect drawKeycap(ImVec2 min, ImVec2 max, ImVec4 base, bool hovered, bool held, bool enabled, float rounding) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (!enabled) {
        base = theme::mix(base, theme::kPanel, 0.55f);
    } else if (held) {
        base = theme::mix(base, ImVec4(0.f, 0.f, 0.f, 1.f), 0.12f);
    } else if (hovered) {
        base = theme::lighten(base, 0.035f);
    }
    // 陰影（按下去時陰影變短，像鍵帽壓下去）
    const float drop = held ? 0.5f : 2.f;
    draw->AddRectFilled(ImVec2(min.x, min.y + drop), ImVec2(max.x, max.y + drop),
                        theme::u32(ImVec4(0.f, 0.f, 0.f, enabled ? 0.45f : 0.2f)), rounding);
    if (held) {
        min.y += 1.f;
        max.y += 1.f;
    }
    // 本體：上亮下暗
    const int start = draw->VtxBuffer.Size;
    draw->AddRectFilled(min, max, IM_COL32_WHITE, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, start, draw->VtxBuffer.Size, min, ImVec2(min.x, max.y),
                                                  theme::u32(theme::lighten(base, held ? 0.01f : 0.05f)),
                                                  theme::u32(theme::mix(base, ImVec4(0.f, 0.f, 0.f, 1.f), 0.10f)));
    // 外框與上緣反光
    draw->AddRect(min, max, theme::u32(ImVec4(0.f, 0.f, 0.f, 0.55f)), rounding);
    if (!held) {
        draw->AddLine(ImVec2(min.x + rounding, min.y + 1.f), ImVec2(max.x - rounding, min.y + 1.f),
                      theme::u32(ImVec4(1.f, 1.f, 1.f, enabled ? 0.10f : 0.04f)));
    }
    return ImRect(min, max);
}

bool isEnabled() { return (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) == 0; }

void drawLed(const ImVec2& center, float radius, const ImVec4& color, bool on) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (on) {
        draw->AddCircleFilled(center, radius * 2.4f, theme::u32(theme::withAlpha(color, 0.18f)), 20);
        draw->AddCircleFilled(center, radius * 1.6f, theme::u32(theme::withAlpha(color, 0.28f)), 20);
        draw->AddCircleFilled(center, radius, theme::u32(color), 16);
        draw->AddCircleFilled(ImVec2(center.x - radius * 0.3f, center.y - radius * 0.3f), radius * 0.35f,
                              theme::u32(ImVec4(1.f, 1.f, 1.f, 0.7f)), 10);   // 小反光點
    } else {
        draw->AddCircleFilled(center, radius, theme::u32(theme::mix(theme::kStepOff, color, 0.18f)), 16);
        draw->AddCircle(center, radius, theme::u32(ImVec4(0.f, 0.f, 0.f, 0.6f)), 16);
    }
}

}  // namespace

const char* withoutPlus(const char* label) {
    return (label[0] == '+' && label[1] == ' ') ? label + 2 : label;
}

bool button(const char* label, const ImVec2& sizeArg, ButtonKind kind, Icon icon) {
    const char*  textEnd  = ImGui::FindRenderedTextEnd(label);
    const ImVec2 textSize = ImGui::CalcTextSize(label, textEnd);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float  iconSize = icon == Icon::None ? 0.f : ImGui::GetFontSize() * 0.9f;
    const float  iconGap  = (icon != Icon::None && textSize.x > 0.f) ? 6.f : 0.f;
    const float  content  = iconSize + iconGap + textSize.x;
    ImVec2       size(sizeArg.x > 0.f ? sizeArg.x : content + style.FramePadding.x * 2.f,
                      sizeArg.y > 0.f ? sizeArg.y : ImGui::GetFrameHeight());
    if (sizeArg.x < 0.f) {
        size.x = std::max(ImGui::GetContentRegionAvail().x + sizeArg.x, content);
    }

    const bool pressed = ImGui::InvisibleButton(label, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held    = ImGui::IsItemActive();
    const bool enabled = isEnabled();
    ImRect     rect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    ImDrawList* draw   = ImGui::GetWindowDrawList();
    const float round  = theme::kRadius;

    ImVec4 text = theme::kText;
    switch (kind) {
        case ButtonKind::Normal:
            rect = drawKeycap(rect.Min, rect.Max, theme::kPanelRaised, hovered, held, enabled, round);
            break;
        case ButtonKind::Primary:
            rect = drawKeycap(rect.Min, rect.Max, theme::kAccent, hovered, held, enabled, round);
            text = ImVec4(0.08f, 0.06f, 0.05f, 1.f);
            break;
        case ButtonKind::Danger:
            rect = drawKeycap(rect.Min, rect.Max, hovered ? theme::mix(theme::kPanelRaised, theme::kStopButton, 0.25f)
                                                          : theme::kPanelRaised,
                              hovered, held, enabled, round);
            text = theme::lighten(theme::kStopButton, 0.12f);
            break;
        case ButtonKind::Ghost:
            if (enabled && (hovered || held)) {
                draw->AddRectFilled(rect.Min, rect.Max, theme::u32(ImVec4(1.f, 1.f, 1.f, held ? 0.09f : 0.05f)), round);
            }
            text = (enabled && hovered) ? theme::kText : theme::lighten(theme::kMutedText, 0.08f);
            break;
    }
    if (!enabled) {
        text = theme::withAlpha(text, 0.35f);
    }

    // 圖示 + 文字置中
    float x = (rect.Min.x + rect.Max.x - content) * 0.5f;
    const float midY = (rect.Min.y + rect.Max.y) * 0.5f;
    if (icon != Icon::None) {
        drawIcon(draw, icon, ImVec2(x + iconSize * 0.5f, midY), iconSize,
                 theme::u32(kind == ButtonKind::Ghost && enabled ? theme::withAlpha(theme::kAccent, hovered ? 1.f : 0.8f)
                                                                 : text));
        x += iconSize + iconGap;
    }
    draw->AddText(ImVec2(x, midY - textSize.y * 0.5f), theme::u32(text), label, textEnd);
    return pressed;
}

bool iconButton(const char* id, Icon icon, float size, const ImVec4& color, bool active) {
    const bool   pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool   hovered = ImGui::IsItemHovered();
    const bool   held    = ImGui::IsItemActive();
    const bool   enabled = isEnabled();
    const ImRect rect    = drawKeycap(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                      active ? color : theme::kPanelRaised, hovered, held, enabled, theme::kRadius);
    ImDrawList*  draw    = ImGui::GetWindowDrawList();
    if (active) {   // 亮起來時外面一圈光暈
        draw->AddRect(ImVec2(rect.Min.x - 2.f, rect.Min.y - 2.f), ImVec2(rect.Max.x + 2.f, rect.Max.y + 2.f),
                      theme::u32(theme::withAlpha(color, 0.35f)), theme::kRadius + 2.f, 0, 2.f);
    }
    ImVec4 fg = active ? ImVec4(1.f, 1.f, 1.f, 1.f) : color;
    if (!enabled) {
        fg = theme::withAlpha(fg, 0.3f);
    }
    drawIcon(draw, icon, rect.GetCenter(), size * 0.62f, theme::u32(fg));
    return pressed;
}

bool ledToggle(const char* label, bool on, const ImVec4& ledColor, const ImVec2& sizeArg) {
    const char*  textEnd  = ImGui::FindRenderedTextEnd(label);
    const ImVec2 textSize = ImGui::CalcTextSize(label, textEnd);
    const float  led      = 4.f;
    const float  pad      = ImGui::GetStyle().FramePadding.x;
    ImVec2 size(sizeArg.x > 0.f ? sizeArg.x : pad * 2.f + led * 2.f + 8.f + textSize.x,
                sizeArg.y > 0.f ? sizeArg.y : ImGui::GetFrameHeight());
    if (sizeArg.x < 0.f) {   // 負數：用到右邊剩下的寬度
        size.x = ImGui::GetContentRegionAvail().x + sizeArg.x + 1.f;
    }
    const bool   pressed = ImGui::InvisibleButton(label, size);
    const ImRect rect    = drawKeycap(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), theme::kPanelRaised,
                                      ImGui::IsItemHovered(), ImGui::IsItemActive(), isEnabled(), theme::kRadius);
    const float  content = led * 2.f + 8.f + textSize.x;
    const float  x       = (rect.Min.x + rect.Max.x - content) * 0.5f;
    const float  midY    = rect.GetCenter().y;
    drawLed(ImVec2(x + led, midY), led, ledColor, on);
    ImGui::GetWindowDrawList()->AddText(ImVec2(x + led * 2.f + 8.f, midY - textSize.y * 0.5f),
                                        theme::u32(on ? theme::kText : theme::kMutedText), label, textEnd);
    return pressed;
}

bool toggleButton(const char* label, bool on, const ImVec4& onColor, const ImVec2& sizeArg) {
    const char*  textEnd  = ImGui::FindRenderedTextEnd(label);
    const ImVec2 textSize = ImGui::CalcTextSize(label, textEnd);
    const ImVec2 size(sizeArg.x > 0.f ? sizeArg.x : textSize.x + ImGui::GetStyle().FramePadding.x * 2.f,
                      sizeArg.y > 0.f ? sizeArg.y : ImGui::GetFrameHeight());
    const bool   pressed = ImGui::InvisibleButton(label, size);
    const bool   enabled = isEnabled();
    const ImRect rect    = drawKeycap(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                      on ? onColor : theme::kPanelRaised, ImGui::IsItemHovered(),
                                      ImGui::IsItemActive(), enabled, theme::kRadius);
    if (on) {
        ImGui::GetWindowDrawList()->AddRect(ImVec2(rect.Min.x - 1.5f, rect.Min.y - 1.5f),
                                            ImVec2(rect.Max.x + 1.5f, rect.Max.y + 1.5f),
                                            theme::u32(theme::withAlpha(onColor, 0.35f)), theme::kRadius + 1.5f, 0, 1.5f);
    }
    ImVec4 text = on ? ImVec4(0.08f, 0.07f, 0.06f, 1.f) : theme::kText;
    if (!enabled) {
        text = theme::withAlpha(text, 0.35f);
    }
    ImGui::GetWindowDrawList()->AddText(
        ImVec2(rect.GetCenter().x - textSize.x * 0.5f, rect.GetCenter().y - textSize.y * 0.5f), theme::u32(text), label,
        textEnd);
    return pressed;
}

bool colorKey(const char* id, const ImVec2& size, const ImVec4& color) {
    const bool   pressed = ImGui::InvisibleButton(id, size);
    // 鎖定（停用）時也維持原本的樣子：歌曲列播放中還是要看得清楚
    const ImRect rect = drawKeycap(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                   theme::mix(theme::kPanelRaised, color, 0.16f), ImGui::IsItemHovered(),
                                   ImGui::IsItemActive(), true, theme::kRadius);
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(rect.Min.x + 1.f, rect.Min.y + 1.f),
                                              ImVec2(rect.Max.x - 1.f, rect.Min.y + 4.f), theme::u32(color),
                                              theme::kRadius, ImDrawFlags_RoundCornersTop);
    return pressed;
}

void caption(const char* text) {
    ImFont* font = theme::smallFont();
    ImGui::PushFont(font);
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kMutedText);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void panelHeader(const char* title, const ImVec4& accent, const char* note, const ImVec4& noteColor) {
    const ImGuiStyle& style  = ImGui::GetStyle();
    const ImVec2      pos    = ImGui::GetWindowPos();
    const float       width  = ImGui::GetWindowWidth();
    const float       height = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
    ImDrawList*       draw   = ImGui::GetWindowDrawList();

    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), theme::u32(theme::kBackground));
    draw->AddLine(ImVec2(pos.x, pos.y + height - 0.5f), ImVec2(pos.x + width, pos.y + height - 0.5f),
                  theme::u32(theme::kBorder));
    // 左邊一小條顏色（四個面板分別是 808 的紅、橘、黃、米白）
    const float midY = pos.y + height * 0.5f;
    draw->AddRectFilled(ImVec2(pos.x + style.WindowPadding.x, midY - 6.f),
                        ImVec2(pos.x + style.WindowPadding.x + 3.f, midY + 6.f), theme::u32(accent), 1.5f);
    const float textX = pos.x + style.WindowPadding.x + 11.f;
    draw->AddText(ImVec2(textX, midY - ImGui::GetFontSize() * 0.5f), theme::u32(theme::kText), title);
    if (note != nullptr && note[0] != '\0') {
        const float noteW = ImGui::CalcTextSize(note).x;
        draw->AddText(ImVec2(pos.x + width - style.WindowPadding.x - noteW, midY - ImGui::GetFontSize() * 0.5f),
                      theme::u32(noteColor.w > 0.f ? noteColor : theme::kMutedText), note);
    }
    ImGui::SetCursorScreenPos(ImVec2(pos.x + style.WindowPadding.x, pos.y + height + style.WindowPadding.y));
}

bool knob(const char* id, float* value, float min, float max, float defaultValue, const char* format,
          const ImVec4& color, bool bipolar, float radius) {
    if (radius <= 0.f) {
        radius = theme::kKnobRadius;
    }
    const ImVec2 size(radius * 2.f + 8.f, radius * 2.f + 8.f);   // 外圈留位置給刻度點
    ImGui::InvisibleButton(id, size);
    const bool   enabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) == 0;
    const ImVec2 center((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f,
                        (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
    ImGuiIO&     io      = ImGui::GetIO();

    // 上下拖曳：往上變大。拖 160 像素 = 全部範圍；按住 Shift 慢 10 倍
    bool changed = false;
    if (ImGui::IsItemActive() && io.MouseDelta.y != 0.f) {
        const float speed = (max - min) / 160.f * (io.KeyShift ? 0.1f : 1.f);
        const float next  = std::clamp(*value - io.MouseDelta.y * speed, min, max);
        if (next != *value) {
            *value  = next;
            changed = true;
        }
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && *value != defaultValue) {
        *value  = defaultValue;   // 雙擊：回到預設值
        changed = true;
    }

    ImDrawList* draw   = ImGui::GetWindowDrawList();
    const float t      = (max > min) ? (*value - min) / (max - min) : 0.f;
    const float thick  = std::max(2.f, radius * 0.2f);
    const ImVec4 arc   = enabled ? color : theme::withAlpha(color, 0.3f);
    // 外圈的刻度點（最小、中間、最大），像面板上印的刻度
    for (float tick : {0.f, 0.5f, 1.f}) {
        const float angle = kKnobStart + kKnobSweep * tick;
        draw->AddCircleFilled(ImVec2(center.x + std::cos(angle) * (radius + 3.5f), center.y + std::sin(angle) * (radius + 3.5f)),
                              1.f, theme::u32(theme::withAlpha(theme::kMutedText, 0.7f)), 6);
    }
    // 外圈軌道
    draw->PathArcTo(center, radius, kKnobStart, kKnobStart + kKnobSweep, 32);
    draw->PathStroke(theme::u32(theme::kStepOff), 0, thick);
    // 數值弧：一般從最左邊開始；bipolar 從正上方開始
    const float from = bipolar ? kKnobStart + kKnobSweep * 0.5f : kKnobStart;
    const float to   = kKnobStart + kKnobSweep * t;
    if (std::fabs(to - from) > 0.01f) {
        draw->PathArcTo(center, radius, std::min(from, to), std::max(from, to), 32);
        draw->PathStroke(theme::u32(arc), 0, thick);
    }
    // 旋鈕本體與指針
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
    draw->AddCircleFilled(center, radius - thick - 1.5f, theme::u32(hot ? theme::lighten(theme::kPanelRaised, 0.06f)
                                                                         : theme::kPanelRaised), 24);
    const ImVec2 dir(std::cos(to), std::sin(to));
    const float  inner = radius - thick - 1.5f;
    draw->AddLine(ImVec2(center.x + dir.x * inner * 0.25f, center.y + dir.y * inner * 0.25f),
                  ImVec2(center.x + dir.x * inner * 0.9f, center.y + dir.y * inner * 0.9f),
                  theme::u32(enabled ? theme::kText : theme::kMutedText), std::max(1.5f, radius * 0.13f));

    if (ImGui::IsItemActive() || ImGui::IsItemHovered()) {
        ImGui::SetTooltip(format, *value);
    }
    return changed;
}

bool knobInt(const char* id, int* value, int min, int max, int defaultValue, const char* format,
             const ImVec4& color, float radius, bool bipolar) {
    // 拖曳時保留小數，放開後才四捨五入，慢慢拖也轉得動
    ImGuiStorage* storage = ImGui::GetStateStorage();
    const ImGuiID key     = ImGui::GetID(id) + 1;
    float         precise = storage->GetFloat(key, static_cast<float>(*value));
    if (static_cast<int>(std::lround(precise)) != *value) {
        precise = static_cast<float>(*value);   // 值被別的地方改了（例如 Tap tempo）
    }
    const bool changed = knob(id, &precise, static_cast<float>(min), static_cast<float>(max),
                              static_cast<float>(defaultValue), "%.0f", color, bipolar, radius);
    storage->SetFloat(key, precise);
    if (ImGui::IsItemActive() || ImGui::IsItemHovered()) {
        ImGui::SetTooltip(format, static_cast<int>(std::lround(precise)));
    }
    const int rounded = static_cast<int>(std::lround(precise));
    if (changed && rounded != *value) {
        *value = rounded;
        return true;
    }
    return false;
}

void drawPadSurface(const ImVec2& min, const ImVec2& max, const StepLook& look, bool hovered, float round) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec4      body;
    if (look.on) {
        // 打開：音軌的顏色，力度越大越亮
        body = theme::mix(theme::kStepOff, look.color, 0.40f + 0.60f * look.strength);
    } else {
        // 關著：深色，帶一點這一組的 808 顏色
        body = theme::mix(theme::kStepOff, theme::beatGroupColor(look.beatGroup), 0.07f);
    }
    if (look.playhead) {
        body = theme::lighten(body, look.on ? 0.12f : 0.07f);
    }
    if (hovered) {
        body = theme::lighten(body, 0.06f);
    }
    draw->AddRectFilled(min, max, theme::u32(body), round);
    if (look.on) {
        // 上半部一點反光，像有燈的按鍵；外面一圈淡淡的光
        const ImU32 shine = theme::u32(ImVec4(1.f, 1.f, 1.f, 0.22f));
        const ImU32 clear = theme::u32(ImVec4(1.f, 1.f, 1.f, 0.f));
        draw->AddRectFilledMultiColor(ImVec2(min.x + 2.f, min.y + 2.f), ImVec2(max.x - 2.f, (min.y + max.y) * 0.5f), shine,
                                      shine, clear, clear);
        draw->AddRect(ImVec2(min.x - 1.f, min.y - 1.f), ImVec2(max.x + 1.f, max.y + 1.f),
                      theme::u32(theme::withAlpha(look.color, 0.35f * look.strength)), round + 1.f, 0, 1.5f);
    } else {
        // 關著的格子：凹進去的感覺（上緣暗、下緣一點亮）
        draw->AddLine(ImVec2(min.x + round, min.y + 0.5f), ImVec2(max.x - round, min.y + 0.5f),
                      theme::u32(ImVec4(0.f, 0.f, 0.f, 0.45f)));
        draw->AddLine(ImVec2(min.x + round, max.y - 0.5f), ImVec2(max.x - round, max.y - 0.5f),
                      theme::u32(ImVec4(1.f, 1.f, 1.f, 0.05f)));
    }
    if (look.chance) {
        const float t = (max.x - min.x) * 0.32f;
        draw->AddTriangleFilled(ImVec2(max.x - t, min.y), ImVec2(max.x, min.y), ImVec2(max.x, min.y + t),
                                theme::u32(ImVec4(1.f, 1.f, 1.f, look.on ? 0.9f : 0.4f)));
    }
    if (look.conditionB > 1) {   // 條件觸發：左上角小字「1:2」，像 Elektron 格子上的 trig condition
        char   text[8];
        std::snprintf(text, sizeof(text), "%d:%d", look.conditionA, look.conditionB);
        ImFont* font = theme::smallFont();
        draw->AddText(font, font->FontSize * 0.85f, ImVec2(min.x + 3.f, min.y + 1.f),
                      theme::u32(ImVec4(1.f, 1.f, 1.f, look.on ? 0.9f : 0.45f)), text);
    }
    if (look.ratchet > 1) {   // 連打：底部一排小點，幾個點就是連打幾下
        const float gap = 4.5f;
        const float cx  = (min.x + max.x) * 0.5f - gap * static_cast<float>(look.ratchet - 1) * 0.5f;
        for (int i = 0; i < look.ratchet; ++i) {
            draw->AddCircleFilled(ImVec2(cx + gap * static_cast<float>(i), max.y - 5.f), 1.4f,
                                  theme::u32(ImVec4(1.f, 1.f, 1.f, look.on ? 0.9f : 0.45f)), 8);
        }
    }
    if (look.playhead) {
        draw->AddRect(min, max, theme::u32(theme::kPlayhead), round, 0, 2.f);
    }
}

bool stepPad(const char* id, const StepLook& look, const ImVec2& size) {
    const bool pressed = ImGui::InvisibleButton(id, size);
    drawPadSurface(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), look, ImGui::IsItemHovered(), theme::kRadiusSmall);
    return pressed;
}

bool segmented(const char* id, const char* const* labels, int count, int* selected, const bool* disabled,
               const char* const* tooltips) {
    // 一個凹進去的槽，選到的那一段是浮起來的鍵帽，左邊一顆亮著的 LED
    ImGui::PushID(id);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float       led   = 3.f;
    const float       inset = 3.f;
    const float       h     = ImGui::GetFrameHeight();
    float             total = inset * 2.f;
    for (int i = 0; i < count; ++i) {
        total += ImGui::CalcTextSize(labels[i]).x + style.FramePadding.x * 2.f + led * 2.f + 6.f;
    }
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImDrawList*  draw  = ImGui::GetWindowDrawList();
    draw->AddRectFilled(start, ImVec2(start.x + total, start.y + h + inset * 2.f), theme::u32(theme::kInset), theme::kRadiusLarge);
    draw->AddRect(start, ImVec2(start.x + total, start.y + h + inset * 2.f), theme::u32(theme::kBorder), theme::kRadiusLarge);

    bool  changed = false;
    float x       = start.x + inset;
    for (int i = 0; i < count; ++i) {
        const ImVec2 textSize = ImGui::CalcTextSize(labels[i]);
        const float  w        = textSize.x + style.FramePadding.x * 2.f + led * 2.f + 6.f;
        const bool   off      = disabled != nullptr && disabled[i];
        const bool   on       = *selected == i;
        ImGui::SetCursorScreenPos(ImVec2(x, start.y + inset));
        ImGui::PushID(i);
        ImGui::BeginDisabled(off);
        if (ImGui::InvisibleButton("##seg", ImVec2(w, h)) && !on) {
            *selected = i;
            changed   = true;
        }
        const bool hovered = ImGui::IsItemHovered();
        ImGui::EndDisabled();
        ImGui::PopID();
        if (tooltips != nullptr && tooltips[i] != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", tooltips[i]);
        }
        ImRect rect(ImVec2(x, start.y + inset), ImVec2(x + w, start.y + inset + h));
        if (on) {
            rect = drawKeycap(rect.Min, rect.Max, theme::kPanelRaised, false, false, true, theme::kRadius);
        } else if (hovered && !off) {
            draw->AddRectFilled(rect.Min, rect.Max, theme::u32(ImVec4(1.f, 1.f, 1.f, 0.04f)), theme::kRadius);
        }
        const float cx = rect.Min.x + style.FramePadding.x + led;
        drawLed(ImVec2(cx, rect.GetCenter().y), led, theme::kAccent, on);
        ImVec4 text = on ? theme::kText : theme::kMutedText;
        if (off) {
            text = theme::withAlpha(text, 0.35f);
        }
        draw->AddText(ImVec2(cx + led + 6.f, rect.GetCenter().y - textSize.y * 0.5f), theme::u32(text), labels[i]);
        x += w;
    }
    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy(ImVec2(total, h + inset * 2.f));
    ImGui::PopID();
    return changed;
}

bool labeledKnobInt(const char* id, const char* label, int* value, int min, int max, int defaultValue,
                    const char* format, const ImVec4& color, float radius) {
    if (radius <= 0.f) {
        radius = theme::kKnobRadius;
    }
    ImFont*      font  = theme::smallFont();
    const float  textW = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.f, label).x;
    const float  knobW = radius * 2.f + 8.f;
    const float  width = std::max(knobW, textW);
    const ImVec2 start = ImGui::GetCursorScreenPos();
    ImGui::BeginGroup();
    ImGui::SetCursorScreenPos(ImVec2(start.x + (width - knobW) * 0.5f, start.y));
    const bool changed = knobInt(id, value, min, max, defaultValue, format, color, radius);
    ImGui::GetWindowDrawList()->AddText(font, font->FontSize,
                                        ImVec2(start.x + (width - textW) * 0.5f, start.y + knobW + 1.f),
                                        theme::u32(theme::kMutedText), label);
    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy(ImVec2(width, knobW + font->FontSize + 2.f));
    ImGui::EndGroup();
    return changed;
}

ImVec2 beginLcd(const ImVec2& size) {
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + size.x, min.y + size.y);
    ImDrawList*  draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(min, max, theme::u32(theme::kLcdBackground), theme::kRadiusLarge);
    draw->AddRect(min, max, theme::u32(theme::kBorder), theme::kRadiusLarge, 0, 1.f);
    // 上緣一條細細的反光，像玻璃
    draw->AddLine(ImVec2(min.x + 6.f, min.y + 1.f), ImVec2(max.x - 6.f, min.y + 1.f),
                  theme::u32(ImVec4(1.f, 1.f, 1.f, 0.05f)));
    ImGui::Dummy(size);
    return min;
}

void lcdStepLights(const ImVec2& pos, float width, int currentStep, bool playing) {
    ImDrawList* draw  = ImGui::GetWindowDrawList();
    const float group = 4.f;   // 每 4 格之間多空一點
    const float gap   = 2.f;
    const float light = (width - gap * 15.f - group * 3.f) / 16.f;
    float       x     = pos.x;
    for (int step = 0; step < 16; ++step) {
        if (step > 0 && step % 4 == 0) {
            x += group;
        }
        const bool   lit   = playing && step == currentStep;
        const ImVec4 color = lit ? theme::kLcdText : (step % 4 == 0 ? theme::withAlpha(theme::kLcdText, 0.30f)
                                                                     : theme::kLcdDim);
        draw->AddRectFilled(ImVec2(x, pos.y), ImVec2(x + light, pos.y + 5.f), theme::u32(color), 1.f);
        x += light + gap;
    }
}

}  // namespace widgets
