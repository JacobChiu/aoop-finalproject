#include "gui/MainScreen.h"

#include "gui/Theme.h"

void MainScreen::draw(const ImVec2& displaySize, Project& project, PlaybackEngine& engine) {
    const float top  = theme::kTopBarHeight;
    const float side = theme::kSidebarWidth;
    const float rest = displaySize.y - top;

    topBar.draw(ImVec2(0.f, 0.f), ImVec2(displaySize.x, top), project, engine);
    patternList.draw(ImVec2(0.f, top), ImVec2(side, rest), project, engine);

    // 目前編輯的 Pattern 正在播放時，才在編輯畫面上畫出播放位置
    const bool editingIsPlaying =
        engine.isPlaying() && engine.getPlayingPatternIndex() == project.getCurrentPatternIndex();
    patternEditor.draw(ImVec2(side, top), ImVec2(displaySize.x - side, rest),
                       project.getCurrentPattern(), editingIsPlaying ? engine.getCurrentStep() : -1);
}
