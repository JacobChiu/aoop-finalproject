#include "core/SampleSlicer.h"

#include "core/InstrumentTrack.h"
#include "core/Pattern.h"

#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

SampleSlicer::SampleSlicer() = default;

// previewSound 宣告在 previewBuffer 之後，解構時會先釋放 sound，再釋放它引用的 buffer
SampleSlicer::~SampleSlicer() = default;

SampleSlicer::SampleSlicer(SampleSlicer&&) noexcept = default;

SampleSlicer& SampleSlicer::operator=(SampleSlicer&& other) noexcept {
    if (this != &other) {
        previewSound.reset();   // 先放掉 sound，再換 buffer
        sourcePath    = std::move(other.sourcePath);
        source        = std::move(other.source);
        markers       = std::move(other.markers);
        previewBuffer = std::move(other.previewBuffer);
        previewSound  = std::move(other.previewSound);
    }
    return *this;
}

// ---- 音檔 -------------------------------------------------------------------

bool SampleSlicer::load(const std::string& utf8Path) {
    if (utf8Path.empty()) {
        return false;
    }
    auto buffer = std::make_unique<sf::SoundBuffer>();
    // u8path：讓 Windows 上的中文路徑也能正確開啟
    if (!buffer->loadFromFile(std::filesystem::u8path(utf8Path)) || buffer->getSampleCount() == 0 ||
        buffer->getChannelCount() == 0) {
        return false;
    }
    stopPreview();
    source     = std::move(buffer);
    sourcePath = utf8Path;
    markers    = {0};
    return true;
}

bool SampleSlicer::isLoaded() const { return source != nullptr; }

const std::string& SampleSlicer::getSourcePath() const { return sourcePath; }

std::string SampleSlicer::getSourceName() const {
    return std::filesystem::u8path(sourcePath).stem().u8string();
}

unsigned SampleSlicer::getSampleRate() const { return source ? source->getSampleRate() : 0; }

unsigned SampleSlicer::getChannelCount() const { return source ? source->getChannelCount() : 0; }

std::size_t SampleSlicer::getFrameCount() const {
    return source ? static_cast<std::size_t>(source->getSampleCount() / source->getChannelCount()) : 0;
}

double SampleSlicer::getDuration() const {
    return source ? static_cast<double>(getFrameCount()) / static_cast<double>(getSampleRate()) : 0.0;
}

std::size_t SampleSlicer::secondsToFrame(double seconds) const {
    const double frame = std::max(seconds, 0.0) * static_cast<double>(getSampleRate());
    return std::min(static_cast<std::size_t>(frame), getFrameCount());
}

void SampleSlicer::computePeaks(int columns, std::vector<float>& lows, std::vector<float>& highs) const {
    lows.assign(static_cast<std::size_t>(std::max(columns, 0)), 0.f);
    highs.assign(lows.size(), 0.f);
    const std::size_t frames = getFrameCount();
    if (frames == 0 || columns <= 0) {
        return;
    }
    const std::int16_t* samples  = source->getSamples();
    const unsigned      channels = getChannelCount();
    for (int c = 0; c < columns; ++c) {
        const std::size_t begin = frames * static_cast<std::size_t>(c) / static_cast<std::size_t>(columns);
        const std::size_t end =
            std::max(begin + 1, frames * static_cast<std::size_t>(c + 1) / static_cast<std::size_t>(columns));
        float lo = 1.f;
        float hi = -1.f;
        for (std::size_t f = begin; f < end && f < frames; ++f) {
            float sum = 0.f;
            for (unsigned ch = 0; ch < channels; ++ch) {
                sum += static_cast<float>(samples[f * channels + ch]);
            }
            const float v = sum / (32768.f * static_cast<float>(channels));
            lo            = std::min(lo, v);
            hi            = std::max(hi, v);
        }
        lows[static_cast<std::size_t>(c)]  = lo;
        highs[static_cast<std::size_t>(c)] = hi;
    }
}

// ---- 切點 -------------------------------------------------------------------

std::size_t SampleSlicer::minGap() const {
    return std::max<std::size_t>(1, static_cast<std::size_t>(kMinSliceSeconds * static_cast<double>(getSampleRate())));
}

void SampleSlicer::checkSlice(int slice) const {
    if (slice < 0 || slice >= getSliceCount()) {
        throw std::out_of_range("SampleSlicer: slice " + std::to_string(slice) + " is out of range (" +
                                std::to_string(getSliceCount()) + " slices)");
    }
}

const std::vector<std::size_t>& SampleSlicer::getMarkers() const { return markers; }

int SampleSlicer::getSliceCount() const { return static_cast<int>(markers.size()); }

void SampleSlicer::sliceEvenly(int count) {
    if (!isLoaded()) {
        return;
    }
    const std::size_t frames = getFrameCount();
    // 太短的音檔切不了那麼多段：每段至少 minGap
    const int possible = static_cast<int>(std::max<std::size_t>(1, frames / minGap()));
    count              = std::clamp(count, 1, std::min(kMaxSlices, possible));
    markers.clear();
    for (int i = 0; i < count; ++i) {
        markers.push_back(frames * static_cast<std::size_t>(i) / static_cast<std::size_t>(count));
    }
}

int SampleSlicer::addMarker(std::size_t frame) {
    const std::size_t frames = getFrameCount();
    const std::size_t gap    = minGap();
    if (!isLoaded() || getSliceCount() >= kMaxSlices || frame < gap || frame + gap > frames) {
        return -1;
    }
    const auto        pos  = std::upper_bound(markers.begin(), markers.end(), frame);
    const std::size_t prev = *(pos - 1);
    const std::size_t next = (pos == markers.end()) ? frames : *pos;
    if (frame - prev < gap || next - frame < gap) {
        return -1;   // 跟旁邊的切點太近
    }
    // 先 insert 再取 begin()：insert 可能重新配置 vector，兩個寫在同一個運算式裡順序不固定
    const auto inserted = markers.insert(pos, frame);
    return static_cast<int>(inserted - markers.begin());
}

bool SampleSlicer::removeMarker(int index) {
    if (index <= 0 || index >= getSliceCount()) {
        return false;
    }
    markers.erase(markers.begin() + index);
    return true;
}

void SampleSlicer::moveMarker(int index, std::size_t frame) {
    if (index <= 0 || index >= getSliceCount()) {
        throw std::out_of_range("SampleSlicer: cannot move marker " + std::to_string(index));
    }
    const std::size_t gap  = minGap();
    const std::size_t lo   = markers[static_cast<std::size_t>(index - 1)] + gap;
    const std::size_t next = (index + 1 < getSliceCount()) ? markers[static_cast<std::size_t>(index + 1)] : getFrameCount();
    if (next < gap || next - gap < lo) {
        return;   // 前後已經擠在一起，沒有空間移動
    }
    markers[static_cast<std::size_t>(index)] = std::clamp(frame, lo, next - gap);
}

std::size_t SampleSlicer::sliceStart(int slice) const {
    checkSlice(slice);
    return markers[static_cast<std::size_t>(slice)];
}

std::size_t SampleSlicer::sliceEnd(int slice) const {
    checkSlice(slice);
    return slice + 1 < getSliceCount() ? markers[static_cast<std::size_t>(slice + 1)] : getFrameCount();
}

int SampleSlicer::sliceAt(std::size_t frame) const {
    if (markers.empty()) {
        return -1;
    }
    const auto pos = std::upper_bound(markers.begin(), markers.end(), frame);
    return static_cast<int>(pos - markers.begin()) - 1;
}

int SampleSlicer::stepOf(int slice) const {
    const double position = static_cast<double>(sliceStart(slice)) / static_cast<double>(std::max<std::size_t>(getFrameCount(), 1));
    return std::clamp(static_cast<int>(std::lround(position * 16.0)), 0, 15);
}

// ---- 輸出 -------------------------------------------------------------------

std::vector<std::int16_t> SampleSlicer::extractSlice(int slice) const {
    const std::size_t start    = sliceStart(slice);
    const std::size_t end      = sliceEnd(slice);
    const unsigned    channels = getChannelCount();
    const std::size_t length   = end - start;
    std::vector<std::int16_t> out(source->getSamples() + start * channels, source->getSamples() + end * channels);

    // 淡入 0.5 ms、淡出 2 ms（最多各佔四分之一）：從波形中間切開時不會「啪」一聲
    const double      rate    = static_cast<double>(getSampleRate());
    const std::size_t fadeIn  = std::min(length / 4, static_cast<std::size_t>(rate * 0.0005));
    const std::size_t fadeOut = std::min(length / 4, static_cast<std::size_t>(rate * 0.002));
    for (std::size_t f = 0; f < length; ++f) {
        double gain = 1.0;
        if (f < fadeIn) {
            gain = static_cast<double>(f) / static_cast<double>(fadeIn);
        }
        if (f + fadeOut >= length && fadeOut > 0) {
            gain = std::min(gain, static_cast<double>(length - 1 - f) / static_cast<double>(fadeOut));
        }
        if (gain < 1.0) {
            for (unsigned ch = 0; ch < channels; ++ch) {
                std::int16_t& s = out[f * channels + ch];
                s               = static_cast<std::int16_t>(std::lround(static_cast<double>(s) * gain));
            }
        }
    }
    return out;
}

bool SampleSlicer::writeSlice(int slice, const std::string& utf8Path) const {
    const std::vector<std::int16_t> data = extractSlice(slice);
    sf::SoundBuffer                 out;
    if (!out.loadFromSamples(data.data(), data.size(), getChannelCount(), getSampleRate(), source->getChannelMap())) {
        return false;
    }
    return out.saveToFile(std::filesystem::u8path(utf8Path));
}

int SampleSlicer::addSlicesToPattern(Pattern& pattern, const std::string& folder, bool placeOnSteps,
                                     std::string* error) const {
    auto fail = [&](const std::string& message) {
        if (error != nullptr) {
            *error = message;
        }
    };
    if (!isLoaded()) {
        fail("No sample is loaded.");
        return 0;
    }
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(folder), ec);
    if (ec) {
        fail("Could not create the folder " + folder);
        return 0;
    }

    const std::string name  = getSourceName();
    int               added = 0;
    for (int i = 0; i < getSliceCount(); ++i) {
        char number[16];
        std::snprintf(number, sizeof(number), "%02d", i + 1);
        const std::string file = folder + "/" + name + " slice " + number + ".wav";
        if (!writeSlice(i, file)) {
            fail("Could not write " + file);
            return added;
        }
        InstrumentTrack& track = pattern.addTrack(name + " " + std::to_string(i + 1));
        if (!track.loadWavFile(file)) {
            pattern.removeTrack(pattern.getTrackCount() - 1);   // 不留下沒有聲音的空音軌
            fail("Could not load " + file);
            return added;
        }
        if (placeOnSteps) {
            track.setStepActive(stepOf(i), true);
        }
        ++added;
    }
    return added;
}

// ---- 試聽 -------------------------------------------------------------------

void SampleSlicer::previewSlice(int slice) {
    const std::vector<std::int16_t> data = extractSlice(slice);
    previewSound.reset();   // 舊 sound 必須在舊 buffer 之前釋放
    previewBuffer = std::make_unique<sf::SoundBuffer>();
    if (!previewBuffer->loadFromSamples(data.data(), data.size(), getChannelCount(), getSampleRate(),
                                        source->getChannelMap())) {
        previewBuffer.reset();
        return;
    }
    previewSound = std::make_unique<sf::Sound>(*previewBuffer);
    previewSound->play();
}

void SampleSlicer::stopPreview() {
    if (previewSound) {
        previewSound->stop();
    }
}
