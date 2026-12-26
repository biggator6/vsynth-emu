// A project's patches, to browse: see PluginProject.h (v601).
#include "PluginProject.h"
#include "PluginAppFolder.h"
#include "XtProject.h"
#include <algorithm>
#include <array>

namespace {
const juce::String kPatchFolder = "Patch";

// In PluginMode's order.  [FW] The factory projects' folders as the disk image holds them, and as rom.4's boot names its
// own ("A:\Internal.vc2\", HARDWARE_FIRMWARE.md {#vc2-waves-loaded})
constexpr std::array<ModePatches, 2> kModePatches { {
    { "p00", "patchFile", "Internal.prj" },
    { "p02", "vc2PatchFile", "Internal.vc2" },
} };

// A folder's patches of `extension`, by file name (hidden ones, as a Mac leaves "._" files on the XT's drive, passed over)
juce::Array<juce::File> patchesIn(const juce::File& folder, const juce::String& extension) {
    juce::Array<juce::File> out;
    if (folder.isDirectory())
        folder.findChildFiles(out, juce::File::findFiles | juce::File::ignoreHiddenFiles, false, "*." + extension);
    out.sort();
    return out;
}
} // namespace

const ModePatches& modePatches(PluginMode mode) { return kModePatches[static_cast<size_t>(mode)]; }

juce::File factoryProject(PluginMode mode) { return appDir().getChildFile(modePatches(mode).factoryProject); }

ProjectPatches projectOf(const juce::File& patch, const juce::String& extension) {
    const juce::File folder = patch.getParentDirectory();
    const bool inProject = folder.getFileName().equalsIgnoreCase(kPatchFolder);
    ProjectPatches p { inProject ? folder.getParentDirectory() : folder, patchesIn(folder, extension), std::nullopt };
    if (const int i = p.patches.indexOf(patch); i >= 0) p.at = i;
    return p;
}

ProjectPatches projectAt(const juce::File& folder, const juce::String& extension) {
    const juce::File inside = folder.getChildFile(kPatchFolder);
    return { folder, patchesIn(inside.isDirectory() ? inside : folder, extension), std::nullopt };
}

ProjectPatches browsedProject(PluginMode mode, const juce::String& patch) {
    const char* const extension = modePatches(mode).extension;
    if (patch.isEmpty()) return projectAt(factoryProject(mode), extension);
    return projectOf(juce::File(patch), extension);
}

juce::String projectName(const ProjectPatches& p) { return p.project.getFileName(); }

std::optional<int> slotOfFile(const juce::File& file) { return xtSlotOfName(file.getFileName().toStdString()); }

juce::File nextSlotFile(const juce::File& folder, const juce::String& name, const juce::String& extension) {
    juce::Array<juce::File> files;   // any file holds its slot: a wave's .wav, .vpw or link alike (v603)
    if (folder.isDirectory())
        folder.findChildFiles(files, juce::File::findFiles | juce::File::ignoreHiddenFiles, false);
    int last = 0;
    for (const juce::File& f : files) last = std::max(last, slotOfFile(f).value_or(0));
    const std::string file = xtSlotFileName(last + 1, name.toStdString(), "." + extension.toStdString());
    return folder.getChildFile(juce::String::fromUTF8(file.c_str()));
}

juce::String patchNameOfFile(const juce::File& file) {
    return juce::String::fromUTF8(xtNameOfFile(file.getFileName().toStdString()).c_str());
}

std::optional<std::vector<uint8_t>> fileBytesOf(const juce::File& file) {
    juce::MemoryBlock bytes;
    if (!file.loadFileAsData(bytes)) return std::nullopt;
    const auto* data = static_cast<const uint8_t*>(bytes.getData());
    return std::vector<uint8_t>(data, data + bytes.getSize());
}
