#include "export/SampleCollector.h"

#include "core/Project.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

namespace {

// 兩個檔案內容是不是一模一樣（先比大小，再比內容）
bool sameContent(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    if (fs::file_size(a, ec) != fs::file_size(b, ec) || ec) {
        return false;
    }
    std::ifstream fa(a, std::ios::binary);
    std::ifstream fb(b, std::ios::binary);
    return std::equal(std::istreambuf_iterator<char>(fa), std::istreambuf_iterator<char>(),
                      std::istreambuf_iterator<char>(fb));
}

// path 是不是在 folder 裡面（只看路徑文字，不碰磁碟）
bool isInside(const fs::path& path, const fs::path& folder) {
    const fs::path relative = path.lexically_normal().lexically_relative(folder.lexically_normal());
    return !relative.empty() && !relative.is_absolute() && relative.begin()->u8string() != "..";
}

// 在 folder 裡幫 source 找一個位置：同名而且內容一樣 → 直接用；同名但內容不同 → 「名稱 (2).wav」…
fs::path destinationFor(const fs::path& source, const fs::path& folder) {
    const std::string stem = source.stem().u8string();
    const std::string ext  = source.extension().u8string();
    for (int n = 1;; ++n) {
        const fs::path candidate =
            folder / fs::u8path(n == 1 ? stem + ext : stem + " (" + std::to_string(n) + ")" + ext);
        std::error_code ec;
        if (!fs::exists(candidate, ec) || sameContent(source, candidate)) {
            return candidate;
        }
    }
}

}  // namespace

std::string SampleCollector::soundsFolderFor(const std::string& projectPath) {
    const fs::path path = fs::u8path(projectPath);
    return (path.parent_path() / fs::u8path(path.stem().u8string() + "_sounds")).generic_u8string();
}

SampleCollector::Result SampleCollector::collect(Project& project, const std::string& projectPath) {
    Result         result;
    const fs::path folder  = fs::u8path(soundsFolderFor(projectPath));
    const fs::path samples = fs::u8path(project.getSamplesDir());
    std::map<std::string, std::string> done;   // 原始檔 → 複製到哪裡（同一個檔只處理一次）

    for (int p = 0; p < project.getPatternCount(); ++p) {
        for (InstrumentTrack& track : project.getPattern(p)) {
            if (!track.hasSample()) {
                continue;
            }
            const std::string original = track.getWavFilePath();
            const fs::path    source   = fs::u8path(original);
            if (isInside(source, samples) || isInside(source, folder)) {
                continue;   // 內建音色、或已經收進來了
            }
            auto it = done.find(original);
            if (it == done.end()) {
                std::error_code ec;
                fs::create_directories(folder, ec);
                const fs::path target = destinationFor(source, folder);
                if (!fs::exists(target, ec)) {
                    fs::copy_file(source, target, ec);
                    if (ec) {
                        result.failed.push_back(original);
                        done[original] = "";
                        continue;
                    }
                    ++result.copied;
                }
                it = done.emplace(original, target.generic_u8string()).first;
            }
            if (!it->second.empty()) {
                track.relocateSample(it->second);
            }
        }
    }
    return result;
}
