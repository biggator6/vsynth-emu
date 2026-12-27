#pragma once
// A project with Rhythm Kits, from the disk image beside the ROM (v732): KitPluginTest's and the editor's patch box's.
// Its 001 and 490, kit R01 whole and R02 without its 500; no R03 or R04; and the waves the kits' patches name.
#include "TestPatches.h"
#include "../Source/PluginKit.h"
#include <set>

inline constexpr int kKitMissing = 500;   // R02's third, left out of the project
inline constexpr int kKitBelow = 490;     // under the first kit's, as a whole bank has them (v734)

inline bool isKitTestPatch(int number) {
    const bool ofKits = number >= kitPatchNumber(1, 0) && number < kitPatchNumber(3, 0);
    return number == 1 || number == kKitBelow || (ofKits && number != kKitMissing);
}

// Written into `project`: each patch above under its own file name, each wave its zones name
inline juce::File writeKitProject(const juce::File& rom, const juce::File& project) {
    XtDiskImage disk;
    disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString());
    const auto fileOf = [&project](const char* folder, const XtDiskImage::Entry& e) {
        return project.getChildFile(folder).getChildFile(juce::String::fromUTF8(e.name.c_str()));
    };
    std::set<int> waves;
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Patch")) {
        const juce::File file = fileOf("Patch", e);
        if (e.isDir || !isKitTestPatch(slotOfFile(file).value_or(0))) continue;
        const std::vector<uint8_t> bytes = disk.read(e);
        writeTestFile(file, bytes);
        XtPatchFile patch;
        if (!xtPatchRead(bytes.data(), bytes.size(), patch)) continue;
        for (int z = 0; z < 2 * kXtZones; ++z) waves.insert(xtPatchWaveNumber(patch.store, z / 2, z % 2));
    }
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Wave")) {
        const juce::File file = fileOf("Wave", e);
        if (!e.isDir && waves.contains(slotOfFile(file).value_or(0))) writeTestFile(file, disk.read(e));
    }
    return project;
}
