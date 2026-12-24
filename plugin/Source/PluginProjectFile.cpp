// A project's own files beside its patches: see PluginProjectFile.h (v809).  Checked by VSynthEmuArpPluginTest
// (Vc2MicsTest.cpp, Vc2ChordsTest.cpp).
#include "PluginProjectFile.h"
#include "PluginPresetWaves.h"
#include "PluginProject.h"
#include "XtFiles.h"
#include <algorithm>

FileBytes factoryProjectFile(PluginMode mode, const char* name) {
    XtDiskImage disk;
    if (!disk.open(presetWavesImage())) return {};
    const std::vector<XtDiskImage::Entry> files = disk.list(modePatches(mode).factoryProject);
    const auto mine = std::ranges::find(files, std::string(name), &XtDiskImage::Entry::name);
    return mine != files.end() ? disk.read(*mine) : FileBytes();
}

FileBytes projectFileBytes(const juce::File& file) {
    juce::MemoryBlock bytes;
    if (!file.loadFileAsData(bytes)) return {};
    const auto* b = static_cast<const uint8_t*>(bytes.getData());
    return { b, b + bytes.getSize() };
}

bool putInProject(const juce::File& to, const FileBytes& factory, const std::function<bool(FileBytes&)>& put,
                  const char* what, std::string* why) {
    const FileBytes was = projectFileBytes(to);
    FileBytes file = was;
    if (!put(file)) {   // none there, or not one
        file = factory;
        if (!put(file)) return xtfile::fail(why, ("there's no file to write " + std::string(what) + " in").c_str());
    }
    if (file == was || to.replaceWithData(file.data(), file.size())) return true;
    const std::string where = to.getFullPathName().toStdString();
    return xtfile::fail(why, (std::string(what) + " couldn't be written in " + where).c_str());
}
