// The wave files xt_files' Import Wave check imports: XtImportTestWaves.h (v610).
#ifdef XT_FILES_MAIN
#include "XtImportTestWaves.h"
#include "XtFiles.h"
#include "XtProjectCheck.h"
#include "XtProjectEdit.h"
#include <algorithm>

namespace {
namespace fs = std::filesystem;
// Of the files found in each project's Wave folder (XT files, .vpw waves), how many the check imports
constexpr size_t kXtWavesTaken = 3;
constexpr char kSoftwareFolder[] = "Vsynth_Software";


// Whether a file found has an extension an import takes (the model's own rule is what's checked: this is the check's)
bool importableFound(const fs::path& p) {
    std::string e = p.extension().string();
    std::ranges::transform(e, e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return e == ".wav" || e == ".aif" || e == ".aiff" || e == ".vpw";
}

void addFound(const fs::path& folder, size_t most, std::vector<XtImportTestWave>& out) {
    std::vector<fs::path> files;
    std::error_code e;
    for (fs::directory_iterator it(folder, e), end; !e && it != end; it.increment(e))
        if (it->is_regular_file() && importableFound(it->path()) && !xtHiddenName(it->path().filename().string()))
            files.push_back(it->path());
    std::ranges::sort(files);
    files.resize(std::min(files.size(), most));
    for (const fs::path& p : files)
        out.push_back({ p.filename().string(), xtEditBytes(xtFileBytes(p)), std::nullopt, std::nullopt, false });
}
} // namespace

std::vector<XtImportTestWave> xtImportTestWaves(const std::string& rom) {
    std::vector<XtImportTestWave> out = xtMadeTestWaves();
    for (const fs::path& project : xtProjectFoldersBeside(rom)) {
        addFound(project, SIZE_MAX, out);
        addFound(project / "Wave", kXtWavesTaken, out);
    }
    // The V-Synth projects among the Roland software beside analysis/ (<repo>/Vsynth_Software, gitignored): their .vpw
    // waves, which no project beside the ROM holds and the check can't make (RDAC, v610)
    const fs::path software = xtProjectsFolder(rom).parent_path().parent_path() / kSoftwareFolder;
    std::error_code e;
    for (fs::directory_iterator it(software, e), end; !e && it != end; it.increment(e))
        if (it->is_directory()) addFound(it->path() / "Wave", kXtWavesTaken, out);
    return out;
}
#endif
