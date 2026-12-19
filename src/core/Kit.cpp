#include "core/Kit.h"

#include "core/Project.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>

namespace kit {

namespace {

constexpr std::array<Role, 6> kRoles = {Role::Kick, Role::Snare, Role::ClosedHat, Role::OpenHat, Role::Clap, Role::Tom};

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool has(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

const char* kitFileName(Role role) {
    switch (role) {
        case Role::Kick: return "kick.wav";
        case Role::Snare: return "snare.wav";
        case Role::ClosedHat: return "closed_hat.wav";
        case Role::OpenHat: return "open_hat.wav";
        case Role::Clap: return "clap.wav";
        case Role::Tom: return "tom.wav";
        case Role::Unknown: break;
    }
    return "";
}

// 預設鼓組：assets/samples/ 本來的四個聲音
const char* defaultFileName(Role role) {
    switch (role) {
        case Role::Kick: return "kick.wav";
        case Role::Snare: return "snare.wav";
        case Role::ClosedHat: return "hihat.wav";
        case Role::Clap: return "clap.wav";
        default: return "";
    }
}

// 同一個 Pattern 有 closed 和 open hat、而且都還沒分組：放進第 1 組（打 closed 會切掉 open）
void chokeHats(Pattern& pattern) {
    int closed = -1, open = -1;
    for (int i = 0; i < pattern.getTrackCount(); ++i) {
        const InstrumentTrack& track = pattern.getTrack(i);
        if (track.isMelody()) {
            continue;
        }
        const Role role = roleOf(track.getTrackName());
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

const std::vector<KitInfo>& builtInKits() {
    static const std::vector<KitInfo> kits = {
        {"default", "Default"}, {"808", "808"}, {"909", "909"}, {"lofi", "Lo-fi"}};
    return kits;
}

Role roleOf(const std::string& trackName) {
    const std::string name = lowercase(trackName);
    if (has(name, "open")) return Role::OpenHat;
    if (has(name, "kick") || has(name, "bd") || has(name, "bass drum")) return Role::Kick;
    if (has(name, "snare") || has(name, "sd")) return Role::Snare;
    if (has(name, "hat") || has(name, "hh")) return Role::ClosedHat;
    if (has(name, "clap") || has(name, "cp")) return Role::Clap;
    if (has(name, "tom")) return Role::Tom;
    return Role::Unknown;
}

const char* defaultName(Role role) {
    switch (role) {
        case Role::Kick: return "Kick";
        case Role::Snare: return "Snare";
        case Role::ClosedHat: return "Hi-Hat";
        case Role::OpenHat: return "Open Hat";
        case Role::Clap: return "Clap";
        case Role::Tom: return "Tom";
        case Role::Unknown: break;
    }
    return "Track";
}

std::string sampleFor(const std::string& samplesDir, const std::string& kitId, Role role) {
    const std::string file = kitId == "default" ? defaultFileName(role) : kitFileName(role);
    if (file.empty()) {
        return "";
    }
    const std::string path = kitId == "default" ? samplesDir + "/" + file : samplesDir + "/kits/" + kitId + "/" + file;
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::u8path(path), ec) ? path : "";
}

int apply(Project& project, const std::string& kitId) {
    int changed = 0;
    for (int p = 0; p < project.getPatternCount(); ++p) {
        Pattern& pattern = project.getPattern(p);
        for (InstrumentTrack& track : pattern) {
            if (track.isMelody()) {
                continue;
            }
            const std::string path = sampleFor(project.getSamplesDir(), kitId, roleOf(track.getTrackName()));
            if (!path.empty() && path != track.getWavFilePath() && track.loadWavFile(path)) {
                ++changed;
            }
        }
        chokeHats(pattern);
    }
    return changed;
}

int addMissing(Pattern& pattern, const std::string& samplesDir, const std::string& kitId) {
    int added = 0;
    for (Role role : kRoles) {
        const bool present = std::any_of(pattern.begin(), pattern.end(), [role](const InstrumentTrack& t) {
            return !t.isMelody() && roleOf(t.getTrackName()) == role;
        });
        const std::string path = sampleFor(samplesDir, kitId, role);
        if (present || path.empty()) {
            continue;
        }
        InstrumentTrack& track = pattern.addTrack(defaultName(role));
        if (track.loadWavFile(path)) {
            ++added;
        } else {
            pattern.removeTrack(pattern.getTrackCount() - 1);
        }
    }
    chokeHats(pattern);
    return added;
}

}  // namespace kit
