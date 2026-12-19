#include "export/Exporter.h"

#include "core/Project.h"

#include <filesystem>
#include <fstream>

std::vector<int> Exporter::barsToExport(const Project& project) {
    const std::vector<int>& song = project.getSong().getBars();
    if (!song.empty()) {
        return song;
    }
    return {project.getCurrentPatternIndex()};
}

void Exporter::saveToFile(const Project& project, const std::string& utf8Path) const {
    // u8path：讓 Windows 上的中文路徑也能正確開啟
    std::ofstream out(std::filesystem::u8path(utf8Path), std::ios::binary | std::ios::trunc);
    if (!out) {
        throw ProjectFileError("Cannot open \"" + utf8Path + "\" for writing.");
    }
    write(project, out);   // 實際寫什麼由子類別決定（virtual）
    out.flush();
    if (!out) {
        throw ProjectFileError("Writing \"" + utf8Path + "\" failed (disk full or no permission?).");
    }
}
