// 16-Step Drum Machine & Pattern Manager —— 程式進入點（負責人：組員 B 邱禹峰）
#include "app/App.h"
#include "platform/Display.h"

#include <exception>
#include <iostream>

int main() {
    platform::makeDpiAware();   // 一開始就宣告：畫面用真正的像素畫，Windows 不要把它放大到糊掉
    try {
        App app;
        return app.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
