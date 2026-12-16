// The LIBRARY page's project actions: New, Save, Save As, Clean, Import Wave, the unsaved mark and the patch played
// followed through a Save (PluginLibrary.h, v613)
#include "PluginLibrary.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFiles.h"
#include "XtProjectSave.h"
#include <algorithm>

using xtfile::fail;

namespace {
// A project of no files: what New opens
class NoFiles final : public XtProjectSource {
public:
    std::vector<XtProjectEntry> list(const std::string&) const override { return {}; }
    std::vector<uint8_t> read(const std::string&, const std::string&) const override { return {}; }
};

std::filesystem::path folderPath(const juce::File& folder) {
    return folder.getFullPathName().toStdString();
}

bool sameKept(const XtEditKept& a, const XtEditKept& b) {
    return a.folder == b.folder && a.name == b.name && a.bytes == b.bytes;   // the bytes as the states share them
}
} // namespace

LibraryProject libraryNew() {
    LibraryProject out;
    out.edit = XtProjectEdit::open(NoFiles(), &out.why);
    if (!out.edit) return out;
    out.opened = out.edit->state();
    libraryRefresh(out);
    return out;
}

juce::String libraryName(const LibraryProject& project) {
    return project.folder == juce::File() ? juce::String("New project") : project.folder.getFileName();
}

bool libraryEdited(const LibraryProject& project) {
    if (!project.edit) return false;
    const XtEditState& now = project.edit->state();
    for (const XtEditColumn& column : kXtEditColumns) {
        const auto& was = project.opened.*column.files;
        const auto& is = now.*column.files;
        if (!std::ranges::equal(was, is, xtEditSameFile)) return true;
    }
    return !std::ranges::equal(project.opened.kept, now.kept, sameKept);
}

bool librarySavable(const LibraryProject& project) {
    return project.edit && !project.readOnly && project.folder != juce::File();
}

bool librarySave(LibraryProject& project, std::string* why) {
    if (!project.edit) return fail(why, "no project");
    if (project.readOnly) return fail(why, "the factory project is read only: Save As... makes a project of it");
    if (project.folder == juce::File()) return fail(why, "a new project: Save As... names its folder");
    if (!xtProjectSave(*project.edit, folderPath(project.folder), why)) return false;
    project.opened = project.edit->state();
    return true;
}

bool librarySaveAs(LibraryProject& project, const juce::File& folder, std::string* why) {
    if (!project.edit) return fail(why, "no project");
    if (!xtProjectSaveAs(*project.edit, folderPath(folder), why)) return false;
    project.folder = folder;
    project.readOnly = false;
    project.opened = project.edit->state();
    return true;
}

bool libraryClean(LibraryProject& project, const XtCleanOptions& options, std::string* why) {
    if (!project.edit) return fail(why, "no project");
    if (!project.edit->clean(options, why)) return false;
    libraryRefresh(project);
    return true;
}

bool libraryImport(LibraryProject& project, const std::vector<juce::File>& files, int from, std::string* why) {
    if (!project.edit) return fail(why, "no project");
    std::vector<XtProjectEdit::Import> imports;
    for (const juce::File& file : files) {
        juce::MemoryBlock data;
        if (!file.loadFileAsData(data)) return fail(why, ("couldn't read " + file.getFileName().toStdString()).c_str());
        const auto* bytes = static_cast<const uint8_t*>(data.getData());
        imports.push_back({ std::vector<uint8_t>(bytes, bytes + data.getSize()), file.getFileName().toStdString() });
    }
    if (!project.edit->importMany(imports, from, why)) return false;
    libraryRefresh(project);
    return true;
}

juce::File libraryFollowed(const LibraryProject& project, const XtEditState& was, const juce::File& browsed) {
    const juce::File patches = project.folder.getChildFile("Patch");
    if (!project.edit || project.folder == juce::File() || browsed.getParentDirectory() != patches) return browsed;
    const std::string name = browsed.getFileName().toStdString();
    const auto number = xtSlotOfName(name);
    if (!number || *number < 1 || *number > static_cast<int>(was.patches.size())) return browsed;
    const auto& file = was.patches[static_cast<size_t>(*number - 1)];
    if (!file || xtEditFileName(*number, *file) != name) return browsed;
    const auto& now = project.edit->state().patches;
    const auto at = std::ranges::find_if(now, [&](const auto& f) { return f && f->id == file->id; });
    if (at == now.end()) return browsed;
    return patches.getChildFile(xtEditFileName(static_cast<int>(at - now.begin()) + 1, **at));
}

void libraryAfterSave(VSynthEmuProcessor& processor, const LibraryProject& project, const XtEditState& was) {
    const juce::Identifier key = modePatches(PluginMode::vsynth).browsedKey;
    const juce::File browsed(processor.apvts.state[key].toString());
    const juce::File followed = libraryFollowed(project, was, browsed);
    if (followed != browsed) processor.apvts.state.setProperty(key, followed.getFullPathName(), nullptr);
    ++processor.library().saves;
}
