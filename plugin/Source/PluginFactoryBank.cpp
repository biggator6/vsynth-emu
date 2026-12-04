// The XT's factory banks: see PluginFactoryBank.h (v659).
#include "PluginFactoryBank.h"
#include "PluginPresetWaves.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFiles.h"
#include <mutex>

namespace {
// The image's folder `from`, its files and its folders', into `to`
bool copyFolder(const XtDiskImage& disk, const std::string& from, const juce::File& to) {
    if (!to.createDirectory()) return false;
    for (const XtDiskImage::Entry& e : disk.list(from)) {
        const juce::File dest = to.getChildFile(juce::String::fromUTF8(e.name.c_str()));
        if (e.isDir) {
            if (!copyFolder(disk, from + "/" + e.name, dest)) return false;
            continue;
        }
        const std::vector<uint8_t> bytes = disk.read(e);
        if (!dest.replaceWithData(bytes.data(), bytes.size())) return false;
    }
    return true;
}

// A folder of the image's root by its name
bool holds(const XtDiskImage& disk, const std::string& folder) {
    for (const XtDiskImage::Entry& e : disk.list(""))
        if (e.isDir && e.name == folder) return true;
    return false;
}

std::mutex g_writing;   // one write at a time in the process; another process's is met by the move
} // namespace

bool writeFactoryBank(PluginMode mode, std::string* why) {
    const std::lock_guard<std::mutex> hold(g_writing);
    const juce::File bank = factoryProject(mode);
    if (bank.isDirectory()) return true;
    const std::string image = presetWavesImage(why);
    if (image.empty()) return false;
    const std::string folder = modePatches(mode).factoryProject;
    XtDiskImage disk;
    if (!disk.open(image) || !holds(disk, folder))
        return xtfile::fail(why, ("the disk image holds no " + folder).c_str());
    // Made whole beside it, then moved into place in one step, so a folder there is always whole.  A move onto a folder
    // there fails (moveFileTo deletes only an empty one), so a second process writing at once keeps the first's.
    const juce::File part = bank.getSiblingFile(bank.getFileName() + ".part").getNonexistentSibling();
    if (!copyFolder(disk, folder, part) || !part.moveFileTo(bank)) part.deleteRecursively();
    return bank.isDirectory()
           || xtfile::fail(why, ("the factory project couldn't be written in " + bank.getParentDirectory()
                                     .getFullPathName().toStdString()).c_str());
}

bool browsePatch(VSynthEmuProcessor& p, const juce::File& patch) {
    const bool loaded = p.mode() == PluginMode::vc2 ? p.loadVc2Patch(patch) : p.loadPatch(patch);
    if (loaded) p.apvts.state.setProperty(modePatches(p.mode()).browsedKey, patch.getFullPathName(), nullptr);
    return loaded;
}

bool playFactoryFirst(VSynthEmuProcessor& p) {
    const ModePatches& m = modePatches(p.mode());
    const juce::String loaded = p.mode() == PluginMode::vc2 ? p.vc2PatchName() : p.getPatchName();
    if (loaded.isNotEmpty() || p.apvts.state[m.browsedKey].toString().isNotEmpty()) return false;
    const ProjectPatches bank = projectAt(factoryProject(p.mode()), m.extension);
    return !bank.patches.isEmpty() && browsePatch(p, bank.patches.getFirst());
}
