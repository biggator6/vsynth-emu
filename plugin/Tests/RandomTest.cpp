// Randomize (v740; research/RANDOM_MORPH_PLAN.md {#rm-random}) through the processor, on the factory project and
// TestKits.h's:
// - each part by itself, the Types kept: it moves, its Type and switch don't, and nothing outside it does, the waves, the
//   name, the panel's zone and the system's own among them; what plays is that patch as a load of it plays;
// - the Types changing, at 100: the part is one factory patch's, whole; an OSC never one that would be silent;
// - the same seed draws the same patch, another seed another;
// - Back is exact, through every part at once and as many presses as it keeps, from another zone too, and what was
//   edited elsewhere since stays;
// - a part that is off is left and said, and a press that changes nothing isn't kept;
// - in a Rhythm Kit, the selected key's zone in its own patch, and the kit's one set of effects;
// - a load and a session end what there is to go back to.
// Run by VSynthEmuArpPluginTest after Compare's, or alone (`VSynthEmuArpPluginTest rom random`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchParts.h"
#include "../Source/PluginProjectSave.h"
#include "../Source/XtFwPatchFile.h"

namespace {
using Bytes = std::vector<uint8_t>;
constexpr int kPcmType = 1, kExtInType = 2;

bool partOn(const Bytes& store, int zone, XtBlendPart part) {
    return std::ranges::any_of(xtBlendUnits(part), [&](XtBlendUnit u) { return xtBlendOn({ store, zone }, u); });
}

struct RandomRig {
    TestChecks& check;
    juce::File rom;
    ProjectPatches factory, kits;
    std::vector<Bytes> bank;

    Processor playing(const juce::File& patch) const {
        Processor p = newProcessor(rom);
        check(p->loadPatch(patch) && encodesDone(*p), "a patch should load");
        PluginZonePanel::settled(*p);
        check(encodesDone(*p), "and its waves");
        return p;
    }
    Processor factoryPlaying(int place) const { return playing(factory.patches[place]); }
    Bytes store(const VSynthEmuProcessor& p, int slot = 0) const {
        Bytes now;
        std::string why;
        check(PluginPatchParts::now(p, slot, now, &why), "what plays as a save writes it: " + why);
        return now;
    }
    void press(VSynthEmuProcessor& p, const std::string& what) const {
        juce::StringArray left;
        std::string why;
        const bool done = p.random().run(left, &why);
        check(done && left.isEmpty(), what + ": " + why + left.joinIntoString(", ").toStdString());
    }
    // The first patch from `place` on whose part is on
    int withPart(XtBlendPart part, int place) const {
        const int count = static_cast<int>(bank.size());
        for (int i = 0; i < count; ++i) {
            const int at = (place + i) % count;
            const Bytes& store = bank[static_cast<size_t>(at)];
            if (partOn(store, currentZoneOf(store), part)) return at;
        }
        return 0;
    }
};

void askFor(VSynthEmuProcessor& p, std::initializer_list<XtBlendPart> parts, int amount, bool types) {
    p.random().ask = {};
    for (const XtBlendPart part : parts) p.random().ask.parts[static_cast<size_t>(part)] = true;
    p.random().ask.amount = amount;
    p.random().ask.types = types;
}

void askForAll(VSynthEmuProcessor& p, int amount, bool types) {
    askFor(p, {}, amount, types);
    p.random().ask.parts.fill(true);
}

// `store` with the part as `from` has it
Bytes partFrom(Bytes store, const Bytes& from, int zone, XtBlendPart part) {
    for (const XtBlendUnit u : xtBlendUnits(part)) xtBlendCopy(store, zone, { from, zone }, u);
    return store;
}

// The names shown: each OSC's wave's and the patch's
std::array<juce::String, 3> namesOf(const VSynthEmuProcessor& p) {
    return { p.getLoadedFileName(0), p.getLoadedFileName(1), p.getPatchName() };
}

// `store` as a patch of the factory project's own, loaded, against what plays
void asLoaded(const RandomRig& t, const VSynthEmuProcessor& p, const Bytes& store, const std::string& name) {
    Bytes bytes;
    t.check(xtFwPatchFile(store, bytes), "the drawn patch's file");
    const juce::File file = t.factory.project.getChildFile("Patch/999 Drawn.p00");
    writeTestFile(file, bytes);
    const Processor fresh = t.playing(file);
    t.check(t.store(*fresh) == store, name + ": loaded, the patch drawn");
    t.check(fresh->currentControls() == p.currentControls(), name + ": and every value shown");
    file.deleteFile();
}

void eachPart(const RandomRig& t, int turn) {
    constexpr int kApart = 97, kHalf = 50;
    for (size_t i = 0; i < kXtBlendParts; ++i) {
        const auto part = static_cast<XtBlendPart>(i);
        const std::string name = randomPartName(part);
        const int place = (turn * static_cast<int>(kXtBlendParts) + static_cast<int>(i)) * kApart;
        const Processor p = t.factoryPlaying(t.withPart(part, place));
        const Bytes was = t.store(*p);
        const int zone = p->panelZone();
        const XtSynth::Controls before = p->currentControls();
        const auto named = namesOf(*p);
        askFor(*p, { part }, kHalf, false);
        p->random().seed(static_cast<unsigned>(i) + 1);
        t.press(*p, name);
        const Bytes now = t.store(*p);
        t.check(now != was, name + " should move");
        t.check(partFrom(now, was, zone, part) == was, name + ": nothing else should: " + idsMoved(was, now));
        for (const XtBlendUnit u : xtBlendUnits(part)) {
            const XtBlendPlace a { was, zone }, b { now, zone };
            t.check(xtBlendType(a, u) == xtBlendType(b, u) && xtBlendOn(a, u) == xtBlendOn(b, u),
                    name + ": its Type and switch");
        }
        t.check(namesOf(*p) == named && p->panelZone() == zone, name + ": the waves, the name and the zone");
        asLoaded(t, *p, now, name);
        t.check(p->random().back() && t.store(*p) == was, name + ": Back");
        t.check(p->currentControls() == before && p->random().backs() == 0, name + ": every value shown again");
    }
}

// Whether the units of zone `zone` of `store` are those of one zone of one factory patch
bool fromOnePatch(const RandomRig& t, const Bytes& store, int zone, const std::vector<XtBlendUnit>& units) {
    for (const Bytes& each : t.bank)
        for (int z = 0; z < xtPatchZones(each); ++z)
            if (std::ranges::all_of(units, [&](XtBlendUnit u) { return xtBlendSame({ store, zone }, { each, z }, u); }))
                return true;
    return false;
}

// At 100 with the Types: one patch's part, whole
void wholeParts(const RandomRig& t) {
    constexpr int kWhole = 100, kPresses = 12;
    const Processor p = t.factoryPlaying(3);
    int turned = 0;
    for (size_t i = 0; i < kXtBlendParts; ++i) {
        const auto part = static_cast<XtBlendPart>(i);
        const std::string name = std::string(randomPartName(part)) + " whole";
        askFor(*p, { part }, kWhole, true);
        const auto units = xtBlendUnits(part);
        for (int k = 0; k < (part <= XtBlendPart::osc2 ? kPresses : 1); ++k) {
            const Bytes was = t.store(*p);
            const int zone = p->panelZone();
            t.press(*p, name);
            const Bytes now = t.store(*p);
            t.check(fromOnePatch(t, now, zone, units), name + ": some factory patch's part");
            t.check(partFrom(now, was, zone, part) == was, name + ": and only it");
            if (part > XtBlendPart::osc2) continue;
            const int type = xtBlendType({ now, zone }, units.front());
            const bool wave = p->getLoadedFileName(static_cast<int>(part)).isNotEmpty();
            const bool sounds = type != kExtInType && (type != kPcmType || wave);
            t.check(sounds && partOn(now, zone, part), name + ": sounds");
            turned += type != xtBlendType({ was, zone }, units.front());
        }
    }
    t.check(turned > 0, "an OSC should have changed its Type in all those presses");
}

void backExact(const RandomRig& t) {
    constexpr int kSome = 30, kExtra = 4;
    const Processor p = t.factoryPlaying(t.withPart(XtBlendPart::cosm1, 1));
    askForAll(*p, kSome, true);
    p->random().seed(7);
    std::vector<Bytes> each { t.store(*p) };
    const int presses = static_cast<int>(PluginRandom::kMostBack) + kExtra;
    for (int i = 0; i < presses; ++i) {
        t.press(*p, "every part");
        each.push_back(t.store(*p));
    }
    t.check(p->random().backs() == PluginRandom::kMostBack, "it keeps twenty");
    for (int i = presses - 1; i >= kExtra; --i)
        t.check(p->random().back() && t.store(*p) == each[static_cast<size_t>(i)],
                "Back to press " + std::to_string(i));
    std::string why;
    t.check(!p->random().back(&why) && !why.empty(), "and then there is nothing to go back to");
}

// The TVA's press gone back from another zone, an OSC edited since
void backElsewhere(const RandomRig& t) {
    constexpr int kSome = 30;
    constexpr float kEdit = 5.0f;
    const Processor p = t.factoryPlaying(1);
    const int zone = p->panelZone();
    askFor(*p, { XtBlendPart::tva }, kSome, false);
    const Bytes was = t.store(*p);
    t.press(*p, "the TVA");
    setParam(*p, Params::oscId(0, Params::kOscCoarse), kEdit);
    const Bytes edited = t.store(*p);
    t.check(PluginZonePanel::select(*p, (zone + 1) % kXtZones), "another zone");
    t.check(p->random().back() && p->panelZone() == zone, "Back goes to the zone pressed on");
    const Bytes now = t.store(*p), expected = partFrom(edited, was, zone, XtBlendPart::tva);
    t.check(now == expected, "and an edit elsewhere since stays: " + idsMoved(expected, now));
}

void sameDraw(const RandomRig& t) {
    constexpr int kPatch = 20, kSome = 60;
    std::vector<Bytes> drawn;
    for (const unsigned seed : { 5u, 5u, 6u }) {
        const Processor p = t.factoryPlaying(kPatch);
        askForAll(*p, kSome, true);
        p->random().seed(seed);
        t.press(*p, "a seed's draw");
        drawn.push_back(t.store(*p));
    }
    t.check(drawn[0] == drawn[1], "the same seed should draw the same patch");
    t.check(drawn[0] != drawn[2], "and another another");
}

void leftAlone(const RandomRig& t) {
    constexpr int kSome = 40;
    const Processor p = t.factoryPlaying(t.withPart(XtBlendPart::cosm1, 0));
    setParam(*p, Params::cosmId(1, "Switch"), 0.0f);
    const Bytes was = t.store(*p);
    juce::StringArray left;
    std::string why;
    askFor(*p, { XtBlendPart::cosm2 }, kSome, false);
    t.check(!p->random().run(left, &why) && !why.empty() && p->random().backs() == 0,
            "a COSM off isn't drawn for");
    t.check(left == juce::StringArray { "COSM 2" } && t.store(*p) == was, "it is said, and stays");
    left.clear();
    askFor(*p, { XtBlendPart::cosm1, XtBlendPart::cosm2 }, kSome, false);
    t.check(p->random().run(left, &why) && left == juce::StringArray { "COSM 2" }, "the one on is: " + why);
    askFor(*p, { XtBlendPart::cosm1 }, 0, false);
    t.check(!p->random().run(left, &why), "an Amount of 0 is no press");
    askFor(*p, {}, kSome, false);
    t.check(!p->random().run(left, &why) && p->random().backs() == 1, "nor is one of no part");
    juce::MemoryBlock session;
    p->getStateInformation(session);
    p->setStateInformation(session.getData(), static_cast<int>(session.getSize()));
    t.check(p->random().backs() == 0, "a session ends what there is to go back to");
}

void inKit(const RandomRig& t) {
    constexpr int kSlot = 2, kSome = 50;
    Kit k { t.check, t.rom, t.kits.project.getParentDirectory(), t.kits, {} };
    for (size_t s = 0; s < k.stores.size(); ++s)
        k.stores[s] = xtPatchStoreOf(*fileBytesOf(patchNumbered(t.kits, kitPatchNumber(kKit, (int)s))));
    const Processor p = k.loaded();
    const int key = waveKeyOf(k, kSlot);
    k.to(*p, kKitFirstKey);   // whose patch opens there from then on
    k.to(*p, key);
    const int zone = p->panelZone();
    std::array<Bytes, kKitPatches> was;
    for (int s = 0; s < kKitPatches; ++s) was[(size_t)s] = t.store(*p, s);
    askFor(*p, { XtBlendPart::tva, XtBlendPart::lfos, XtBlendPart::effects }, kSome, true);
    p->random().seed(3);
    t.press(*p, "a key and the kit's effects");
    t.check(PluginKitKeys::current(*p) == key, "the key selected stays");
    for (int s = 0; s < kKitPatches; ++s) {
        const std::string name = "the kit's patch " + std::to_string(s + 1);
        const Bytes now = t.store(*p, s);
        t.check((now != was[(size_t)s]) == (s == 0 || s == kSlot), name + " moves, or stays");
        Bytes back = now;
        if (s == 0) back = partFrom(back, was[0], 0, XtBlendPart::effects);
        for (const XtBlendPart part : { XtBlendPart::tva, XtBlendPart::lfos })
            if (s == kSlot) back = partFrom(back, was[kSlot], zone, part);
        t.check(back == was[(size_t)s], name + ": its own part alone");
    }
    k.to(*p, kKitFirstKey);
    t.check(p->random().back() && p->panelNumber() == kSlot * kXtZones + zone, "Back, on the key's zone again");
    for (int s = 0; s < kKitPatches; ++s)
        t.check(t.store(*p, s) == was[(size_t)s], "patch " + std::to_string(s + 1) + " of the kit as it was: "
                + idsMoved(was[(size_t)s], t.store(*p, s)));
    t.press(*p, "again");
    t.check(p->loadPatch(t.factory.patches[0]) && p->random().backs() == 0,
            "a load ends what there is to go back to");
}
} // namespace

int randomTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "random" };
    const Processor romIn = newProcessor(rom);
    std::string why;
    check(writeFactoryBank(PluginMode::vsynth, &why), "the factory project: " + why);
    const juce::File kits = writeKitProject(rom, work.getChildFile("RandomKits.prj"));
    RandomRig t { check, rom, projectAt(factoryProject(PluginMode::vsynth), "p00"), projectAt(kits, "p00"), {} };
    for (const juce::File& f : t.factory.patches) t.bank.push_back(xtPatchStoreOf(*fileBytesOf(f)));
    check(!t.bank.empty(), "its patches");
    eachPart(t, 0);
    eachPart(t, 1);
    wholeParts(t);
    backExact(t);
    backElsewhere(t);
    sameDraw(t);
    leftAlone(t);
    inKit(t);
    return check.summary();
}
