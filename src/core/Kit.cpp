#include "core/Kit.h"

#include "core/Lang.h"
#include "core/Project.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>

namespace kit {

namespace fs = std::filesystem;

namespace {

struct RoleText {
    Role        role;
    const char* id;
    const char* name;
};

constexpr std::array<RoleText, kRoleCount> kRoles = {{
    {Role::Kick, "kick", "Kick"},
    {Role::Snare, "snare", "Snare"},
    {Role::Rim, "rim", "Rim"},
    {Role::Clap, "clap", "Clap"},
    {Role::ClosedHat, "closed_hat", "Hi-Hat"},
    {Role::OpenHat, "open_hat", "Open Hat"},
    {Role::Crash, "crash", "Crash"},
    {Role::Ride, "ride", "Ride"},
    {Role::LowTom, "low_tom", "Low Tom"},
    {Role::Tom, "tom", "Mid Tom"},
    {Role::HighTom, "high_tom", "High Tom"},
    {Role::Cowbell, "cowbell", "Cowbell"},
    {Role::HighConga, "high_conga", "Hi Conga"},
    {Role::LowConga, "low_conga", "Low Conga"},
    {Role::Shaker, "shaker", "Shaker"},
    {Role::Clave, "clave", "Clave"},
}};

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// "Hi-Hat 2" → {"hi", "hat", "2"}
std::vector<std::string> words(const std::string& text) {
    std::vector<std::string> out;
    std::string              current;
    for (unsigned char c : lowercase(text)) {
        if (std::isalnum(c)) {
            current += static_cast<char>(c);
        } else if (!current.empty()) {
            out.push_back(current);
            current.clear();
        }
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

// 正規化後相對 folder 的路徑（"kits/808/kick.wav"）；不在 folder 裡面回傳 nullopt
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

std::string text(const nlohmann::json& in, const char* key) {
    const auto it = in.find(key);
    return it != in.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::optional<KitInfo> readKit(const fs::path& folder) {
    std::ifstream file(folder / "kit.json", std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    try {
        const nlohmann::json in = nlohmann::json::parse(file);
        KitInfo kit;
        kit.id      = folder.filename().u8string();
        kit.name    = text(in, "name");
        kit.maker   = text(in, "maker");
        kit.year    = in.value("year", 0);
        kit.about   = text(in, "about");
        kit.aboutZh = text(in, "about_zh");
        kit.source  = text(in, "source");
        kit.license = text(in, "license");
        for (const nlohmann::json& s : in.at("sounds")) {
            Sound sound;
            sound.role = roleFromId(text(s, "role"));
            // 例如預設鼓組寫 "../../kick.wav"，正規化成 "kick.wav"
            sound.relativePath =
                (fs::u8path("kits") / kit.id / fs::u8path(text(s, "file"))).lexically_normal().generic_u8string();
            sound.name = text(s, "name");
            if (sound.name.empty()) {
                sound.name = defaultName(sound.role);
            }
            if (sound.role != Role::Unknown && kit.find(sound.role) == nullptr) {
                kit.sounds.push_back(sound);
            }
        }
        if (kit.name.empty()) {
            kit.name = kit.id;
        }
        return kit;
    } catch (const std::exception&) {
        return std::nullopt;   // kit.json 壞掉：跳過這套鼓組
    }
}

// 同一個 Pattern 有 closed 和 open hat、而且都還沒分組：放進第 1 組（打 closed 會切掉 open）
void chokeHats(Pattern& pattern, const std::string& samplesDir) {
    int closed = -1, open = -1;
    for (int i = 0; i < pattern.getTrackCount(); ++i) {
        const Role role = roleOfTrack(pattern.getTrack(i), samplesDir);
        if (role == Role::ClosedHat && closed < 0) closed = i;
        if (role == Role::OpenHat && open < 0) open = i;
    }
    if (closed >= 0 && open >= 0 && pattern.getTrack(closed).getChokeGroup() == 0 &&
        pattern.getTrack(open).getChokeGroup() == 0) {
        pattern.getTrack(closed).setChokeGroup(1);
        pattern.getTrack(open).setChokeGroup(1);
    }
}

}  // namespace

const char* roleId(Role role) {
    for (const RoleText& r : kRoles) {
        if (r.role == role) return r.id;
    }
    return "";
}

Role roleFromId(const std::string& id) {
    const std::string key = lowercase(id);
    for (const RoleText& r : kRoles) {
        if (key == r.id) return r.role;
    }
    if (key == "hihat") return Role::ClosedHat;   // 預設鼓組的檔名
    return Role::Unknown;
}

const char* defaultName(Role role) {
    for (const RoleText& r : kRoles) {
        if (r.role == role) return r.name;
    }
    return "Track";
}

Role roleOf(const std::string& trackName) {
    const std::vector<std::string> w = words(trackName);
    const std::string              all = lowercase(trackName);
    auto word = [&w](const char* x) { return std::find(w.begin(), w.end(), x) != w.end(); };
    auto has  = [&all](const char* x) { return all.find(x) != std::string::npos; };
    const bool high = word("hi") || word("high");
    const bool low  = word("lo") || word("low") || word("floor");

    // 先判斷比較長、比較明確的名字，"Open Hat" 要在 "Hat" 之前
    if (has("open")) return Role::OpenHat;
    if (has("kick") || has("bass drum") || word("bd")) return Role::Kick;
    if (has("snare") || word("sd")) return Role::Snare;
    if (has("clap") || word("cp")) return Role::Clap;
    if (has("hat") || word("hh") || word("ch")) return Role::ClosedHat;
    if (has("rim") || has("side") || has("stick") || word("rs")) return Role::Rim;
    if (has("ride")) return Role::Ride;   // 在 cymbal 之前："Ride Cymbal" 是 ride
    if (has("crash") || has("cymbal")) return Role::Crash;
    if (has("cowbell") || word("cb")) return Role::Cowbell;
    if (has("conga") || has("bongo") || has("quinto") || has("tumba")) {
        return low || has("tumba") ? Role::LowConga : Role::HighConga;
    }
    if (has("tom")) {
        if (low) return Role::LowTom;
        if (high) return Role::HighTom;
        return Role::Tom;
    }
    if (has("shaker") || has("maraca") || has("tamb") || has("cabasa")) return Role::Shaker;
    if (has("clave") || has("guiro") || has("block") || has("wood")) return Role::Clave;
    return Role::Unknown;
}

const Sound* KitInfo::find(Role role) const {
    for (const Sound& s : sounds) {
        if (s.role == role) return &s;
    }
    return nullptr;
}

int KitInfo::decade() const { return year > 0 ? year / 10 * 10 : 0; }

const char* KitInfo::description() const {
    return lang::getLanguage() == lang::Language::Chinese && !aboutZh.empty() ? aboutZh.c_str() : about.c_str();
}

std::vector<KitInfo> loadCatalog(const std::string& samplesDir) {
    std::vector<KitInfo> kits;
    std::error_code      ec;
    const fs::path       root = fs::u8path(samplesDir) / "kits";
    for (const fs::directory_entry& entry : fs::directory_iterator(root, ec)) {
        if (entry.is_directory(ec)) {
            if (auto kit = readKit(entry.path())) {
                kits.push_back(std::move(*kit));
            }
        }
    }
    // 預設鼓組第一個，其他照年份（沒有年份的放最後），同一年照名稱
    auto rank = [](const KitInfo& k) { return k.id == "default" ? -1 : (k.year == 0 ? 1 << 20 : k.year); };
    std::sort(kits.begin(), kits.end(), [&rank](const KitInfo& a, const KitInfo& b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : a.name < b.name;
    });
    return kits;
}

const std::vector<KitInfo>& builtInKits(const std::string& samplesDir) {
    static std::map<std::string, std::vector<KitInfo>> cache;
    auto it = cache.find(samplesDir);
    if (it == cache.end()) {
        it = cache.emplace(samplesDir, loadCatalog(samplesDir)).first;
    }
    return it->second;
}

const KitInfo* findKit(const std::string& samplesDir, const std::string& kitId) {
    for (const KitInfo& kit : builtInKits(samplesDir)) {
        if (kit.id == kitId) return &kit;
    }
    return nullptr;
}

std::string sampleFor(const std::string& samplesDir, const std::string& kitId, Role role) {
    const KitInfo* kit   = findKit(samplesDir, kitId);
    const Sound*   sound = kit != nullptr ? kit->find(role) : nullptr;
    if (sound == nullptr) {
        return "";
    }
    // 跟 Pattern::makeDefault、讀檔時一樣用「資料夾 + "/" + 相對路徑」，存檔時才認得是內建音色
    const std::string path = samplesDir + "/" + sound->relativePath;
    std::error_code   ec;
    return fs::exists(fs::u8path(path), ec) ? path : "";
}

// 這條音軌載入的是哪一套鼓組的哪個聲音；不是內建鼓組的音檔回傳 nullptr
const Sound* findSound(const InstrumentTrack& track, const std::string& samplesDir) {
    const auto relative = relativeInside(track.getWavFilePath(), samplesDir);
    if (!relative) {
        return nullptr;
    }
    for (const KitInfo& kit : builtInKits(samplesDir)) {
        for (const Sound& sound : kit.sounds) {
            if (sound.relativePath == *relative) return &sound;
        }
    }
    return nullptr;
}

Role roleOfTrack(const InstrumentTrack& track, const std::string& samplesDir) {
    if (track.isMelody()) {
        return Role::Unknown;
    }
    if (track.getWavFilePath().empty()) {
        return roleOf(track.getTrackName());   // 還沒有音檔：只能看名字
    }
    // 內建鼓組的音檔 → 查 kit.json；自己的音檔、或內建資料夾裡不是鼓的聲音（bass.wav）→ Unknown
    const Sound* sound = findSound(track, samplesDir);
    return sound != nullptr ? sound->role : Role::Unknown;
}

UseResult useKit(Pattern& pattern, const std::string& samplesDir, const std::string& kitId) {
    UseResult      result;
    const KitInfo* kit = findKit(samplesDir, kitId);
    if (kit == nullptr) {
        return result;
    }

    // 1 + 3：已經有的鼓聲換掉，或（新鼓組沒有時）刪掉 / 保留
    for (int i = pattern.getTrackCount() - 1; i >= 0; --i) {
        InstrumentTrack& track = pattern.getTrack(i);
        const Role       role  = roleOfTrack(track, samplesDir);
        if (role == Role::Unknown) {
            continue;   // 旋律、自己的音檔、認不出來的：不動
        }
        const Sound* sound = kit->find(role);
        if (sound == nullptr) {
            if (track.getActiveStepCount() == 0 && !track.getWavFilePath().empty()) {
                pattern.removeTrack(i);
                ++result.removed;
            } else {
                ++result.kept;
            }
            continue;
        }
        const Sound* old = findSound(track, samplesDir);
        const bool   defaultNamed =
            track.getTrackName() == defaultName(role) || (old != nullptr && track.getTrackName() == old->name);
        const std::string path = samplesDir + "/" + sound->relativePath;
        if (path != track.getWavFilePath() && track.loadWavFile(path)) {
            ++result.replaced;
        }
        if (defaultNamed) {
            track.setTrackName(sound->name);
        }
    }

    // 2：還沒有的聲音加在最後
    for (const Sound& sound : kit->sounds) {
        const bool present = std::any_of(pattern.begin(), pattern.end(), [&](const InstrumentTrack& t) {
            return roleOfTrack(t, samplesDir) == sound.role;
        });
        if (present) {
            continue;
        }
        InstrumentTrack& track = pattern.addTrack(sound.name);
        if (track.loadWavFile(samplesDir + "/" + sound.relativePath)) {
            ++result.added;
        } else {
            pattern.removeTrack(pattern.getTrackCount() - 1);
        }
    }

    // 4：鼓組的音軌照 kit.json 的順序排到最前面（穩定排序：同一個角色有兩條時維持原本先後）
    auto orderOf = [&](const InstrumentTrack& t) {
        const Role role = roleOfTrack(t, samplesDir);
        for (std::size_t k = 0; k < kit->sounds.size(); ++k) {
            if (kit->sounds[k].role == role) return static_cast<int>(k);
        }
        return static_cast<int>(kit->sounds.size());   // 其他音軌排在後面
    };
    for (int target = 0; target < pattern.getTrackCount(); ++target) {
        int best = target;
        for (int i = target + 1; i < pattern.getTrackCount(); ++i) {
            if (orderOf(pattern.getTrack(i)) < orderOf(pattern.getTrack(best))) best = i;
        }
        if (best != target) {
            pattern.moveTrack(best, target);
        }
    }

    chokeHats(pattern, samplesDir);
    return result;
}

int apply(Project& project, const std::string& kitId) {
    const std::string& dir = project.getSamplesDir();
    int                changed = 0;
    for (Pattern& pattern : project) {
        for (InstrumentTrack& track : pattern) {
            const std::string path = sampleFor(dir, kitId, roleOfTrack(track, dir));
            if (!path.empty() && path != track.getWavFilePath() && track.loadWavFile(path)) {
                ++changed;
            }
        }
        chokeHats(pattern, dir);
    }
    return changed;
}

}  // namespace kit
