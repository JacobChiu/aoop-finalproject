#include "core/Metronome.h"

#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>

#include <filesystem>

Metronome::Metronome()                                = default;
Metronome::~Metronome()                               = default;
Metronome::Metronome(Metronome&&) noexcept            = default;
Metronome& Metronome::operator=(Metronome&&) noexcept = default;

bool Metronome::load(const std::string& folder) {
    auto loadOne = [&](const char* file, std::unique_ptr<sf::SoundBuffer>& buffer,
                       std::unique_ptr<sf::Sound>& sound) {
        auto candidate = std::make_unique<sf::SoundBuffer>();
        if (!candidate->loadFromFile(std::filesystem::u8path(folder + "/" + file))) {
            return false;
        }
        sound.reset();   // 先放掉舊的 sound，再換 buffer
        buffer = std::move(candidate);
        sound  = std::make_unique<sf::Sound>(*buffer);
        return true;
    };
    const bool accentOk = loadOne("metronome_hi.wav", accentBuffer, accentSound);
    const bool beatOk   = loadOne("metronome_lo.wav", beatBuffer, beatSound);
    return accentOk && beatOk;
}

bool Metronome::isEnabled() const { return enabled; }

void Metronome::setEnabled(bool on) { enabled = on; }

void Metronome::onStep(int step) {
    if (!enabled || step % 4 != 0) {
        return;   // 只在每一拍（1、5、9、13 格）響
    }
    ++clickCount;
    lastAccent = (step == 0);
    sf::Sound* sound = lastAccent ? accentSound.get() : beatSound.get();
    if (sound != nullptr) {
        sound->stop();
        sound->play();
    }
}

int Metronome::getClickCount() const { return clickCount; }

bool Metronome::wasLastAccent() const { return lastAccent; }
