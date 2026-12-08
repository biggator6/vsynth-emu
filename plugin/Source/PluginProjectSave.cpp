// A project saved: see PluginProjectSave.h (v603).
#include "PluginProjectSave.h"
#include "PluginPatchFiles.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtPatch.h"

using xtfile::fail;

namespace {
constexpr int kPcm = 1;   // [FW] OSC Type 1, PCM: an OSC that plays a wave
const juce::String kPatchFolder = "Patch", kWaveFolder = "Wave";

// `from`'s files of `pattern` (hidden ones passed over) into `to` as they are; how many, or none if one won't copy
std::optional<int> copyFiles(const juce::File& from, const juce::File& to, const juce::String& pattern) {
    juce::Array<juce::File> files;
    if (from.isDirectory())
        from.findChildFiles(files, juce::File::findFiles | juce::File::ignoreHiddenFiles, false, pattern);
    if (!to.createDirectory()) return std::nullopt;
    for (const juce::File& f : files)
        if (!f.copyFileTo(to.getChildFile(f.getFileName()))) return std::nullopt;
    return files.size();
}

// The slot `waves` holds `wave` at already, as a file of its name past the slot and its bytes; none if it holds none
std::optional<int> slotHeld(const juce::File& waves, const juce::File& wave) {
    juce::Array<juce::File> files;
    if (waves.isDirectory())
        waves.findChildFiles(files, juce::File::findFiles | juce::File::ignoreHiddenFiles, false,
                             "* " + patchNameOfFile(wave) + wave.getFileExtension());
    for (const juce::File& f : files)
        if (slotOfFile(f) && f.hasIdenticalContentTo(wave)) return slotOfFile(f);
    return std::nullopt;
}

// The slot `wave` takes: a wave in the project's own folder at its own slot; one from outside at the slot the folder
// holds it at already, or copied in at the next free slot (v677).  False (and why) if it won't copy
bool slotIn(const juce::File& wave, const juce::File& ownWaves, const juce::File& waves, ProjectSaved& report,
            std::optional<int>& slot, std::string* why) {
    if (ownWaves != juce::File() && wave.isAChildOf(ownWaves)) {
        slot = slotOfFile(wave);
        return true;
    }
    if (const auto held = slotHeld(waves, wave)) {
        slot = held;
        return true;
    }
    const juce::File to = nextSlotFile(waves, patchNameOfFile(wave), wave.getFileExtension().substring(1));
    if (!waves.createDirectory() || !wave.copyFileTo(to)) return fail(why, "a wave won't copy into the project");
    ++report.waves;
    slot = slotOfFile(to);
    if (!isVSynthWave(wave)) report.toImport.add(to.getFileName());
    return true;
}

// Each PCM OSC's wave its slot: the panel's, the processor's own; each other zone's the panel left with a wave of its
// own (v685, PluginZonePanel::keptWave), its OSCs as the store holds them, which the switch kept current.  A zone the
// panel never left keeps the store's.  The slots each Wave Number takes; none (and why) if a wave won't copy
std::optional<ZoneWaveSlots> wavesIn(const VSynthEmuProcessor& p, const juce::File& ownWaves, const juce::File& waves,
                                     ProjectSaved& report, std::string* why) {
    ZoneWaveSlots slots;
    const int panel = p.panelZone();
    const XtSynth::Controls c = p.currentControls();
    const std::vector<uint8_t> store = p.keptStore();
    for (int zone = 0; zone < kXtZones; ++zone) {
        const bool own = zone == panel;
        if (!own && store.empty()) continue;   // no patch: no other zone has a wave
        const XtSynth::Controls zc = own ? c : xtPatchControls(store, zone, c);
        for (int osc = 0; osc < 2; ++osc) {
            const XtSynth::OscControls& o = osc ? zc.osc2 : zc;
            const juce::File wave = own ? oscWaveFile(p, osc) : PluginZonePanel::keptWave(p, zone, osc);
            if (o.oscType != kPcm || !wave.existsAsFile()) continue;
            if (!slotIn(wave, ownWaves, waves, report, slots[(size_t)zone][(size_t)osc], why)) return std::nullopt;
        }
    }
    return slots;
}
} // namespace

bool saveProject(const VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& report,
                 std::string* why) {
    report = {};
    if (dest.exists()) return fail(why, "the project's folder is there already");
    if (!dest.createDirectory()) return fail(why, "the project's folder can't be made");
    const bool fromProject = patch.existsAsFile();
    const juce::File own = fromProject ? projectOf(patch, "p00").project : juce::File();
    const juce::File patches = dest.getChildFile(kPatchFolder), waves = dest.getChildFile(kWaveFolder);
    const juce::String name = p.getPatchName();
    if (fromProject) {
        const auto system = copyFiles(own, dest, "*.s00");
        const auto patchCount = copyFiles(patch.getParentDirectory(), patches, "*.p00");
        const auto waveCount = copyFiles(own.getChildFile(kWaveFolder), waves, "*");
        if (!system || !patchCount || !waveCount) return fail(why, "the project's files won't copy");
        report.patches = *patchCount;
        report.waves = *waveCount;
    }
    const auto slots = wavesIn(p, fromProject ? own.getChildFile(kWaveFolder) : juce::File(), waves, report, why);
    if (!slots) return false;
    report.patch = patches.getChildFile(fromProject ? patch.getFileName() : "001 " + name + ".p00");
    std::vector<uint8_t> bytes;
    if (!patches.createDirectory() || !patchFileOf(p, name, *slots, bytes, why)) return false;
    if (!report.patch.replaceWithData(bytes.data(), bytes.size())) return fail(why, "the patch can't be written");
    if (!fromProject) report.patches = 1;
    return true;
}

bool savePatchInProject(const VSynthEmuProcessor& p, const juce::String& name, const juce::File& file,
                        std::string* why) {
    const juce::File patches = file.getParentDirectory();
    if (patches.getFileName() != kPatchFolder) return savePatch(p, name, file, why);
    const juce::File waves = patches.getSiblingFile(kWaveFolder);
    ProjectSaved report;
    const auto slots = wavesIn(p, waves, waves, report, why);
    std::vector<uint8_t> bytes;
    if (!slots || !patchFileOf(p, name, *slots, bytes, why)) return false;
    return file.replaceWithData(bytes.data(), bytes.size()) || fail(why, "the patch can't be written");
}
