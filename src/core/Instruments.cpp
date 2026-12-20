#include "core/Instruments.h"

#include "core/Lang.h"
#include "core/Pattern.h"

#include <nlohmann/json.hpp>

#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>

namespace instruments {

namespace fs = std::filesystem;

namespace {

struct CategoryText {
    Category    category;
    const char* id;
    const char* name;
};

constexpr std::array<CategoryText, kCategoryCount> kCategories = {{
    {Category::Bass, "bass", "Bass"},
    {Category::Keys, "keys", "Keys"},
    {Category::Mallets, "mallets", "Mallets & plucks"},
    {Category::Synth, "synth", "Synth"},
    {Category::Lead, "lead", "Lead & other"},
}};

std::optional<Category> categoryFromId(const std::string& id) {
    for (const CategoryText& c : kCategories) {
        if (id == c.id) return c.category;
    }
    return std::nullopt;
}

std::string text(const nlohmann::json& in, const char* key) {
    const auto it = in.find(key);
    return it != in.end() && it->is_string() ? it->get<std::string>() : std::string();
}

}  // namespace

const char* categoryId(Category category) {
    for (const CategoryText& c : kCategories) {
        if (c.category == category) return c.id;
    }
    return "";
}

const char* categoryName(Category category) {
    for (const CategoryText& c : kCategories) {
        if (c.category == category) return c.name;
    }
    return "";
}

const char* Instrument::description() const {
    return lang::getLanguage() == lang::Language::Chinese && !aboutZh.empty() ? aboutZh.c_str() : about.c_str();
}

std::vector<Instrument> loadCatalog(const std::string& samplesDir) {
    std::vector<Instrument> list;
    std::ifstream           file(fs::u8path(samplesDir) / "instruments" / "instruments.json", std::ios::binary);
    if (!file) {
        return list;
    }
    nlohmann::json in;
    try {
        in = nlohmann::json::parse(file);
    } catch (const std::exception&) {
        return list;
    }
    const auto entries = in.find("instruments");
    if (entries == in.end() || !entries->is_array()) {
        return list;
    }
    for (const nlohmann::json& e : *entries) {
        try {
            Instrument item;
            item.id   = text(e, "id");
            item.name = text(e, "name");
            const std::string fileName = text(e, "file");
            const auto        category = categoryFromId(text(e, "category"));
            if (item.id.empty() || fileName.empty() || !category) {
                continue;
            }
            item.category = *category;
            // 正規化："instruments/../bass.wav" → "bass.wav"（跟 Pattern::makeDefault、存檔的寫法一樣）
            item.relativePath =
                (fs::u8path("instruments") / fs::u8path(fileName)).lexically_normal().generic_u8string();
            item.rootNote  = e.value("root", 60);
            item.octave    = e.value("octave", 3);
            item.gmProgram = e.value("gm_program", 0);
            item.release   = e.value("release", InstrumentTrack::kDefaultRelease);
            item.about     = text(e, "about");
            item.aboutZh   = text(e, "about_zh");
            item.source    = text(e, "source");
            item.license   = text(e, "license");
            if (item.name.empty()) {
                item.name = item.id;
            }
            list.push_back(std::move(item));
        } catch (const std::exception&) {
            // 這一筆的數字欄位型態不對：跳過這一筆
        }
    }
    return list;
}

const std::vector<Instrument>& builtIn(const std::string& samplesDir) {
    static std::map<std::string, std::vector<Instrument>> cache;
    auto it = cache.find(samplesDir);
    if (it == cache.end()) {
        it = cache.emplace(samplesDir, loadCatalog(samplesDir)).first;
    }
    return it->second;
}

const Instrument* find(const std::string& samplesDir, const std::string& id) {
    for (const Instrument& item : builtIn(samplesDir)) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

const Instrument* findByTrack(const InstrumentTrack& track, const std::string& samplesDir) {
    if (track.getWavFilePath().empty()) {
        return nullptr;
    }
    const fs::path relative = fs::u8path(track.getWavFilePath())
                                  .lexically_normal()
                                  .lexically_relative(fs::u8path(samplesDir).lexically_normal());
    const std::string key = relative.generic_u8string();
    for (const Instrument& item : builtIn(samplesDir)) {
        if (item.relativePath == key) return &item;
    }
    return nullptr;
}

int addTo(Pattern& pattern, const Instrument& instrument, const std::string& samplesDir) {
    InstrumentTrack& track = pattern.addTrack(instrument.name);
    track.setKind(TrackKind::Melody);
    track.setRootNote(instrument.rootNote);
    track.setOctave(instrument.octave);
    track.setRelease(instrument.release);
    // 「資料夾 + "/" + 相對路徑」：存檔時才認得是內建音色（存成 builtinSample）
    track.loadWavFile(samplesDir + "/" + instrument.relativePath);
    return pattern.getTrackCount() - 1;
}

}  // namespace instruments
