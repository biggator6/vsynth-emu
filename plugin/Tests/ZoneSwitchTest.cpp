// The processor's zone switch (v683): the zone the parameters show is the patch's Current Zone, ID 0x123, as on the XT.
// - the image's patches whose Current Zone isn't zone 1, counted and said: they open on it;
// On a kit of the image's (the first of more than two zones that opens on another zone than zone 1), its file and the
// waves its zones name copied from the disk image beside the ROM into this run's folder:
// - it opens on its Current Zone, and a switch is refused while its waves encode;
// - after a switch, notes on the zone left and the zone come to render as with none, and a switch under those notes too
//   (the parameters held until the synth has the move);
// - an edit on a zone kept through a switch away and back, a patch's save and load (every other zone's values the
//   patch's), and a session; a session from before v683 opens on zone 1;
// - the time a switch takes, said.
// Run by VSynthEmuArpPluginTest after XtSynth's panel (ZonePanelTest.cpp), or alone (`VSynthEmuArpPluginTest rom
// zoneswitch`).
#include "ZoneSwitchTest.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "TestNote.h"
#include "TestPatches.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchSave.h"
#include "../Source/PluginZonePanel.h"
#include "../Source/XtPatch.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <optional>
#include <thread>

namespace {

constexpr int kBlock = 480, kBlocks = 60, kSwitchAt = 30, kChannels = 2;   // 10 ms blocks at 48 kHz
constexpr int kWaitMs = 50, kWaitTries = 2400;                             // up to two minutes for the kit's waves
constexpr float kEdit = 50.0f, kEditApart = 10.0f;                         // the Time KF an edit sets, %
const juce::String kEditId = Params::oscId(0, Params::kOscTimeKF);         // OSC 1's Time KF: a zone's own

// Each patch whose Current Zone isn't zone 1, a line with the zone it opens on, and how many
void currentZones(const std::vector<ImagePatch>& patches) {
    int other = 0;
    for (const ImagePatch& patch : patches) {
        const int zone = currentZoneOf(patch.store);
        if (zone == 0) continue;
        ++other;
        std::printf("current zone: %s on zone %d of %d\n", patch.name.c_str(), zone + 1, xtPatchZones(patch.store));
    }
    std::printf("current zone: %d of %zu patches not on zone 1\n", other, patches.size());
}

// A patch's zone the panel isn't on that plays through a MOD type (not MIX), both OSCs on and a key reaching it: where
// a switch before any block needs the panel's MOD block formed by the move
struct ModZone {
    const ImagePatch* patch;
    int zone;
};
std::optional<ModZone> modZoneOf(const std::vector<ImagePatch>& patches) {
    constexpr int kModMix = 0;   // the MOD's Type MIX, the sum, as off is (XtToneMod.h)
    for (const ImagePatch& m : patches)
        for (int z = 0; z < xtPatchZones(m.store); ++z) {
            const XtSynth::Controls c = xtPatchControls(m.store, z, XtSynth::Controls {});
            const XtZoneKeys keys = xtZoneKeys(c.zoneUpper, z);
            const bool mod = c.on && c.osc2.on && c.mod.on && c.mod.type != kModMix;
            if (z != currentZoneOf(m.store) && mod && keys.lo <= keys.hi) return ModZone { &m, z };
        }
    return std::nullopt;
}

// The kit's file in `folder`/Patch, and each wave its zones name in `folder`/Wave, from the disk image beside the ROM
juce::File kitOnDisk(const juce::File& rom, const ImagePatch& kit, const juce::File& folder) {
    XtDiskImage disk;
    disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString());
    juce::StringArray wanted;   // each wave's file name begins with its number, three digits, and a space
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2; ++k)
            if (const int number = xtPatchWaveNumber(kit.store, z, k); number > 0)
                wanted.addIfNotAlreadyThere(juce::String(number).paddedLeft('0', 3) + " ");
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Wave")) {
        const juce::String name(e.name);
        const bool named = std::ranges::any_of(wanted, [&name](const juce::String& w) { return name.startsWith(w); });
        if (!e.isDir && named) writeTestFile(folder.getChildFile("Wave/" + name), disk.read(e));
    }
    const juce::File file = folder.getChildFile("Patch/kit.p00");
    writeTestFile(file, kit.file);
    return file;
}

// A processor with the ROM and `file` loaded, its waves encoded; none, and why said, if it won't load or encode in time
std::unique_ptr<VSynthEmuProcessor> loaded(const juce::File& rom, const juce::File& file) {
    auto p = std::make_unique<VSynthEmuProcessor>();
    p->setRomFile(rom);
    if (!p->loadPatch(file)) {
        std::fprintf(stderr, "zone switch: %s won't load: %s\n", file.getFileName().toRawUTF8(),
                     p->getStatusText().toRawUTF8());
        return nullptr;
    }
    for (int i = 0; i < kWaitTries && PluginZonePanel::busy(*p); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs));
    if (!PluginZonePanel::busy(*p)) return p;
    std::fprintf(stderr, "zone switch: still encoding: zones ready %d, status \"%s\"\n", (int)p->zonesReady(),
                 p->getStatusText().toRawUTF8());
    return nullptr;
}

float paramOf(const VSynthEmuProcessor& p, const juce::String& id) {
    return p.apvts.getRawParameterValue(id)->load();
}

// A key zone `zone` plays, by the splits on the parameters; -1 for a zone no key reaches
int keyOf(const VSynthEmuProcessor& p, int zone) {
    const XtZoneKeys keys = xtZoneKeys(p.currentControls().zoneUpper, zone);
    return keys.lo <= keys.hi ? keys.lo : -1;
}

// The zone-section values of every zone but `a` and `b` the same in both stores
bool othersKept(const std::vector<uint8_t>& was, const std::vector<uint8_t>& is, int a, int b) {
    for (int z = 0; z < kXtZones; ++z)
        for (const XtPatchSectionDef& s : xtPatchSections())
            for (int id = s.first; id <= s.last && s.zoneStride > 0 && z != a && z != b && id < kXtDescIds; ++id)
                for (int cosm = 0; cosm < (xtPatchIsCosm(id) ? 2 : 1); ++cosm)
                    if (xtPatchValue(was, id, z, cosm) != xtPatchValue(is, id, z, cosm)) return false;
    return true;
}

// How far two renders are apart: the largest difference in dBFS and the first frame that differs, for a failure's line
std::string apart(const std::vector<float>& x, const std::vector<float>& y) {
    float most = 0.0f;
    size_t first = x.size();
    for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) {
        const float d = std::abs(x[i] - y[i]);
        if (d > 0.0f && first == x.size()) first = i;
        most = std::max(most, d);
    }
    const float db = most > 0.0f ? 20.0f * std::log10(most) : -999.0f;
    return " (apart by " + std::to_string(db) + " dBFS, from sample " + std::to_string(first) + ")";
}

// Notes on zones `a` (the kit's own) and `b` rendered with no switch, after one to `b`, and with one under them
void renders(TestChecks& check, const juce::File& rom, const juce::File& file, int a, int b) {
    auto still = loaded(rom, file), before = loaded(rom, file), under = loaded(rom, file);
    check(still && before && under, "the kit should load and encode");
    if (!still || !before || !under) return;
    const std::vector<int> keys { keyOf(*still, a), keyOf(*still, b) };
    check(keys[0] >= 0 && keys[1] >= 0, "a key on each zone");
    double ms = 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    check(PluginZonePanel::select(*before, b), "a switch once the waves are in");
    ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("zone switch: zone %d to zone %d in %.1f ms\n", a + 1, b + 1, ms);
    check(before->panelZone() == b, "the panel on the zone switched to");
    const std::vector<float> none = playKeys(*still, keys, kBlock, kBlocks, kChannels);
    check(std::ranges::any_of(none, [](float s) { return s != 0.0f; }), "the notes sound");
    const std::vector<float> after = playKeys(*before, keys, kBlock, kBlocks, kChannels);
    check(after == none, "after a switch: the render with none" + apart(after, none));
    const auto switchAt = [&under, b](int block) {
        if (block == kSwitchAt) PluginZonePanel::select(*under, b);
    };
    const std::vector<float> held = playKeys(*under, keys, kBlock, kBlocks, kChannels, switchAt);
    check(held == none, "a switch under the held notes: the render with none" + apart(held, none));
}

// An edit on zone `b`, kept through a switch away and back, a patch's save and load, and a session
void editKept(TestChecks& check, const juce::File& rom, const juce::File& file, const ImagePatch& kit, int a, int b) {
    auto p = loaded(rom, file);
    if (!p || !PluginZonePanel::select(*p, b)) return check(false, "the kit on zone b");
    const float edit = paramOf(*p, kEditId) == kEdit ? kEdit + kEditApart : kEdit;
    setParam(*p, kEditId, edit);
    check(PluginZonePanel::select(*p, a) && PluginZonePanel::select(*p, b) && paramOf(*p, kEditId) == edit,
          "an edit kept through a switch away and back");
    check(PluginZonePanel::select(*p, a), "back on the kit's own zone to save");
    std::vector<uint8_t> bytes;
    std::string why;
    check(patchFileOf(*p, "zones", bytes, &why), "the patch should save: " + why);
    const juce::File saved = file.getSiblingFile("saved.p00");
    writeTestFile(saved, bytes);
    XtPatchFile read;
    check(xtPatchRead(bytes.data(), bytes.size(), read), "the saved patch should read");
    check(currentZoneOf(read.store) == a, "the saved patch's Current Zone the panel's");
    check(othersKept(kit.store, read.store, a, b), "every other zone's values the patch's");
    auto q = loaded(rom, saved);
    check(q && q->panelZone() == a, "the saved patch opens on the zone it was saved on");
    check(q && PluginZonePanel::select(*q, b) && paramOf(*q, kEditId) == edit, "the edit in the saved patch");
    juce::MemoryBlock state;
    p->getStateInformation(state);
    VSynthEmuProcessor r;
    r.setRomFile(rom);
    r.setStateInformation(state.getData(), (int)state.getSize());
    check(r.panelZone() == a, "a session's panel on its zone");
    for (int i = 0; i < kWaitTries && PluginZonePanel::busy(r); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs));
    check(PluginZonePanel::select(r, b) && paramOf(r, kEditId) == edit, "the edit in a session");
    const juce::MemoryBlock old = sessionBefore(state, "\x01", "panelZone");   // no parameter's ID starts so
    VSynthEmuProcessor s;
    s.setRomFile(rom);
    s.setStateInformation(old.getData(), (int)old.getSize());
    check(s.panelZone() == 0, "a session from before v683 on zone 1");
}

} // namespace

int zoneSwitchTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "zone switch" };
    VSynthEmuProcessor p;
    check(p.setRomFile(rom), "the image should load");
    const std::vector<ImagePatch> patches = imagePatches(rom);
    check(!patches.empty(), "the image's patches should read");
    currentZones(patches);
    const auto kit = std::ranges::find_if(patches, [](const ImagePatch& m) {
        return xtPatchZones(m.store) > 2 && currentZoneOf(m.store) != 0;
    });
    if (kit == patches.end()) {
        check(false, "a kit of the image's that opens on another zone than zone 1");
        return check.summary();
    }
    const juce::File file = kitOnDisk(rom, *kit, work.getChildFile("ZoneSwitch"));
    const int a = currentZoneOf(kit->store), b = 0;   // the kit's own zone, and zone 1
    check(p.loadPatch(file) && p.panelZone() == a, kit->name + " should open on its Current Zone");
    juce::String why;
    check(!PluginZonePanel::select(p, b, &why) && why.isNotEmpty(), "a switch refused while the waves encode");
    renders(check, rom, file, a, b);
    editKept(check, rom, file, *kit, a, b);
    const std::optional<ModZone> mod = modZoneOf(patches);
    check(mod.has_value(), "a patch with a zone off the panel that plays through a MOD type");
    if (mod) {
        const juce::File modFile = kitOnDisk(rom, *mod->patch, work.getChildFile("ZoneSwitchMod"));
        std::printf("zone switch: %s's zone %d through its MOD\n", mod->patch->name.c_str(), mod->zone + 1);
        renders(check, rom, modFile, currentZoneOf(mod->patch->store), mod->zone);
    }
    return check.summary();
}
