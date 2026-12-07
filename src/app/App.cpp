#include "app/App.h"

#include "gui/Theme.h"
#include "platform/Paths.h"

#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>
#include <imgui-SFML.h>
#include <imgui.h>

#include <optional>
#include <stdexcept>

namespace {

constexpr unsigned int kWindowWidth  = 1280;
constexpr unsigned int kWindowHeight = 760;
// 畫面更新率越高，播放引擎計時越準（120 FPS → 每格誤差最多約 8 毫秒）
constexpr unsigned int kFrameRate = 120;

}  // namespace

App::App()
    : window(sf::VideoMode({kWindowWidth, kWindowHeight}), "16-Step Drum Machine"),
      project(platform::samplesDirectory()),
      engine(project) {
    window.setFramerateLimit(kFrameRate);

    if (!ImGui::SFML::Init(window, /*loadDefaultFont=*/false)) {
        throw std::runtime_error("ImGui-SFML initialisation failed");
    }
    imguiReady = true;

    ImGui::GetIO().IniFilename = nullptr;   // 版面是固定的，不需要存 imgui.ini
    theme::apply();
    theme::loadFonts();
    if (!ImGui::SFML::UpdateFontTexture()) {
        throw std::runtime_error("ImGui-SFML font texture creation failed");
    }
}

App::~App() {
    engine.stop();
    if (imguiReady) {
        ImGui::SFML::Shutdown();
    }
}

int App::run() {
    sf::Clock clock;
    while (window.isOpen()) {
        processEvents();
        if (!window.isOpen()) {
            break;
        }

        const sf::Time elapsed = clock.restart();
        ImGui::SFML::Update(window, elapsed);
        engine.update(elapsed.asSeconds());   // 播放引擎：時間到了就播下一格

        screen.draw(ImGui::GetIO().DisplaySize, project, engine);

        window.clear(sf::Color(26, 26, 31));
        ImGui::SFML::Render(window);
        window.display();
    }
    return 0;
}

void App::processEvents() {
    while (const std::optional event = window.pollEvent()) {
        ImGui::SFML::ProcessEvent(window, *event);

        if (event->is<sf::Event::Closed>()) {
            window.close();
        } else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            // 空白鍵：播放 / 停止。正在輸入文字（例如改 Pattern 名稱）時不算
            if (key->code == sf::Keyboard::Key::Space && !ImGui::GetIO().WantCaptureKeyboard) {
                engine.togglePlay();
            }
        }
    }
}
