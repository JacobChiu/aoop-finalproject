#include "export/JsonExporter.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <utility>

using json   = nlohmann::json;
namespace fs = std::filesystem;

namespace {

constexpr const char* kAppId = "16-step-drum-machine";

// 如果 file 在 folder 裡面，回傳相對路徑（用 / 分隔），否則回傳空的
std::optional<std::string> relativeInside(const std::string& file, const std::string& folder) {
    if (file.empty() || folder.empty()) {
        return std::nullopt;
    }
    const fs::path relative =
        fs::u8path(file).lexically_normal().lexically_relative(fs::u8path(folder).lexically_normal());
    if (relative.empty() || relative.is_absolute() || relative.begin()->u8string() == "..") {
        return std::nullopt;
    }
    return relative.generic_u8string();
}

json trackToJson(const InstrumentTrack& track, const std::string& samplesDir, const std::string& projectFolder) {
    json out;
    out["name"]   = track.getTrackName();
    out["volume"] = track.getVolume();
    // 音色調整：和預設值一樣就不寫，舊的檔案也讀得回來
    if (track.getTune() != 0) {
        out["tune"] = track.getTune();
    }
    if (track.getDecay() != InstrumentTrack::kMaxDecay) {
        out["decay"] = track.getDecay();
    }
    if (track.isMelody() && track.getRelease() != InstrumentTrack::kDefaultRelease) {
        out["release"] = track.getRelease();   // 旋律的 release 秒數：預設值就不寫
    }
    if (track.getFilter() != 0) {
        out["filter"] = track.getFilter();   // 濾波旋鈕：0（關）就不寫
    }
    if (track.getPan() != 0) {
        out["pan"] = track.getPan();
    }
    if (track.getChokeGroup() != 0) {
        out["choke"] = track.getChokeGroup();
    }
    if (track.isMuted()) {
        out["mute"] = true;   // 沒有靜音 / Solo 就不寫，檔案比較乾淨
    }
    if (track.isSoloed()) {
        out["solo"] = true;
    }
    if (track.hasSample()) {
        if (const auto builtin = relativeInside(track.getWavFilePath(), samplesDir)) {
            out["builtinSample"] = *builtin;
        } else if (const auto local = relativeInside(track.getWavFilePath(), projectFolder)) {
            out["sampleFile"] = *local;   // 在專案資料夾裡（例如 my beat_sounds/）：整個資料夾搬走也找得到
        } else {
            out["sampleFile"] = fs::u8path(track.getWavFilePath()).generic_u8string();
        }
    }
    std::string      steps;
    std::vector<int> velocity;
    for (int i = 0; i < Pattern::kStepCount; ++i) {
        const Step& step = track.getStep(i);
        steps += step.getIsActive() ? 'x' : '.';
        velocity.push_back(step.getVelocity());
    }
    out["steps"]    = steps;
    out["velocity"] = velocity;
    std::vector<int> chance;
    bool             anyChance = false;
    for (int i = 0; i < Pattern::kStepCount; ++i) {
        chance.push_back(track.getStep(i).getProbability());
        anyChance = anyChance || chance.back() < Step::kMaxProbability;
    }
    std::vector<int> ratchet;
    bool             anyRatchet = false;
    for (int i = 0; i < Pattern::kStepCount; ++i) {
        ratchet.push_back(track.getStep(i).getRatchet());
        anyRatchet = anyRatchet || ratchet.back() > 1;
    }
    if (anyRatchet) {
        out["ratchet"] = ratchet;   // 連打：全部 1 下就不寫
    }
    if (anyChance) {
        out["chance"] = chance;   // 機率格：全部 100% 就不寫
    }
    std::vector<std::string> condition;
    bool                     anyCondition = false;
    for (int i = 0; i < Pattern::kStepCount; ++i) {
        const Step& step = track.getStep(i);
        condition.push_back(std::to_string(step.getConditionA()) + ":" + std::to_string(step.getConditionB()));
        anyCondition = anyCondition || step.getConditionB() > 1;
    }
    if (anyCondition) {
        out["condition"] = condition;   // 條件觸發 "A:B"：全部 1:1 就不寫
    }

    // 旋律音軌（組員 A）。鼓音軌不寫這些欄位，舊的存檔也能照常讀取。
    if (track.isMelody()) {
        out["kind"]     = "melody";
        out["octave"]   = track.getOctave();
        out["rootNote"] = track.getRootNote();
        json notes      = json::array();
        for (const Note& note : track.getNotes()) {
            notes.push_back({{"step", note.step},
                             {"row", note.row},
                             {"length", note.length},
                             {"velocity", note.velocity}});
        }
        out["notes"] = std::move(notes);
    }
    return out;
}

void trackFromJson(const json& in, Pattern& pattern, const std::string& samplesDir, const std::string& projectFolder,
                   std::vector<std::string>* missingSamples) {
    if (!in.is_object()) {
        throw ProjectFileError("A track in the file is not valid.");
    }
    InstrumentTrack& track = pattern.addTrack(in.value("name", std::string()));
    track.setVolume(in.value("volume", InstrumentTrack::kDefaultVolume));
    track.setMuted(in.value("mute", false));
    track.setSoloed(in.value("solo", false));
    track.setTune(in.value("tune", 0));
    track.setDecay(in.value("decay", InstrumentTrack::kMaxDecay));
    track.setPan(in.value("pan", 0));
    track.setFilter(in.value("filter", 0));
    track.setRelease(in.value("release", InstrumentTrack::kDefaultRelease));
    track.setChokeGroup(in.value("choke", 0));

    std::string samplePath;
    if (in.contains("builtinSample")) {
        // 跟 Pattern::makeDefault 用一樣的組法（資料夾 + "/" + 檔名），同一個音檔的路徑字串才會一致。
        // （不用 path 的 / 運算子：它在 Windows 會插入 '\'，變成 "samples\kick.wav" 和 "samples/kick.wav" 兩種寫法）
        samplePath = samplesDir + "/" + in.at("builtinSample").get<std::string>();
    } else if (in.contains("sampleFile")) {
        samplePath = in.at("sampleFile").get<std::string>();
        // 相對路徑：從專案檔所在的資料夾找（和內建音色一樣用 "/" 接起來）
        if (!samplePath.empty() && !fs::u8path(samplePath).is_absolute() && !projectFolder.empty()) {
            samplePath = projectFolder + "/" + samplePath;
        }
    }
    if (!samplePath.empty() && !track.loadWavFile(samplePath) && missingSamples != nullptr) {
        missingSamples->push_back(samplePath);
    }

    const std::string steps = in.value("steps", std::string());
    for (int i = 0; i < Pattern::kStepCount && i < static_cast<int>(steps.size()); ++i) {
        track.setStepActive(i, steps[i] == 'x' || steps[i] == 'X');
    }
    if (in.contains("velocity")) {
        const json& velocity = in.at("velocity");
        if (!velocity.is_array()) {
            throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid velocity data.");
        }
        for (int i = 0; i < Pattern::kStepCount && i < static_cast<int>(velocity.size()); ++i) {
            track.getStep(i).setVelocity(velocity.at(i).get<int>());   // 超出 0~127 會被夾住
        }
    }
    if (in.contains("ratchet")) {   // 連打（沒有這個欄位 = 每格 1 下）
        const json& ratchet = in.at("ratchet");
        if (!ratchet.is_array()) {
            throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid ratchet data.");
        }
        for (int i = 0; i < Pattern::kStepCount && i < static_cast<int>(ratchet.size()); ++i) {
            track.getStep(i).setRatchet(ratchet.at(i).get<int>());
        }
    }
    if (in.contains("chance")) {   // 機率格（沒有這個欄位 = 全部 100%）
        const json& chance = in.at("chance");
        if (!chance.is_array()) {
            throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid chance data.");
        }
        for (int i = 0; i < Pattern::kStepCount && i < static_cast<int>(chance.size()); ++i) {
            track.getStep(i).setProbability(chance.at(i).get<int>());
        }
    }

    if (in.contains("condition")) {   // 條件觸發（沒有這個欄位 = 全部 1:1，每次都響）
        const json& condition = in.at("condition");
        if (!condition.is_array()) {
            throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid condition data.");
        }
        for (int i = 0; i < Pattern::kStepCount && i < static_cast<int>(condition.size()); ++i) {
            const std::string text  = condition.at(i).get<std::string>();
            const auto        colon = text.find(':');
            if (colon == std::string::npos) {
                throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid condition data.");
            }
            track.getStep(i).setCondition(std::atoi(text.substr(0, colon).c_str()),
                                          std::atoi(text.substr(colon + 1).c_str()));
        }
    }

    // 旋律音軌（組員 A）。沒有 "kind" 的舊存檔一律當作鼓音軌。
    if (in.value("kind", std::string("drum")) == "melody") {
        track.setKind(TrackKind::Melody);
        track.setOctave(in.value("octave", InstrumentTrack::kDefaultOctave));
        track.setRootNote(in.value("rootNote", InstrumentTrack::kDefaultRootNote));
        const json notes = in.value("notes", json::array());
        if (!notes.is_array()) {
            throw ProjectFileError("Track \"" + track.getTrackName() + "\" has invalid note data.");
        }
        for (const json& note : notes) {
            try {
                track.addNote(note.at("step").get<int>(), note.at("row").get<int>(),
                              note.value("length", 1), note.value("velocity", Step::kDefaultVelocity));
            } catch (const std::exception&) {   // 欄位缺少、型別不對，或格子 / 音高超出範圍
                throw ProjectFileError("Track \"" + track.getTrackName() + "\" has an invalid note.");
            }
        }
    }
}

}  // namespace

// ---- Exporter 介面 ----------------------------------------------------------

void JsonExporter::setIncludeSelection(bool include) { includeSelection = include; }

std::string JsonExporter::formatName() const { return "Drum machine project (JSON)"; }

std::string JsonExporter::fileExtension() const { return "json"; }

void JsonExporter::write(const Project& project, std::ostream& out) const {
    json root;
    root["app"]            = kAppId;
    root["version"]        = kFormatVersion;
    root["bpm"]            = project.getBpm();
    root["swing"]          = project.getSwing();
    if (includeSelection) {
        root["currentPattern"] = project.getCurrentPatternIndex();
    }
    root["patterns"]       = json::array();
    for (const Pattern& pattern : project) {
        json jsonPattern;
        jsonPattern["name"]   = pattern.getName();
        if (!pattern.isEnabled()) {   // 只在關掉時才寫，預設打開的 Pattern 存檔內容跟以前一模一樣（組員 A）
            jsonPattern["enabled"] = false;
        }
        jsonPattern["tracks"] = json::array();
        for (const InstrumentTrack& track : pattern) {
            jsonPattern["tracks"].push_back(trackToJson(track, project.getSamplesDir(), projectFolder));
        }
        root["patterns"].push_back(std::move(jsonPattern));
    }
    root["song"] = project.getSong().getBars();   // 歌曲：每一小節播哪個 Pattern（index）
    // replace：萬一名稱裡有不合法的 UTF-8，換成 � 而不是讓整個存檔失敗
    out << root.dump(2, ' ', false, json::error_handler_t::replace) << '\n';
    if (!out) {
        throw ProjectFileError("Writing the project failed.");
    }
}

// ---- 讀檔 -------------------------------------------------------------------

Project JsonExporter::read(std::istream& in, const std::string& samplesDir,
                           std::vector<std::string>* missingSamples) const {
    json root;
    try {
        root = json::parse(in);
    } catch (const json::parse_error&) {
        throw ProjectFileError("This file is not valid JSON, so it cannot be opened as a project.");
    }

    try {
        if (!root.is_object() || root.value("app", std::string()) != kAppId) {
            throw ProjectFileError("This JSON file is not a drum machine project.");
        }
        const int version = root.value("version", 0);
        if (version < 1 || version > kFormatVersion) {
            throw ProjectFileError("Project file version " + std::to_string(version) +
                                   " is not supported by this program.");
        }
        const json& patterns = root.at("patterns");
        if (!patterns.is_array() || patterns.empty()) {
            throw ProjectFileError("The project file contains no patterns.");
        }

        Project project(samplesDir);   // 建構時會有一個預設的 Pattern 1，讀完後刪掉
        for (const json& jsonPattern : patterns) {
            if (!jsonPattern.is_object()) {
                throw ProjectFileError("A pattern in the file is not valid.");
            }
            Pattern pattern(jsonPattern.value("name", std::string("Pattern")));
            pattern.setEnabled(jsonPattern.value("enabled", true));   // 舊檔案沒有這個欄位 = 打開（組員 A）
            for (const json& jsonTrack : jsonPattern.value("tracks", json::array())) {
                trackFromJson(jsonTrack, pattern, samplesDir, projectFolder, missingSamples);
            }
            project.addPattern(std::move(pattern));
        }
        project.removePattern(0);   // 拿掉建構時的預設 Pattern

        // 歌曲（沒有這個欄位 = 空的歌，舊檔案也能開）
        for (const json& bar : root.value("song", json::array())) {
            const int patternIndex = bar.get<int>();
            if (patternIndex < 0 || patternIndex >= project.getPatternCount()) {
                throw ProjectFileError("The song uses pattern " + std::to_string(patternIndex + 1) +
                                       ", which does not exist in this file.");
            }
            project.getSong().appendBar(patternIndex);   // 超過上限（64 小節）的部分不讀
        }

        project.setBpm(root.value("bpm", Project::kDefaultBpm));
        project.setSwing(root.value("swing", Project::kMinSwing));   // 舊檔案沒有：不搖擺
        const int current = root.value("currentPattern", 0);
        project.selectPattern(current >= 0 && current < project.getPatternCount() ? current : 0);
        return project;
    } catch (const json::exception&) {
        // 欄位型別不對（例如 bpm 是文字）等等
        throw ProjectFileError("The project file is damaged or was edited incorrectly.");
    }
}

Project JsonExporter::loadFromFile(const std::string& utf8Path, const std::string& samplesDir,
                                   std::vector<std::string>* missingSamples) const {
    std::ifstream in(fs::u8path(utf8Path), std::ios::binary);
    if (!in) {
        throw ProjectFileError("Cannot open \"" + utf8Path + "\".");
    }
    JsonExporter reader = *this;   // 相對路徑從這個檔案所在的資料夾找
    reader.setProjectFolder(fs::u8path(utf8Path).parent_path().generic_u8string());
    return reader.read(in, samplesDir, missingSamples);
}

void JsonExporter::setProjectFolder(std::string utf8Folder) {
    projectFolder = std::move(utf8Folder);
}
