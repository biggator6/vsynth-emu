// VSynthEmuShaperTest (v743; HARDWARE_FIRMWARE.md {#sound-shaper}): Sound Shaper on the processor, with rom.2 and a
// copy of the XT's update.  Said where the update isn't there; every control the templates name the plugin's own
// parameter for the XT's, by the patch it gives; their waves all the factory project's; one loaded as a patch is, kept
// in a session, and forgotten when another patch loads.  What the lists, setups and pads are is xt_shaper's.
#include "ShaperTest.h"
#include "TestMain.h"
#include "../Source/PluginAppFolder.h"
#include "../Source/PluginPatchInit.h"
#include "../Source/PluginPatchParts.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginShaperIds.h"
#include "../Source/PluginZonePanel.h"
#include "../Source/XtPatch.h"
#include "../Source/XtPatchIds.h"
#include <algorithm>
#include <set>

namespace {
constexpr int kArpHold = 0x42f, kArpMotif = 0x430;
constexpr size_t kGroups = 17, kTemplates = 84;   // [FW] what the 2.02 update's drive holds

std::string idText(const XtShaperControl& c) {
    return juce::String(c.name).trim().toStdString() + " (" + juce::String::toHexString(c.id).toStdString() + ")";
}

int patchIdOf(const XtShaperControl& c) {
    return c.id + (c.line.value_or(0) != 0 ? kXtCosm2Ids : 0);
}

// A control's parameter set to each end of its range: the XT's ID holds that end, so the units are the same
void isItsParameter(VSynthEmuProcessor& p, const XtShaperControl& c, TestChecks& check) {
    const auto name = shaperParameter(c.id, c.line);
    juce::RangedAudioParameter* param = name ? p.apvts.getParameter(*name) : nullptr;
    check(param != nullptr, idText(c) + " has no parameter of the plugin's");
    if (param == nullptr) return;
    const float was = param->getValue();
    for (const float end : { 0.0f, 1.0f }) {
        param->setValueNotifyingHost(end);
        const XtSynth::Controls now = p.currentControls();
        auto ids = xtPatchIds(now);
        ids.insert({ { kArpHold, now.arp.hold }, { kArpMotif, now.arp.motif } });   // the arpeggio's, not among them
        const auto held = ids.find(patchIdOf(c));
        const int want = juce::roundToInt(param->convertFrom0to1(end));
        check(held != ids.end() && held->second == want, idText(c) + " isn't " + name->toStdString() + "'s value");
    }
    param->setValueNotifyingHost(was);
}

// Every control every template names, each once
void everyControl(VSynthEmuProcessor& p, const ShaperLibrary& library, TestChecks& check) {
    std::set<const XtShaperControl*> named;
    for (const ShaperTemplate& t : everyTemplate(library)) {
        const auto setup = t.setup ? xtShaperSetup(library.update.read(*t.setup)) : std::nullopt;
        check(setup.has_value(), t.name.toStdString() + " has no setup");
        if (!setup) continue;
        for (const int row : setup->knobs) named.insert(&library.lists.knobs[(size_t)row]);
        for (const int row : setup->switches) named.insert(&library.lists.switches[(size_t)row]);
    }
    constexpr size_t kLeast = 140;
    check(named.size() >= kLeast, "the templates name " + std::to_string(named.size()) + " controls");
    for (const XtShaperControl* c : named)
        if (c->id != kXtShaperNoAssign && !shaperWaveOsc(c->id)) isItsParameter(p, *c, check);
}

// Each template's patch reads, and every wave each of its zones plays is in the factory project
void everyWave(const VSynthEmuProcessor& p, const ShaperLibrary& library, TestChecks& check) {
    int waves = 0;
    for (const ShaperTemplate& t : everyTemplate(library)) {
        const std::vector<uint8_t> bytes = library.update.read(t.patch);
        XtPatchFile patch;
        std::string why;
        const bool read = xtPatchRead(bytes.data(), bytes.size(), patch, &why);
        check(read, t.name.toStdString() + ": " + why);
        for (int each = 0; read && each < 2 * xtPatchZones(patch.store); ++each) {
            const int zone = each / 2, osc = each % 2;
            XtSynth::Controls c = xtPatchControls(patch.store, zone, p.currentControls());
            juce::StringArray notes;
            PatchOscWave wave;
            wave.find(PluginShaper::waveFolder(), xtPatchWaveNumber(patch.store, zone, osc), c, osc, notes);
            waves += wave.found ? 1 : 0;
            check(notes.isEmpty(), t.name.toStdString() + ": " + notes.joinIntoString(", ").toStdString());
        }
    }
    check(waves > 0, "no template plays a wave");
}

// One template loaded: the patch's own values on the parameters, its place and setup kept
void oneLoaded(VSynthEmuProcessor& p, const ShaperLibrary& library, TestChecks& check) {
    const ShaperPlace at = shaperPlaceOf(library, "Hard Lead", "OscSync Lead", check);
    std::string why;
    check(PluginShaper::load(p, at, &why), "a template should load: " + why);
    const ShaperTemplate& t = library.groups[(size_t)at.group].templates[(size_t)at.index];
    const std::vector<uint8_t> bytes = library.update.read(t.patch);
    XtPatchFile patch;
    if (!xtPatchRead(bytes.data(), bytes.size(), patch, &why)) return;
    check(p.getPatchName() == juce::String(patch.name), "the template's name should be the patch's");
    const auto want = xtPatchIds(xtPatchControls(patch.store, currentZoneOf(patch.store), p.currentControls()));
    const auto is = xtPatchIds(p.currentControls());
    const auto setup = PluginShaper::setup(p);
    check(setup.has_value() && PluginShaper::playing(p) == at, "the template playing should be known");
    if (!setup) return;
    for (const int row : setup->knobs) {
        const XtShaperControl& c = library.lists.knobs[(size_t)row];
        const bool assigned = c.id != kXtShaperNoAssign;
        check(!assigned || is.at(patchIdOf(c)) == want.at(patchIdOf(c)), idText(c) + " isn't as the template has it");
    }
    check(!PluginShaper::load(p, { (int)library.groups.size(), 0 }, &why), "a template past the last shouldn't load");
}

// The session keeps the template; another patch loaded forgets it
void keptAndForgotten(VSynthEmuProcessor& p, const juce::File& rom, TestChecks& check) {
    juce::MemoryBlock session;
    p.getStateInformation(session);
    VSynthEmuProcessor again(PluginMode::vsynth);
    if (!romWithoutEffects(again, rom)) return;
    check(!PluginShaper::setup(again), "a new instance plays no template");
    again.setStateInformation(session.getData(), (int)session.getSize());
    check(PluginShaper::playing(again) == PluginShaper::playing(p), "a session should keep its template");
    check(PluginShaper::setup(again).has_value(), "a session should keep its template's setup");
    std::string why;
    check(initPatch(again, &why), "PATCH Init should load: " + why);
    check(!PluginShaper::setup(again) && !PluginShaper::playing(again), "another patch should end the template");
}

int run(const juce::File& rom, const juce::File& work, const juce::StringArray& rest) {
    TestChecks check { "ShaperTest" };
    const juce::String kept = "extracted/VSYNTHXTv202/Update Files/" + juce::String(PluginShaper::kUpdateName);
    const juce::File update = rom.getParentDirectory().getSiblingFile(kept);
    if (!update.existsAsFile()) {
        std::fprintf(stderr, "ShaperTest: no %s\n", update.getFullPathName().toRawUTF8());
        return 1;
    }
    VSynthEmuProcessor p(PluginMode::vsynth);
    std::string why;
    if (!romWithoutEffects(p, rom)) return 1;
    check(!PluginShaper::library(&why) && juce::String(why).contains(PluginShaper::kUpdateName),
          "with no update its name should be said: " + why);
    check(!PluginShaper::choose(rom, &why), "rom.2 isn't the update");
    std::vector<uint8_t> bytes = fileBytesOf(update).value_or(std::vector<uint8_t>(1));
    bytes[bytes.size() / 2] ^= 1;
    const juce::File damaged = work.getChildFile("damaged.rom");
    check(damaged.replaceWithData(bytes.data(), bytes.size()), "a damaged copy should be written");
    check(!PluginShaper::choose(damaged, &why) && juce::String(why).contains("damaged"), "a damaged update: " + why);
    shaperPageWithout(p, check);
    check(update.copyFileTo(appDir().getChildFile(PluginShaper::kUpdateName)), "the update should copy");
    const auto library = PluginShaper::library(&why);
    check(library != nullptr, "the update in the plugin's folder should be found: " + why);
    if (!library) return check.summary();
    check(library->groups.size() == kGroups && everyTemplate(*library).size() == kTemplates, "17 groups, 84 templates");
    everyControl(p, *library, check);
    everyWave(p, *library, check);
    oneLoaded(p, *library, check);
    keptAndForgotten(p, rom, check);
    const juce::File here = juce::File::getCurrentWorkingDirectory();
    shaperPageChecks(p, check, rest.isEmpty() ? juce::File() : here.getChildFile(rest[0]));
    return check.summary();
}
} // namespace

std::vector<ShaperTemplate> everyTemplate(const ShaperLibrary& library) {
    std::vector<ShaperTemplate> all;
    for (const ShaperGroup& group : library.groups)
        all.insert(all.end(), group.templates.begin(), group.templates.end());
    return all;
}

ShaperPlace shaperPlaceOf(const ShaperLibrary& library, const juce::String& group, const juce::String& name,
                          TestChecks& check) {
    const auto in = std::ranges::find(library.groups, group, &ShaperGroup::name);
    if (in != library.groups.end())
        if (const auto at = std::ranges::find(in->templates, name, &ShaperTemplate::name); at != in->templates.end())
            return { (int)(in - library.groups.begin()), (int)(at - in->templates.begin()) };
    check(false, "no template " + (group + ", " + name).toStdString());
    return {};
}

int main(int argc, char** argv) { return testMain(argc, argv, "ShaperTest", TestRunWith(run)); }
