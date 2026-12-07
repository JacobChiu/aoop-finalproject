// 16-Step Drum Machine & Pattern Manager —— 程式進入點（負責人：組員 B 邱禹峰）
#include "app/App.h"

#include <exception>
#include <iostream>

int main() {
    try {
        App app;
        return app.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
