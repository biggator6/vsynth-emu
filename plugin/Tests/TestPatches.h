#pragma once
// The disk image's patches beside the ROM, a file written for a test to load, and a session as one saved before some
// parameters came: VSynthEmuArpPluginTest's (the arpeggio's, the MSM's and the zones') and VSynthEmuRestoreTest's, made one
// when the zones' checks came (v195).
#include "TestChecks.h"
#include "../Source/PluginProcessor.h"
#include "../Source/XtFiles.h"
#include "../Source/XtPatch.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>
#include <string>
#include <vector>

// A patch of the image's: its name, its store and its file's own bytes
struct ImagePatch {
    std::string name;
    std::vector<uint8_t> store, file;
};

// Every patch in the image's Internal.prj, in its order; none without the image beside the ROM
inline std::vector<ImagePatch> imagePatches(const juce::File& rom) {
    std::vector<ImagePatch> out;
    XtDiskImage disk;
    if (!disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString())) return out;
    for (const auto& e : disk.list("Internal.prj/Patch")) {
        XtPatchFile patch;
        const std::vector<uint8_t> bytes = disk.read(e);
        if (xtPatchRead(bytes.data(), bytes.size(), patch)) out.push_back({ patch.name, patch.store, bytes });
    }
    return out;
}

// A VC-2 patch of the image's: its file's name and bytes (v452; here from Vc2PatchPluginTest.cpp, v455)
struct DiskPatch {
    std::string name;
    std::vector<uint8_t> bytes;
};

// The disk image's Internal.vc2/Patch, beside the ROM, in its order; none without the image
inline std::vector<DiskPatch> diskVc2Patches(const juce::File& rom) {
    XtDiskImage disk;
    std::vector<DiskPatch> out;
    if (!disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString())) return out;
    for (const XtDiskImage::Entry& e : disk.list("Internal.vc2/Patch"))
        if (!e.isDir) out.push_back({ e.name, disk.read(e) });
    return out;
}

// The first-bank IDs two stores read otherwise, zone 1 and both COSMs, as "ID was→is", the first few (v602, from
// ProjectSaveTest.cpp when the project's save, v603, needed it too)
inline std::string idsMoved(const std::vector<uint8_t>& was, const std::vector<uint8_t>& is) {
    constexpr int kShown = 8;
    std::string out;
    int shown = 0;
    for (const XtPatchSectionDef& s : xtPatchSections())
        for (int id = s.first; id <= s.last && id < kXtDescIds && shown < kShown; ++id)
            for (int cosm = 0; cosm < (xtPatchIsCosm(id) ? 2 : 1); ++cosm) {
                const int a = xtPatchValue(was, id, 0, cosm), b = xtPatchValue(is, id, 0, cosm);
                if (a == b || shown >= kShown) continue;
                ++shown;
                out += juce::String::toHexString(id).toStdString() + (cosm ? "/2 " : " ") + std::to_string(a) + "→"
                       + std::to_string(b) + " ";
            }
    return out;
}

// Every file under `a` is under `b` at the same place, byte for byte, and no more: empty if so, else the first that
// isn't (v603, from ProjectSaveAsTest.cpp when the VC-2's project save, v803, needed it too)
inline juce::String filesApart(const juce::File& a, const juce::File& b) {
    juce::Array<juce::File> files, others;
    a.findChildFiles(files, juce::File::findFiles | juce::File::ignoreHiddenFiles, true);
    b.findChildFiles(others, juce::File::findFiles | juce::File::ignoreHiddenFiles, true);
    if (files.size() != others.size() || files.isEmpty())
        return juce::String(files.size()) + " files against " + juce::String(others.size());
    const auto differs = std::ranges::find_if(files, [&a, &b](const juce::File& f) {
        return !f.hasIdenticalContentTo(b.getChildFile(f.getRelativePathFrom(a)));
    });
    return differs == files.end() ? juce::String() : differs->getRelativePathFrom(a);
}

// `bytes` as `file`, its folder made
inline void writeTestFile(const juce::File& file, const std::vector<uint8_t>& bytes) {
    file.getParentDirectory().createDirectory();
    file.replaceWithData(bytes.data(), bytes.size());
}

// The image's first kit of more than two zones that opens on another zone than zone 1 (its Current Zone, v683); none
// if the image has none.  The zone switch's checks' and the editor's (v684)
inline const ImagePatch* kitOffZone1(const std::vector<ImagePatch>& patches) {
    const auto kit = std::ranges::find_if(patches, [](const ImagePatch& m) {
        return xtPatchZones(m.store) > 2 && currentZoneOf(m.store) != 0;
    });
    return kit == patches.end() ? nullptr : &*kit;
}

// Until no wave encodes on `p` (PluginZonePanel::busy: a patch's zones', an OSC's), up to two minutes; whether it got
// there.  The zone switch's checks' and the editor's (v683 to v685, one place for it)
inline bool encodesDone(const VSynthEmuProcessor& p) {
    constexpr int kWaitMs = 50, kWaitTries = 2400;
    for (int i = 0; i < kWaitTries && PluginZonePanel::busy(p); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs));
    return !PluginZonePanel::busy(p);
}

// `patch`'s file in `folder`/Patch, and each wave its zones name in `folder`/Wave, from the disk image beside the ROM:
// a project of the image's patch in a run's own folder (v683, v684)
inline juce::File patchOnDisk(const juce::File& rom, const ImagePatch& patch, const juce::File& folder) {
    XtDiskImage disk;
    disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString());
    juce::StringArray wanted;   // each wave's file name begins with its number, three digits, and a space
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2; ++k)
            if (const int number = xtPatchWaveNumber(patch.store, z, k); number > 0)
                wanted.addIfNotAlreadyThere(juce::String(number).paddedLeft('0', 3) + " ");
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Wave")) {
        const juce::String name(e.name);
        const bool named = std::ranges::any_of(wanted, [&name](const juce::String& w) { return name.startsWith(w); });
        if (!e.isDir && named) writeTestFile(folder.getChildFile("Wave/" + name), disk.read(e));
    }
    const juce::File file = folder.getChildFile("Patch/kit.p00");
    writeTestFile(file, patch.file);
    return file;
}

// A processor with the ROM, `patch` loaded into it from `file` (written there first), its load checked
inline std::unique_ptr<VSynthEmuProcessor> loadedWith(TestChecks& check, const juce::File& rom, const ImagePatch& patch,
                                                      const juce::File& file) {
    writeTestFile(file, patch.file);
    auto p = std::make_unique<VSynthEmuProcessor>();
    p->setRomFile(rom);
    check(p->loadPatch(file), patch.name + " should load");
    return p;
}

// A session's state as one saved before some parameters came: those whose ID starts with `prefix` taken out, and the
// state's `property` too where one is named (the arpeggio's pattern before v190, a patch's store before v195)
inline juce::MemoryBlock sessionBefore(const juce::MemoryBlock& state, const juce::String& prefix,
                                       const char* property) {
    std::unique_ptr<juce::XmlElement> old(VSynthEmuProcessor::getXmlFromBinary(state.getData(), (int)state.getSize()));
    juce::MemoryBlock out;
    if (!old) return out;
    if (property != nullptr) old->removeAttribute(property);
    for (auto* e = old->getFirstChildElement(); e != nullptr;) {
        auto* next = e->getNextElement();
        if (e->getStringAttribute("id").startsWith(prefix)) old->removeChildElement(e, true);
        e = next;
    }
    VSynthEmuProcessor::copyXmlToBinary(*old, out);
    return out;
}
