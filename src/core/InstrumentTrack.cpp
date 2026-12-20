#include "core/InstrumentTrack.h"

#include "core/Filter.h"

#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <utility>

InstrumentTrack::InstrumentTrack(std::string name) : trackName(std::move(name)) {}

// sound 宣告在 soundBuffer 之後，解構時會先釋放 sound，再釋放它引用的 buffer。
InstrumentTrack::~InstrumentTrack() = default;

InstrumentTrack::InstrumentTrack(InstrumentTrack&& other) noexcept = default;

InstrumentTrack& InstrumentTrack::operator=(InstrumentTrack&& other) noexcept {
    if (this != &other) {
        // 先放掉自己的 sound，再換 buffer，避免 sound 短暫指向已釋放的 buffer
        voices.clear();
        tailSound.reset();
        sound.reset();
        trackName   = std::move(other.trackName);
        wavFilePath = std::move(other.wavFilePath);
        volume      = other.volume;
        muted       = other.muted;
        soloed      = other.soloed;
        tune        = other.tune;
        decay       = other.decay;
        pan         = other.pan;
        chokeGroup  = other.chokeGroup;
        filterAmount = std::move(other.filterAmount);
        release     = other.release;
        drumAge     = other.drumAge;
        drumGain    = other.drumGain;
        drumPitch   = other.drumPitch;
        tailSound   = std::move(other.tailSound);
        tailGain    = other.tailGain;
        tailFadeLeft = other.tailFadeLeft;
        steps       = other.steps;
        kind        = other.kind;
        octave      = other.octave;
        rootNote    = other.rootNote;
        notes       = std::move(other.notes);
        soundBuffer = std::move(other.soundBuffer);
        sound       = std::move(other.sound);
        voices      = std::move(other.voices);
        lastStep    = other.lastStep;
    }
    return *this;
}

void InstrumentTrack::relocateSample(std::string newPath) {
    if (hasSample()) {
        wavFilePath = std::move(newPath);
    }
}

// ---- 音色調整（組員 B 加的）-----------------------------------------------------

int InstrumentTrack::getTune() const { return tune; }
void InstrumentTrack::setTune(int semitones) { tune = std::clamp(semitones, kMinTune, kMaxTune); }
int InstrumentTrack::getDecay() const { return decay; }
void InstrumentTrack::setDecay(int percent) { decay = std::clamp(percent, kMinDecay, kMaxDecay); }
int InstrumentTrack::getPan() const { return pan; }

// ---- FILTER（組員 B 加的）-----------------------------------------------------------
int InstrumentTrack::getFilter() const { return filterAmount ? filterAmount->load() : 0; }

void InstrumentTrack::setFilter(int amount) {
    if (!filterAmount) {
        filterAmount = std::make_shared<std::atomic<int>>(0);
    }
    filterAmount->store(std::clamp(amount, Filter::kMinAmount, Filter::kMaxAmount));
}

// ---- Release（組員 B 加的）-----------------------------------------------------------
double InstrumentTrack::getRelease() const { return release; }

void InstrumentTrack::setRelease(double seconds) { release = std::clamp(seconds, kMinRelease, kMaxRelease); }

void InstrumentTrack::releaseNotes() {
    for (Voice& voice : voices) {
        if (voice.stepsLeft > 0 && voice.fadeLeft < 0.0) {
            voice.stepsLeft = 0;
            voice.fadeLeft  = kVoiceFadeSeconds;   // 組員 A：放開就停（20 ms 淡出防爆音）
            voice.fadeTotal = kVoiceFadeSeconds;
        }
    }
}

// 每個 sf::Sound 後面接一個濾波器（SFML 3 的 effect processor，在音訊執行緒上跑）。
// 一定要在 sound 剛建立、還沒播放時設定：SFML 換 processor 時沒有上鎖。
//
// 音訊引擎的取樣率 SFML 沒有公開，所以濾波器自己量：數一數每秒處理了幾個 frame，
// 對到最接近的標準取樣率（44.1k、48k、88.2k、96k）。量好之前先當作 48 kHz（Windows 最常見）。
std::unique_ptr<sf::Sound> InstrumentTrack::makeSound() {
    auto created = std::make_unique<sf::Sound>(*soundBuffer);
    created->setEffectProcessor(
        [amount = filterAmount, filters = std::vector<Filter>(), rate = 48000.0, counted = 0.0,
         startedAt = std::chrono::steady_clock::time_point()](const float* in, unsigned int& inCount, float* out,
                                                              unsigned int& outCount, unsigned int channels) mutable {
            // 量取樣率（只量一次）
            const auto now = std::chrono::steady_clock::now();
            if (startedAt == std::chrono::steady_clock::time_point()) {
                startedAt = now;
            } else if (counted >= 0.0) {
                counted += outCount;
                const double seconds = std::chrono::duration<double>(now - startedAt).count();
                if (seconds >= 0.5) {
                    const double measured = counted / seconds;
                    double       best     = 48000.0;
                    for (double standard : {44100.0, 48000.0, 88200.0, 96000.0}) {
                        if (std::abs(standard - measured) < std::abs(best - measured)) best = standard;
                    }
                    rate    = best;
                    counted = -1.0;   // 量好了
                }
            }
            if (in == nullptr) {   // 這個聲音沒在響
                inCount  = 0;
                outCount = 0;
                return;
            }
            const unsigned int frames = std::min(inCount, outCount);
            const int          knob   = amount->load(std::memory_order_relaxed);
            filters.resize(channels);
            for (unsigned int c = 0; c < channels; ++c) {
                filters[c].set(knob, rate);
            }
            for (unsigned int f = 0; f < frames; ++f) {
                for (unsigned int c = 0; c < channels; ++c) {
                    out[f * channels + c] = filters[c].process(in[f * channels + c]);
                }
            }
            inCount  = frames;
            outCount = frames;
        });
    return created;
}
void InstrumentTrack::setPan(int value) { pan = std::clamp(value, kMinPan, kMaxPan); }
int InstrumentTrack::getChokeGroup() const { return chokeGroup; }
void InstrumentTrack::setChokeGroup(int group) { chokeGroup = std::clamp(group, 0, kChokeGroups); }
float InstrumentTrack::tuneRatio() const { return std::pow(2.f, static_cast<float>(tune) / 12.f); }

float InstrumentTrack::decayEnvelope(double age, double limit) {
    if (limit <= 0.0 || age >= limit) {
        return 0.f;
    }
    const double half = limit * 0.5;
    return age <= half ? 1.f : static_cast<float>((limit - age) / half);
}

double InstrumentTrack::decayLimit(float pitch) const {
    const double length = static_cast<double>(getSampleDuration()) / std::max(pitch, 0.01f);
    return length * static_cast<double>(decay) / static_cast<double>(kMaxDecay);
}

float InstrumentTrack::gainFor(float vol, int velocity) {
    const float v = std::clamp(vol, kMinVolume, kMaxVolume) / kMaxVolume;
    const float k = static_cast<float>(std::clamp(velocity, 0, Step::kMaxVelocity)) / Step::kMaxVelocity;
    return v * v * k * k;
}

float InstrumentTrack::gainFor(int velocity) const { return gainFor(volume, velocity); }

void InstrumentTrack::fadeOut() {
    if (sound && sound->getStatus() == sf::SoundSource::Status::Playing) {
        std::swap(sound, tailSound);   // 正在響的那一個換到「尾巴」去淡出
        if (!sound) {
            sound = makeSound();
        }
        sound->stop();
        tailGain     = drumGain * decayEnvelope(drumAge, decay >= kMaxDecay ? 1e9 : decayLimit(drumPitch));
        tailFadeLeft = kVoiceFadeSeconds;
    }
    for (Voice& voice : voices) {
        if (voice.sound && voice.sound->getStatus() == sf::SoundSource::Status::Playing &&
            (voice.fadeLeft < 0.0 || voice.fadeLeft > kVoiceFadeSeconds)) {   // release 中的也一起切掉
            voice.fadeLeft  = kVoiceFadeSeconds;
            voice.fadeTotal = kVoiceFadeSeconds;
            voice.stepsLeft = 0;
        }
    }
    lastStep = -1;
}

void InstrumentTrack::update(double deltaSeconds) {
    if (deltaSeconds <= 0.0) {
        return;
    }
    // 被切掉的聲音：kVoiceFadeSeconds 內直線淡出
    if (tailSound && tailFadeLeft >= 0.0) {
        tailFadeLeft -= deltaSeconds;
        if (tailFadeLeft <= 0.0) {
            tailSound->stop();
            tailFadeLeft = -1.0;
        } else {
            tailSound->setVolume(100.f * tailGain * static_cast<float>(tailFadeLeft / kVoiceFadeSeconds));
        }
    }
    for (Voice& voice : voices) {
        if (voice.sound && voice.fadeLeft >= 0.0) {
            voice.fadeLeft -= deltaSeconds;
            if (voice.fadeLeft <= 0.0) {
                voice.sound->stop();
                voice.fadeLeft = -1.0;
            } else {
                voice.sound->setVolume(100.f * voice.gain * static_cast<float>(voice.fadeLeft / voice.fadeTotal));
            }
        }
    }
    if (decay >= kMaxDecay) {
        return;   // 100%：讓取樣自然響完
    }
    if (sound && sound->getStatus() == sf::SoundSource::Status::Playing) {
        drumAge += deltaSeconds;
        const float env = decayEnvelope(drumAge, decayLimit(drumPitch));
        if (env <= 0.f) {
            sound->stop();
        } else {
            sound->setVolume(100.f * drumGain * env);
        }
    }
    for (Voice& voice : voices) {
        if (voice.sound && voice.fadeLeft < 0.0 && voice.sound->getStatus() == sf::SoundSource::Status::Playing) {
            voice.age += deltaSeconds;
            const float env = decayEnvelope(voice.age, decayLimit(voice.pitch));
            if (env <= 0.f) {
                voice.sound->stop();
            } else {
                voice.sound->setVolume(100.f * voice.gain * env);
            }
        }
    }
}

// ---- Mute / Solo（組員 B 加的）--------------------------------------------------

bool InstrumentTrack::isMuted() const { return muted; }

void InstrumentTrack::setMuted(bool on) { muted = on; }

bool InstrumentTrack::isSoloed() const { return soloed; }

void InstrumentTrack::setSoloed(bool on) { soloed = on; }

// ---- 名稱 -------------------------------------------------------------------

const std::string& InstrumentTrack::getTrackName() const { return trackName; }

void InstrumentTrack::setTrackName(std::string name) { trackName = std::move(name); }

// ---- 種類 -------------------------------------------------------------------

TrackKind InstrumentTrack::getKind() const { return kind; }

void InstrumentTrack::setKind(TrackKind newKind) {
    if (newKind != kind) {
        stop();
        kind = newKind;
    }
}

bool InstrumentTrack::isMelody() const { return kind == TrackKind::Melody; }

// ---- 音色 -------------------------------------------------------------------

bool InstrumentTrack::loadWavFile(const std::string& utf8Path) {
    if (utf8Path.empty()) {
        return false;
    }

    // 先載入到新的 buffer，成功才替換，失敗時舊音色不受影響
    auto newBuffer = std::make_unique<sf::SoundBuffer>();
    // u8path：讓 Windows 上的中文路徑也能正確開啟
    if (!newBuffer->loadFromFile(std::filesystem::u8path(utf8Path))) {
        return false;
    }

    if (sound) {
        sound->stop();
    }
    voices.clear();                      // 旋律的發聲器也引用舊 buffer，一樣要先釋放
    tailSound.reset();
    tailFadeLeft = -1.0;
    sound.reset();                       // 舊 sound 必須在舊 buffer 之前釋放
    soundBuffer = std::move(newBuffer);
    sound       = makeSound();
    wavFilePath = utf8Path;
    return true;
}

bool InstrumentTrack::hasSample() const { return sound != nullptr; }

const std::string& InstrumentTrack::getWavFilePath() const { return wavFilePath; }

float InstrumentTrack::getSampleDuration() const {
    return soundBuffer ? soundBuffer->getDuration().asSeconds() : 0.f;
}

// ---- 音量 -------------------------------------------------------------------

void InstrumentTrack::setVolume(float vol) { volume = std::clamp(vol, kMinVolume, kMaxVolume); }

float InstrumentTrack::getVolume() const { return volume; }

// ---- 步進 -------------------------------------------------------------------

void InstrumentTrack::checkIndex(int index) {
    if (index < 0 || index >= kStepCount) {
        throw std::out_of_range("InstrumentTrack: step index " + std::to_string(index) +
                                " is out of range [0, " + std::to_string(kStepCount - 1) + "]");
    }
}

void InstrumentTrack::toggleStep(int index) {
    checkIndex(index);
    steps[index].toggle();
}

void InstrumentTrack::setStepActive(int index, bool state) {
    checkIndex(index);
    steps[index].setActive(state);
}

bool InstrumentTrack::isStepActive(int index) const {
    checkIndex(index);
    return steps[index].getIsActive();
}

Step& InstrumentTrack::getStep(int index) {
    checkIndex(index);
    return steps[index];
}

const Step& InstrumentTrack::getStep(int index) const {
    checkIndex(index);
    return steps[index];
}

int InstrumentTrack::getActiveStepCount() const {
    if (kind == TrackKind::Melody) {
        return static_cast<int>(notes.size());
    }
    return static_cast<int>(std::count_if(steps.begin(), steps.end(),
                                          [](const Step& s) { return s.getIsActive(); }));
}

void InstrumentTrack::clearSteps() {
    for (Step& s : steps) {
        s.setActive(false);
    }
    notes.clear();
}

// ---- 旋律：音高範圍 ---------------------------------------------------------

int InstrumentTrack::getOctave() const { return octave; }

void InstrumentTrack::setOctave(int newOctave) { octave = std::clamp(newOctave, kMinOctave, kMaxOctave); }

int InstrumentTrack::getLowestNote() const { return 12 * (octave + 1); }   // MIDI：C4 = 60

int InstrumentTrack::rowToMidi(int row) const {
    checkRow(row);
    return getLowestNote() + row;
}

int InstrumentTrack::getRootNote() const { return rootNote; }

void InstrumentTrack::setRootNote(int midiNote) { rootNote = std::clamp(midiNote, 0, 127); }

std::string InstrumentTrack::noteName(int midiNote) {
    static constexpr const char* kNames[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                               "F#", "G",  "G#", "A",  "A#", "B"};
    const int note = ((midiNote % 12) + 12) % 12;
    const int oct  = (midiNote - note) / 12 - 1;
    return std::string(kNames[note]) + std::to_string(oct);
}

// ---- 旋律：音符 -------------------------------------------------------------

void InstrumentTrack::checkRow(int row) {
    if (row < 0 || row >= kNoteRows) {
        throw std::out_of_range("InstrumentTrack: note row " + std::to_string(row) +
                                " is out of range [0, " + std::to_string(kNoteRows - 1) + "]");
    }
}

void InstrumentTrack::checkNoteIndex(int noteIndex) const {
    if (noteIndex < 0 || noteIndex >= static_cast<int>(notes.size())) {
        throw std::out_of_range("InstrumentTrack: note index " + std::to_string(noteIndex) +
                                " is out of range");
    }
}

const std::vector<Note>& InstrumentTrack::getNotes() const { return notes; }

int InstrumentTrack::findNoteAt(int step, int row) const {
    checkIndex(step);
    checkRow(row);
    for (int i = 0; i < static_cast<int>(notes.size()); ++i) {
        const Note& n = notes[i];
        if (n.row == row && step >= n.step && step < n.step + n.length) {
            return i;
        }
    }
    return -1;
}

int InstrumentTrack::addNote(int step, int row, int length, int velocity) {
    checkIndex(step);
    checkRow(row);
    length = std::clamp(length, 1, kStepCount - step);

    // 同一列被新音符蓋到的舊音符先刪掉，避免兩個音符重疊
    notes.erase(std::remove_if(notes.begin(), notes.end(),
                               [&](const Note& n) {
                                   return n.row == row && n.step < step + length &&
                                          step < n.step + n.length;
                               }),
                notes.end());

    notes.push_back(Note{step, row, length, std::clamp(velocity, Step::kMinVelocity, Step::kMaxVelocity)});
    return static_cast<int>(notes.size()) - 1;
}

bool InstrumentTrack::removeNoteAt(int step, int row) {
    const int index = findNoteAt(step, row);
    if (index < 0) {
        return false;
    }
    notes.erase(notes.begin() + index);
    return true;
}

void InstrumentTrack::setNoteLength(int noteIndex, int length) {
    checkNoteIndex(noteIndex);
    Note& note   = notes[noteIndex];
    int   maxLen = kStepCount - note.step;
    for (const Note& other : notes) {   // 不能蓋到同一列後面的音符
        if (&other != &note && other.row == note.row && other.step > note.step) {
            maxLen = std::min(maxLen, other.step - note.step);
        }
    }
    note.length = std::clamp(length, 1, maxLen);
}

void InstrumentTrack::setNoteVelocity(int noteIndex, int velocity) {
    checkNoteIndex(noteIndex);
    notes[noteIndex].velocity = std::clamp(velocity, Step::kMinVelocity, Step::kMaxVelocity);
}

void InstrumentTrack::clearNotes() { notes.clear(); }

// ---- 發聲 -------------------------------------------------------------------

void InstrumentTrack::trigger(int velocity) {
    if (!sound) {
        return;
    }
    // 最終音量 = 軌道音量 (0~100) × 力度比例 (0~1)
    // 組員 B：上一下還在響 → 換到 tailSound 淡出（不是瞬間切掉），這一下用另一個聲音從頭播。
    // 一下打出去就完整響完，直到同一軌的下一下（或 Choke）才淡出
    fadeOut();
    const float gain = gainFor(velocity);
    sound->setVolume(100.f * gain);   // SFML 的音量是 0~100
    // 組員 B：Tune / Pan / Decay
    drumPitch = tuneRatio();
    drumGain  = gain;
    drumAge   = 0.0;
    sound->setPitch(drumPitch);
    sound->setPan(static_cast<float>(pan) / static_cast<float>(kMaxPan));
    sound->play();
}

bool InstrumentTrack::playStep(int index) {
    checkIndex(index);
    if (kind == TrackKind::Melody) {
        return playMelodyStep(index);
    }
    const Step& step = steps[index];
    if (!step.getIsActive() || !sound) {
        return false;
    }
    trigger(step.getVelocity());
    return true;
}

void InstrumentTrack::preview() {
    if (kind == TrackKind::Melody) {
        previewNote(12);   // 範圍正中間的 C
    } else {
        trigger(Step::kDefaultVelocity);
    }
}

void InstrumentTrack::previewNote(int row) {
    checkRow(row);
    if (soundBuffer) {
        startVoice(rowToMidi(row), 0, Step::kDefaultVelocity);   // 長度 0 = 讓它自然響完
    }
}

void InstrumentTrack::stop() {
    if (sound) {
        sound->stop();
    }
    if (tailSound) {
        tailSound->stop();
    }
    tailFadeLeft = -1.0;
    stopVoices();
}

// ---- 旋律發聲 ---------------------------------------------------------------

bool InstrumentTrack::playMelodyStep(int step) {
    // 1) 正在響的音符往前走了幾格；長度到了就停掉
    //    （播放引擎落後時可能一次跳好幾格，所以用「跟上一次差幾格」來算）
    const int advanced = (lastStep < 0) ? 0 : (step - lastStep + kStepCount) % kStepCount;
    lastStep           = step;
    for (Voice& voice : voices) {
        if (voice.stepsLeft > 0) {
            voice.stepsLeft -= advanced;
            if (voice.stepsLeft <= 0) {
                voice.stepsLeft = 0;
                voice.fadeLeft  = kVoiceFadeSeconds;   // 音符結束就停：只留 20 ms 淡出，避免「喀」一聲
                voice.fadeTotal = kVoiceFadeSeconds;
            }
        }
    }

    // 2) 開始播放從這一格開始的音符
    if (!soundBuffer) {
        return false;
    }
    bool started = false;
    for (const Note& note : notes) {
        if (note.step == step) {
            startVoice(rowToMidi(note.row), note.length, note.velocity);
            started = true;
        }
    }
    return started;
}

void InstrumentTrack::startVoice(int midiNote, int lengthInSteps, int velocity) {
    if (voices.empty()) {   // 第一次用到才建立發聲器
        voices.resize(kMaxVoices);
        for (Voice& voice : voices) {
            voice.sound = makeSound();
        }
    }

    // 找一個空的發聲器；全部都在響的話，搶「最快要結束」的那個
    Voice* target = nullptr;
    for (Voice& voice : voices) {
        if (voice.stepsLeft == 0 && voice.fadeLeft < 0.0 && voice.sound->getStatus() != sf::SoundSource::Status::Playing) {
            target = &voice;
            break;
        }
    }
    if (target == nullptr) {
        target = &*std::min_element(voices.begin(), voices.end(),
                                    [](const Voice& a, const Voice& b) { return a.stepsLeft < b.stepsLeft; });
    }

    // 升 1 個半音 = 播放速度 × 2^(1/12)
    // （組員 B：再乘上 Tune，整條旋律一起移調）
    const float pitch = std::pow(2.f, static_cast<float>(midiNote - rootNote) / 12.f) * tuneRatio();
    const float gain  = gainFor(velocity);
    target->sound->stop();
    target->fadeLeft = -1.0;
    target->sound->setPitch(pitch);
    target->sound->setVolume(100.f * gain);
    target->sound->setPan(static_cast<float>(pan) / static_cast<float>(kMaxPan));
    target->sound->play();
    target->stepsLeft = lengthInSteps;
    target->age       = 0.0;
    target->gain      = gain;
    target->pitch     = pitch;
}

int InstrumentTrack::getSoundingNoteCount() const {
    return static_cast<int>(std::count_if(voices.begin(), voices.end(),
                                          [](const Voice& v) { return v.stepsLeft > 0; }));
}

int InstrumentTrack::getReleasingNoteCount() const {
    return static_cast<int>(std::count_if(voices.begin(), voices.end(),
                                          [](const Voice& v) { return v.fadeLeft >= 0.0; }));
}

void InstrumentTrack::stopVoices() {
    for (Voice& voice : voices) {
        voice.sound->stop();
        voice.stepsLeft = 0;
        voice.fadeLeft  = -1.0;
    }
    lastStep = -1;
}
