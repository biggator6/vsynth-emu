// A project saved: see PluginProjectSave.h (v603).
#include "PluginProjectSave.h"
#include "PluginPatchFiles.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "PluginProjectWaves.h"
#include "PluginWaveEdit.h"
#include "PluginZonePanel.h"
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

// What plays zone `zone`'s OSC `osc`: the panel's the processor's own, its loops in the frames its view shows
// (PluginWaveEdits::save's), every other zone's the zone panel's kept wave
std::optional<PluginPlayedWave> playedAt(VSynthEmuProcessor& p, int zone, int osc) {
    if (zone != p.panelZone()) return PluginZonePanel::played(p, zone, osc);
    const auto view = p.waveView(osc);
    return PluginWaveEdits::played(p, osc, view ? view->frames : 0);
}

// Each PCM OSC's wave its slot: the panel's, the processor's own; each other zone's the panel left with a wave of its
// own (v685, PluginZonePanel::keptWave), its OSCs as the store holds them, which the switch kept current.  A zone the
// panel never left keeps the store's.  A wave in the project's own folder at its own slot, one from outside as
// takeWave takes it (v703).  The slots each Wave Number takes; none (and why) if a wave won't be taken
std::optional<ZoneWaveSlots> wavesIn(VSynthEmuProcessor& p, const juce::File& ownWaves, ProjectWaveTaking& t,
                                     std::string* why) {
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
            std::optional<int>& slot = slots[(size_t)zone][(size_t)osc];
            if (ownWaves != juce::File() && wave.isAChildOf(ownWaves)) {
                slot = slotOfFile(wave);
                continue;
            }
            const auto played = playedAt(p, zone, osc);
            if (!played || !takeWave(p, *played, t, slot, why)) {
                if (!played) fail(why, "a wave from outside is still encoding");
                return std::nullopt;
            }
        }
    }
    return slots;
}
} // namespace

bool startProject(const juce::File& own, const juce::File& ownPatches, const juce::File& dest, PluginMode mode,
                  ProjectSaved& report, std::string* why) {
    report = {};
    if (dest.exists()) return fail(why, "the project's folder is there already");
    if (!dest.createDirectory()) return fail(why, "the project's folder can't be made");
    if (own == juce::File()) return true;
    const juce::String kind = juce::String("*.") + modePatches(mode).extension;
    const auto system = copyFiles(own, dest, "*.s00");
    const auto patchCount = copyFiles(ownPatches, dest.getChildFile(kPatchFolder), kind);
    const auto waveCount = copyFiles(own.getChildFile(kWaveFolder), dest.getChildFile(kWaveFolder), "*");
    if (!system || !patchCount || !waveCount) return fail(why, "the project's files won't copy");
    report.patches = *patchCount;
    report.waves = *waveCount;
    return true;
}

bool saveProject(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& report,
                 std::string* why) {
    const bool fromProject = patch.existsAsFile();
    const juce::File own = fromProject ? projectOf(patch, "p00").project : juce::File();
    const juce::File patches = dest.getChildFile(kPatchFolder), waves = dest.getChildFile(kWaveFolder);
    const juce::String name = p.getPatchName();
    if (!startProject(own, patch.getParentDirectory(), dest, PluginMode::vsynth, report, why)) return false;
    ProjectWaveTaking taking { waves, report, 0, {} };
    const auto slots = wavesIn(p, fromProject ? own.getChildFile(kWaveFolder) : juce::File(), taking, why);
    if (!slots) return false;
    report.patch = patches.getChildFile(fromProject ? patch.getFileName() : "001 " + name + ".p00");
    std::vector<uint8_t> bytes;
    if (!patches.createDirectory() || !patchFileOf(p, name, *slots, bytes, why)) return false;
    if (!report.patch.replaceWithData(bytes.data(), bytes.size())) return fail(why, "the patch can't be written");
    if (!fromProject) report.patches = 1;
    writeTakenWaves(p, std::move(taking.writes));
    return true;
}

bool savePatchInProject(VSynthEmuProcessor& p, const juce::String& name, const juce::File& file, std::string* why) {
    const juce::File patches = file.getParentDirectory();
    if (patches.getFileName() != kPatchFolder) return savePatch(p, name, file, why);
    const juce::File waves = patches.getSiblingFile(kWaveFolder);
    ProjectSaved report;
    ProjectWaveTaking taking { waves, report, 0, {} };
    const auto slots = wavesIn(p, waves, taking, why);
    std::vector<uint8_t> bytes;
    if (!slots || !patchFileOf(p, name, *slots, bytes, why)) return false;
    if (!file.replaceWithData(bytes.data(), bytes.size())) return fail(why, "the patch can't be written");
    writeTakenWaves(p, std::move(taking.writes));
    return true;
}
