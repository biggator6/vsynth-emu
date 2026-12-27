// Compare (v739; HARDWARE_FIRMWARE.md {#compare}): the saved patch heard over the one being edited, on TestKits.h's
// project, the patch browsed 494 and the one being edited another patch whole, with edits of its own:
// - on, the sound is a load's of the file, bit for bit, the system's own values as they were set, the effects' too;
// - off, it is the edit's, as one never compared;
// - all the while no parameter moves and the session is the same bytes;
// - an encode and zones that end meanwhile are the edit's, unheard until Compare is off;
// - in a Rhythm Kit, the saved kit;
// - every edit and load ends it, and with nothing saved it says why it can't.
// Run by VSynthEmuArpPluginTest after the categories', or alone (`VSynthEmuArpPluginTest rom compare`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchCopy.h"

namespace {
using Heard = PluginCompare::State;
constexpr int kSaved = 494, kEdited = 490, kOneZone = 1;   // the first two of many zones
constexpr float kLevel = 71.0f, kShift = 3.0f;
const std::vector<int> kKeys { 48, 61, 64, 68, 72, 84 };   // zones of the saved patch's, 1 to 16

struct HostSide : juce::AudioProcessorListener {
    int moves = 0;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override { ++moves; }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override { ++moves; }
};

// The timer's turns, as a host's message loop would give them, until the saved patch is heard or Compare is off
bool comesOn(VSynthEmuProcessor& p) {
    constexpr int kWaitMs = 20, kTries = 6000;
    for (int i = 0; i < kTries && p.compare().state() == Heard::loading; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(kWaitMs));
        p.compare().tick();
    }
    return p.compare().state() == Heard::on;
}

juce::MemoryBlock bytesOf(VSynthEmuProcessor& p) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return state;
}

struct Rig {
    TestChecks& check;
    juce::File rom, work;
    ProjectPatches from;

    juce::File saved() const { return patchNumbered(from, kSaved); }
    // The saved patch by a load, its system's Pitch Shift set as the edit's is
    Processor loaded() const {
        Processor p = newProcessor(rom);
        setParam(*p, Params::kPitchShift, kShift);
        check(browsePatch(*p, saved()) && encodesDone(*p), "the saved patch should load");
        return p;
    }
    // Another patch whole over the one browsed, and edits; `done` its waves encoded
    Processor edited(bool done = true, int number = kEdited) const {
        Processor p = loaded();
        check(p->loadPatch(patchNumbered(from, number)), "the edit should load");
        setParam(*p, Params::kTvaLevel, kLevel);
        PluginZonePanel::settled(*p);   // what a load leaves for the message loop, done
        if (done) check(encodesDone(*p), "the edit's waves");
        return p;
    }
    void on(VSynthEmuProcessor& p, const std::string& what) const {
        std::string why;
        const bool began = p.compare().start(&why);
        check(began && comesOn(p), what + ": Compare should come on: " + why);
    }
    void same(VSynthEmuProcessor& a, VSynthEmuProcessor& b, const std::string& what) const {
        const std::vector<float> x = played(a, kKeys), y = played(b, kKeys);
        check(!silent(x), what + ": it should sound");
        check(x == y, what + ": " + parting(x, y));
    }
};

void sounds(const Rig& t) {
    const Processor p = t.edited(), saved = t.loaded();
    t.check(played(*t.edited(), kKeys) != played(*t.loaded(), kKeys), "the two patches should differ");
    HostSide host;
    const juce::MemoryBlock before = bytesOf(*p);
    p->addListener(&host);
    const auto began = std::chrono::steady_clock::now();
    t.on(*p, "a patch");
    std::printf("compare: on after %.2f s\n", secondsSince(began));
    t.check(p->compare().saved() == t.saved() && bytesOf(*p) == before, "the session while it's on");
    t.same(*p, *saved, "on, the saved patch");
    p->compare().stop();
    t.check(p->compare().state() == Heard::off && bytesOf(*p) == before, "the session after it");
    t.check(host.moves == 0, "a host should hear of nothing, not " + std::to_string(host.moves) + " changes");
    p->removeListener(&host);
    for (const int number : { kEdited, kOneZone }) {
        const Processor back = t.edited(true, number), edit = t.edited(true, number);
        t.on(*back, "again");
        back->compare().stop();
        t.same(*back, *edit, "off, the edit of " + std::to_string(number));
    }
}

// Its waves still encoding as Compare comes on: kept, not heard, then the edit's
void meanwhile(const Rig& t) {
    const Processor p = t.edited(false), q = t.edited(false), saved = t.loaded(), edit = t.edited();
    for (VSynthEmuProcessor* each : { p.get(), q.get() }) {
        t.on(*each, "while it encodes");
        t.check(encodesDone(*each) && each->compare().state() == Heard::on, "an encode's end should leave it on");
    }
    // And what ends for certain while it's on: a wave and a set of zones sent to the synth, neither heard
    for (VSynthEmuProcessor* each : { p.get(), q.get() }) {
        for (int k = 0; k < 2; ++k) each->hearing().wave(nullptr, k);
        each->hearing().zones(nullptr);
    }
    t.same(*p, *saved, "the edit's waves encoded meanwhile");
    q->compare().stop();
    t.same(*q, *edit, "and heard after it");
}

void savedKit(const Rig& t) {
    const auto kit = [&t] { return withKit(t.check, t.rom, t.from, kKit); };
    const Processor p = kit(), saved = kit();
    setParam(*p, Params::kTvaLevel, kLevel);
    setParam(*p, Params::kPatchCoarse, 7.0f);
    t.on(*p, "a kit");
    t.same(*p, *saved, "the saved kit");
}

// The chip's: started on what is heard, it sounds as one started on the saved patch's
void chipOnHeard(const Rig& t) {
    const Processor p = t.edited(), saved = t.loaded();
    t.check(p->fxValues() != saved->fxValues(), "the two patches' effects should differ");
    t.on(*p, "with effects");
    for (VSynthEmuProcessor* each : { p.get(), saved.get() }) {
        each->fxManualTicks();
        setParam(*each, "fxOn", 1.0f);
        each->fxTick();
        t.check(each->effectsRunning(), "the chip should start");
    }
    t.same(*p, *saved, "through the chip");
    // The driver's store after it: every value the saved patch sets, one the edit has none for too
    const Processor bare = newProcessor(t.rom);
    bare->apvts.state.setProperty("patchFile", t.saved().getFullPathName(), nullptr);
    XtFxControl driver(t.rom.getFullPathName().toRawUTF8());
    const auto store = [&driver, values = saved->fxValues()] {
        std::vector<int> all;
        for (const auto& value : values) all.push_back(driver.get(value.first));
        return all;
    };
    const std::vector<int> was = store();
    t.on(*bare, "an edit with no effects of its own");
    for (int tick = 0; tick < 2; ++tick) t.check(bare->hearing().effects(driver), "the effects heard");
    t.check(store() != was, "the saved patch's effects should be in the store");
    bare->compare().stop();
    t.check(!bare->hearing().effects(driver) && store() == was, "and out of it again");
}

struct Ending {
    const char* what;
    bool atOnce;   // or at the timer's next turn
    std::function<void(VSynthEmuProcessor&)> act;
};

void takeKnob(VSynthEmuProcessor& p) { p.apvts.getParameter(Params::kTvaLevel)->beginChangeGesture(); }

void otherEncode(VSynthEmuProcessor& p) {
    setParam(p, Params::oscId(0, Params::kEncodeType), 2.0f);
    PluginZonePanel::settled(p);
}

void endings(const Rig& t) {
    const Processor p = t.edited();
    const juce::MemoryBlock session = bytesOf(*p);
    const juce::File wave = t.from.project.getChildFile("Wave").findChildFiles(juce::File::findFiles, false)[0];
    const PluginCopyAsk ask { XtCopyPart::zone, std::nullopt, 0, 1 };
    const auto restore = [&session](VSynthEmuProcessor& e) {
        e.setStateInformation(session.getData(), static_cast<int>(session.getSize()));
    };
    const std::vector<Ending> kEndings {
        { "a knob taken", false, takeKnob },
        { "an effect's value", false, [](VSynthEmuProcessor& e) { e.setFxParam(0x180, 3); } },
        { "a zone switch", true, [](VSynthEmuProcessor& e) { PluginZonePanel::select(e, 1); } },
        { "a copy", true, [&](VSynthEmuProcessor& e) { PluginPatchCopy::run(e, t.from, ask); } },
        { "a wave", true, [&wave](VSynthEmuProcessor& e) { e.loadFile(wave, 0); } },
        { "an Encode Type", false, otherEncode },
        { "a patch", true, [&t](VSynthEmuProcessor& e) { e.loadPatch(patchNumbered(t.from, kEdited)); } },
        { "a session", true, restore },
    };
    for (const Ending& e : kEndings) {
        PluginZonePanel::settled(*p);
        t.check(encodesDone(*p), "nothing encoding");
        t.on(*p, e.what);
        e.act(*p);
        if (!e.atOnce) p->compare().tick();
        t.check(p->compare().state() == Heard::off && !p->hearing().on(), std::string(e.what) + " should end it");
    }
    p->apvts.getParameter(Params::kTvaLevel)->endChangeGesture();
}

void refusals(const Rig& t) {
    const Processor p = newProcessor(t.rom);
    std::string why;
    t.check(!p->compare().start(&why) && !why.empty() && p->compare().state() == Heard::off, "nothing browsed");
    p->apvts.state.setProperty("patchFile", t.work.getChildFile("gone.p00").getFullPathName(), nullptr);
    t.check(!p->compare().start() && p->compare().saved() == juce::File(), "a file that has gone");
    const juce::File junk = t.work.getChildFile("junk.p00");
    writeTestFile(junk, { 1, 2, 3 });
    p->apvts.state.setProperty("patchFile", junk.getFullPathName(), nullptr);
    why.clear();
    t.check(!p->compare().start(&why) && !why.empty() && p->compare().state() == Heard::off, "a file that is no patch");
}
} // namespace

int compareTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "compare" };
    const Processor romIn = newProcessor(rom);   // whose tables a patch's wave numbers are read by
    const juce::File project = writeKitProject(rom, work.getChildFile("Compare.prj"));
    const Rig t { check, rom, work, projectAt(project, "p00") };
    refusals(t);
    sounds(t);
    meanwhile(t);
    savedKit(t);
    chipOnHeard(t);
    endings(t);
    return check.summary();
}
