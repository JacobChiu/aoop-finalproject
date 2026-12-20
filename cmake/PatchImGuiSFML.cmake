# ImGui-SFML v3.0 的小修正（組員 B）
#
# Render 時它先用 ScaleClipRects() 把裁切範圍乘上 FramebufferScale，
# 投影到螢幕時又乘了一次 clip_scale（= 同一個 FramebufferScale），所以縮放不是 1 時裁切範圍被放大兩次，
# 面板的內容會被切掉。介面縮放（顯示 → 介面大小）會用到 FramebufferScale，所以拿掉第一次。
# 縮放是 1 時兩種寫法結果一樣。這個腳本可以重複執行（已經改過就不會再改）。
file(READ "${IMGUI_SFML_DIR}/imgui-SFML.cpp" source)
string(REPLACE "    draw_data->ScaleClipRects(io.DisplayFramebufferScale);\n" "" patched "${source}")
if(NOT patched STREQUAL source)
    file(WRITE "${IMGUI_SFML_DIR}/imgui-SFML.cpp" "${patched}")
    message(STATUS "Patched ImGui-SFML: clip rects are no longer scaled twice")
endif()
