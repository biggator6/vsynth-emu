// A project saved: see PluginProjectSave.h (v603).
#include "PluginProjectSave.h"
#include "PluginKitTools.h"
#include "PluginPatchFiles.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "PluginProjectWaves.h"
#include "PluginWaveEdit.h"
#include "PluginZonePanel.h"
#include "XtPatch.h"
#include "XtProject.h"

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
    if (zone != p.panelNumber()) return PluginZonePanel::played(p, zone, osc);
    const auto view = p.waveView(osc);
    return PluginWaveEdits::played(p, osc, view ? view->frames : 0);
}

// Each PCM OSC's wave its slot: the panel's, the processor's own; each other zone's the panel left with a wave of its
// own (v685, PluginZonePanel::keptWave), its OSCs as the store holds them, which the switch kept current.  A zone the
// panel never left keeps the store's.  A wave in the project's own folder at its own slot, one from outside as
// takeWave takes it (v703).  The slots each Wave Number takes; none (and why) if a wave won't be taken.  `part`: which
// of a kit's patches (v735), 0 for a patch alone
std::optional<ZoneWaveSlots> wavesIn(VSynthEmuProcessor& p, int part, const juce::File& ownWaves,
                                     ProjectWaveTaking& t, std::string* why) {
    ZoneWaveSlots slots;
    const int panel = p.panelNumber();   // v733: in a kit past the first patch's sixteen, on another patch
    const XtSynth::Controls c = p.currentControls();
    const std::vector<uint8_t> store = playingStore(p, part);
    for (int zone = 0; zone < kXtZones; ++zone) {
        const int number = part * kXtZones + zone;
        const bool own = number == panel;
        if (!own && store.empty()) continue;   // no patch: no other zone has a wave
        const XtSynth::Controls zc = own ? c : xtPatchControls(store, zone, c);
        for (int osc = 0; osc < 2; ++osc) {
            const XtSynth::OscControls& o = osc ? zc.osc2 : zc;
            const juce::File wave = own ? oscWaveFile(p, osc) : PluginZonePanel::keptWave(p, number, osc);
            if (o.oscType != kPcm || !wave.existsAsFile()) continue;
            std::optional<int>& slot = slots[(size_t)zone][(size_t)osc];
            if (ownWaves != juce::File() && wave.isAChildOf(ownWaves)) {
                slot = slotOfFile(wave);
                continue;
            }
            const auto played = playedAt(p, number, osc);
            if (!played || !takeWave(p, *played, t, slot, why)) {
                if (!played) fail(why, "a wave from outside is still encoding");
                return std::nullopt;
            }
        }
    }
    return slots;
}

// What plays as its files' bytes, a patch alone one and a kit its five, their waves taken into `t` where it is given
// (else none copied, each Wave Number its store's); none (and why) as wavesIn's or patchFileOf's
using PatchFiles = std::vector<std::vector<uint8_t>>;
std::optional<PatchFiles> filesOf(VSynthEmuProcessor& p, const juce::File& ownWaves, ProjectWaveTaking* t,
                                  std::string* why) {
    PatchFiles files(PluginKits::playing(p) != 0 ? (size_t)kKitPatches : 1);
    for (size_t part = 0; part < files.size(); ++part) {
        const auto slots = t ? wavesIn(p, (int)part, ownWaves, *t, why) : ZoneWaveSlots {};
        if (!slots) return std::nullopt;
        const PatchToSave what { (int)part, p.getPatchName(), *slots };
        if (!patchFileOf(p, what, files[part], why)) return std::nullopt;
    }
    return files;
}

std::string nameIn(const std::vector<uint8_t>& file) {
    XtPatchFile patch;
    return xtPatchRead(file.data(), file.size(), patch) ? patch.name : std::string();
}

// `bytes` as the project's patch `number`: over its file, which takes the patch's name if it held another's, or a new
// one; the file, or none if it won't be written
juce::File writeNumbered(const juce::File& patches, int number, const std::vector<uint8_t>& bytes) {
    const std::string name = nameIn(bytes);
    const juce::File there = patchNumbered(projectAt(patches, "p00"), number);
    const auto held = there == juce::File() ? std::nullopt : fileBytesOf(there);
    const juce::String file = juce::File::createLegalFileName(juce::String(xtSavedFileName(number, name, "p00")));
    const juce::File named = held && nameIn(*held) == name ? there : patches.getChildFile(file);
    const juce::File to = held ? there : named;
    if (!to.replaceWithData(bytes.data(), bytes.size())) return {};
    return to == named || to.moveFileTo(named) ? named : juce::File();
}

// Kit `kit`'s five of `files` into `patches`; its first patch's file, or none (and why) at the first not written
juce::File writeKit(const juce::File& patches, int kit, const PatchFiles& files, std::string* why) {
    juce::File first;
    for (int slot = 0; slot < (int)files.size(); ++slot) {
        const int number = kitPatchNumber(kit, slot);
        const juce::File file = writeNumbered(patches, number, files[(size_t)slot]);
        if (file == juce::File()) {
            fail(why, ("patch " + std::to_string(number) + " can't be written").c_str());
            return {};
        }
        if (slot == 0) first = file;
    }
    return first;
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
    const int kit = PluginKits::playing(p);
    // v735: a kit whose first number has no patch is its project's all the same
    const bool fromProject = patch.existsAsFile() || (kit != 0 && patch.getParentDirectory().isDirectory());
    const juce::File own = fromProject ? projectOf(patch, "p00").project : juce::File();
    const juce::File patches = dest.getChildFile(kPatchFolder), waves = dest.getChildFile(kWaveFolder);
    const juce::String name = p.getPatchName();
    if (!startProject(own, patch.getParentDirectory(), dest, PluginMode::vsynth, report, why)) return false;
    ProjectWaveTaking taking { waves, report, 0, {} };
    const auto files = filesOf(p, fromProject ? own.getChildFile(kWaveFolder) : juce::File(), &taking, why);
    if (!files || !patches.createDirectory()) return false;
    if (kit != 0) {
        report.patch = writeKit(patches, kit, *files, why);
        if (report.patch == juce::File()) return false;
        report.patches = patches.getNumberOfChildFiles(juce::File::findFiles, "*.p00");
    } else {
        const std::vector<uint8_t>& bytes = files->front();
        report.patch = patches.getChildFile(fromProject ? patch.getFileName() : "001 " + name + ".p00");
        if (!report.patch.replaceWithData(bytes.data(), bytes.size())) return fail(why, "the patch can't be written");
        if (!fromProject) report.patches = 1;
    }
    writeTakenWaves(p, std::move(taking.writes));
    return true;
}

bool savePatchInProject(VSynthEmuProcessor& p, const juce::String& name, const juce::File& file, std::string* why) {
    const juce::File patches = file.getParentDirectory();
    if (patches.getFileName() != kPatchFolder) return savePatch(p, name, file, why);
    const juce::File waves = patches.getSiblingFile(kWaveFolder);
    ProjectSaved report;
    ProjectWaveTaking taking { waves, report, 0, {} };
    const auto slots = wavesIn(p, 0, waves, taking, why);
    std::vector<uint8_t> bytes;
    if (!slots || !patchFileOf(p, name, *slots, bytes, why)) return false;
    if (!file.replaceWithData(bytes.data(), bytes.size())) return fail(why, "the patch can't be written");
    writeTakenWaves(p, std::move(taking.writes));
    return true;
}

bool saveKit(VSynthEmuProcessor& p, const juce::File& patches, int kit, std::string* why) {
    PluginKit playing = kitFromState(p.apvts.state);
    if (playing.number == 0) return fail(why, "no Rhythm Kit is playing");
    if (kit < 1 || kit > kKits || !patches.isDirectory()) return fail(why, "the project has no such kit");
    const juce::File waves = patches.getSiblingFile(kWaveFolder);
    ProjectSaved report;
    ProjectWaveTaking taking { waves, report, 0, {} };
    const bool inProject = patches.getFileName() == kPatchFolder;   // else as savePatch: no wave copied
    const auto files = filesOf(p, waves, inProject ? &taking : nullptr, why);
    const juce::File first = files ? writeKit(patches, kit, *files, why) : juce::File();
    if (first == juce::File()) return false;
    writeTakenWaves(p, std::move(taking.writes));
    PluginKitTools::nowHere(p);
    playing.number = kit;
    kitToState(p.apvts.state, playing);
    p.apvts.state.setProperty(modePatches(PluginMode::vsynth).browsedKey, first.getFullPathName(), nullptr);
    return true;
}
