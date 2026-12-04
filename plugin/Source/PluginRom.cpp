// The firmware images the processor plays from: found, opened and kept (moved from PluginProcessor.cpp as it stood,
// v198, with the VC-2's rom.4 beside the V-Synth's rom.2).  The images themselves, once a process, are XtSynthRom.cpp's.
#include "PluginProcessor.h"
#include "PluginAppFolder.h"
#include "PluginFactoryBank.h"
#include "PluginVc2Params.h"
#include "Vc2WavesInUse.h"

#include <cstdlib>

// ─── The firmware images ──────────────────────────────────────────────────────

// As research/ghidra_scripts/unpack_firmware.py writes them, both in the one folder
static const char* const kRomName = "V-SynthXT.rom.2.bin";
static const char* const kVc2RomName = "V-SynthXT.rom.4.bin";
static const char* const kRomKey  = "romPath";
static const char* const kVc2RomKey = "vc2RomPath";
// The update's disk image, where the unpacker leaves it beside rom.4 (v504), and the setting a choice of it by hand
// would keep, which nothing offers yet
static const char* const kDiskImageName = "V-SynthXTDiskImage.bin.0.bin";
static const char* const kDiskImageKey = "vc2DiskImagePath";

// Where a new instance looks for an image, after what it names first: beside the plugin, never in its bundle, where an
// added file breaks the signature; the plugin's own folder; the image last chosen by hand, which is how an AU and a
// VST3, each in a folder of its own, share one.
static void addPlaces(juce::StringArray& cand, const char* name, const char* key) {
    cand.add(juce::File::getSpecialLocation(juce::File::currentApplicationFile).getSiblingFile(name).getFullPathName());
    cand.add(appDir().getChildFile(name).getFullPathName());
    cand.add(appSettings()->getValue(key));
}

// Where a new instance looks for rom.2, first to last: VSE_XT_ROM, then the places
static juce::StringArray romPlaces() {
    juce::StringArray cand;
    if (const char* p = std::getenv("VSE_XT_ROM")) cand.add(juce::String::fromUTF8(p));
    addPlaces(cand, kRomName, kRomKey);
    return cand;
}

// The first of `cand` that is a file `take` takes
template <class Take>
static bool firstTaken(const juce::StringArray& cand, Take take) {
    for (const auto& c : cand)
        if (c.isNotEmpty() && juce::File(c).existsAsFile() && take(juce::File(c))) return true;
    return false;
}

static bool takeVc2(const juce::File& f) { return xtSynthSetVc2Rom(f.getFullPathName().toStdString()); }

// A new instance's search for rom.2.  rom.4 was sought at every start, with rom.2 or without it (vc2FindRomEarly, as
// the parameters are made, then openRom's), so both images were in before any switch of modes (the user's decision,
// 2026-11-14); from v499, with a mode a build, in the VC-2's alone: the V-Synth seeks rom.2 and nothing else
void VSynthEmuProcessor::findRom() {
    if (firstTaken(romPlaces(), [this](const juce::File& f) { return openRom(f); })) return;
    setStatus("No ROM: choose V-SynthXT.rom.2.bin, or put it next to the plugin");
}

// The disk image the VC-2's waves load from (v504), once rom.4 is in and none is taken: beside each copy of rom.4 the
// process was given, where the unpacker leaves both, then each of rom.2's, then the places.  v654: beside rom.4's first
// copy alone until then, so a start that took the app folder's, with no disk image there, never found the one beside a
// copy of either image chosen later.  Taken, rom.4's own load of the waves runs on it on a thread of its own
// (Vc2WavesInUse.h), so the start isn't held up.  Quiet: a file there that isn't a disk image with the VC-2's files is
// passed over, and the VC-2 has no waves.
static void seekWaves() {
    if (!xtSynthVc2RomReady() || vc2WavesTaken()) return;
    const std::string rom4 = xtSynthVc2RomPath();
    juce::StringArray cand;
    for (const std::string& image : xtImagePathsOnce(xtSynthVc2RomPaths(), xtSynthRomPaths()))
        cand.addIfNotAlreadyThere(juce::File(juce::String::fromUTF8(image.c_str())).getSiblingFile(kDiskImageName)
                                      .getFullPathName());
    addPlaces(cand, kDiskImageName, kDiskImageKey);
    firstTaken(cand, [&rom4](const juce::File& f) { return vc2TakeWaves(f.getFullPathName().toStdString(), rom4); });
}

// rom.4 beside each rom.2 named, where the unpacker leaves both, then rom.4's own places, unless it's in; then the
// disk image its waves load from.  Quiet: a file there that isn't the VC-2's image is passed over, and the V-Synth
// plays as it did without one.
static void seekVc2(const juce::StringArray& roms) {
    if (!xtSynthVc2RomReady()) {
        juce::StringArray cand;
        for (const auto& r : roms)
            if (r.isNotEmpty()) cand.add(juce::File(r).getSiblingFile(kVc2RomName).getFullPathName());
        addPlaces(cand, kVc2RomName, kVc2RomKey);
        firstTaken(cand, takeVc2);
    }
    seekWaves();
}

// Before the parameters are made (createParameterLayout, v451), so the VC-2's are rom.4's: beside each place rom.2 is
// sought, as findRom and findVc2Rom would come to it
void vc2FindRomEarly() { seekVc2(romPlaces()); }

bool VSynthEmuProcessor::openRom(const juce::File& file) {
    if (std::string why; !file.existsAsFile() || !xtSynthSetRom(file.getFullPathName().toStdString(), &why)) {
        setStatus("Not a usable rom.2 image: " + file.getFileName() + (why.empty() ? "" : ": ") + juce::String(why));
        return false;
    }
    apvts.state.setProperty(kRomKey, file.getFullPathName(), nullptr);
    { const std::lock_guard<std::mutex> lock(fxLock_); romFile_ = file.getFullPathName(); }
    setStatus("ROM ready");
    writeFactoryBank(mode_);   // v659: the mode's factory project, once (PluginFactoryBank.h); quiet, as the waves are
    if (mode_ == PluginMode::vc2) {   // v499: the VC-2's rom.4 and disk image beside it, the V-Synth's waves none
        findVc2Rom(file);
        return true;
    }
    reencode(0);
    reencode(1);
    return true;
}

bool VSynthEmuProcessor::setRomFile(const juce::File& file) {
    if (!openRom(file)) return false;
    keepSetting(kRomKey, file.getFullPathName());
    return true;
}

// rom.4: beside the rom.2 just opened first, if there is one, where the unpacker leaves both, then the places
void VSynthEmuProcessor::findVc2Rom(const juce::File& rom) {
    seekVc2(rom != juce::File() ? juce::StringArray(rom.getFullPathName()) : juce::StringArray());
}

bool VSynthEmuProcessor::setVc2RomFile(const juce::File& file) {
    if (std::string why; !file.existsAsFile() || !xtSynthSetVc2Rom(file.getFullPathName().toStdString(), &why)) {
        setStatus("Not a usable rom.4 image: " + file.getFileName() + (why.empty() ? "" : ": ") + juce::String(why));
        return false;
    }
    keepSetting(kVc2RomKey, file.getFullPathName());
    seekWaves();
    return true;
}
