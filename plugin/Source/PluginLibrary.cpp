// A project as the LIBRARY page lists it (PluginLibrary.h; v611)
#include "PluginLibrary.h"
#include "PluginProject.h"
#include "XtFirmware.h"
#include <algorithm>

namespace {

size_t columnOf(XtEditKind kind) {
    return static_cast<size_t>(std::ranges::find(kXtEditColumns, kind, &XtEditColumn::kind) - kXtEditColumns.begin());
}

// A column's rows from the project as the model reads the edit model's files: each number's name, and whether it
// holds a file; a wave's link mark
void readRows(LibraryProject& out, const XtProject& read) {
    auto& patches = out.rows[columnOf(XtEditKind::patch)];
    auto& waves = out.rows[columnOf(XtEditKind::wave)];
    patches.resize(static_cast<size_t>(kXtProjectPatches));
    waves.resize(static_cast<size_t>(kXtProjectWaves));
    for (int number = 1; number <= kXtProjectPatches; ++number) {
        LibraryRow& row = patches[static_cast<size_t>(number - 1)];
        row.number = number;
        if (const XtProjectPatch* patch = xtProjectPatchAt(read, number)) row = { number, patch->name, true };
    }
    for (int number = 1; number <= kXtProjectWaves; ++number) {
        LibraryRow& row = waves[static_cast<size_t>(number - 1)];
        row.number = number;
        if (const XtProjectWave* wave = xtProjectWaveAt(read, number))
            row = { number, wave->record, true, false, wave->kind == XtWaveKind::link };
    }
}

// Each patch's waves (every zone's PCM OSCs' Wave Numbers, the model's references), and each wave's mark for them
void readPlayers(LibraryProject& out) {
    const auto& patches = out.edit->state().patches;
    out.wavesOf.assign(patches.size(), {});
    auto& waves = out.rows[columnOf(XtEditKind::wave)];
    for (size_t at = 0; at < patches.size(); ++at) {
        if (!patches[at]) continue;
        for (const XtWaveRef& ref : patches[at]->refs) {
            if (ref.wave < 1 || ref.wave > kXtProjectWaves) continue;
            out.wavesOf[at].insert(ref.wave);
            waves[static_cast<size_t>(ref.wave - 1)].played = true;
        }
    }
}

}

LibraryProject libraryOpen(const juce::File& folder) {
    LibraryProject out;
    out.folder = folder;
    out.readOnly = folder == factoryProject(PluginMode::vsynth);
    if (!xtFwOpened()) {
        out.why = "no ROM, and a project's patches are read by the firmware";
        return out;
    }
    if (!folder.getChildFile("Patch").isDirectory() && !folder.getChildFile("Wave").isDirectory()) {
        out.why = "no Patch or Wave folder, so not a V-Synth project";
        return out;
    }
    out.edit = XtProjectEdit::open(XtProjectFolder(folder.getFullPathName().toStdString()), &out.why);
    if (!out.edit) return out;
    const XtProject read = xtProjectRead(*out.edit);
    readRows(out, read);
    readPlayers(out);
    out.waveBytes = xtProjectWaveBytes(read);
    return out;
}

const std::vector<LibraryRow>& libraryRows(const LibraryProject& project, XtEditKind kind) {
    return project.rows[columnOf(kind)];
}

int libraryFilled(const LibraryProject& project, XtEditKind kind) {
    return static_cast<int>(std::ranges::count(libraryRows(project, kind), true, &LibraryRow::filled));
}

std::set<int> libraryPartners(const LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers) {
    std::set<int> lit;
    const auto ofPatch = [&](int number) -> const std::set<int>* {
        const auto at = static_cast<size_t>(number - 1);
        return number >= 1 && at < project.wavesOf.size() ? &project.wavesOf[at] : nullptr;
    };
    if (kind == XtEditKind::patch) {
        for (int number : numbers)
            if (const auto* waves = ofPatch(number)) lit.insert(waves->begin(), waves->end());
        return lit;
    }
    for (size_t at = 0; at < project.wavesOf.size(); ++at)
        for (int number : numbers)
            if (project.wavesOf[at].contains(number)) lit.insert(static_cast<int>(at) + 1);
    return lit;
}

std::optional<juce::File> libraryPatchFile(const LibraryProject& project, int number) {
    const XtEditFile* file = project.edit ? project.edit->at(XtEditKind::patch, number) : nullptr;
    if (file == nullptr) return std::nullopt;
    return project.folder.getChildFile("Patch").getChildFile(juce::String(xtEditFileName(number, *file)));
}
