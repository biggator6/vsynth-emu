// VSynthEmuEditorTest's checks of Save Wave in a project (EditorTest.h; v678; the user's report, 2026-12-07, that an
// edited wave didn't reach a saved patch): a wave of a project's Wave folder is offered that folder's next free slot,
// where v489's " edit" beside it was the original's slot, which a patch's load found first; once a save has gone, the
// OSC plays the saved file, which holds the session's edits, so a patch saved next names it.
#include "WavePageTest.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginWaveEdit.h"

namespace {

using namespace WavePageTest;
constexpr int kWaveSeconds = 2, kBwdMode = 1;
constexpr long kKeepFrom = 22050, kKeepTo = 66149;
constexpr float kLiteChoice = 4.0f, kAuto = 0.0f;   // Encode Type's
constexpr int kOsc = 0;                              // the OSC the page shows (pageWithWave's)
const char* const kOscFileKey = "loadedFilePath";    // where the session keeps that OSC's file

juce::String oscFile(VSynthEmuProcessor& p) { return p.apvts.state[kOscFileKey].toString(); }

void settled(VSynthEmuProcessor& p) {
    waitFor([&] { return !saysNow(p, "Encoding"); });
}

// The OSC's wave saved to `to`, waited for, `between` done, then the message thread's turn taken as the processor's
// async update takes it
bool savedThen(VSynthEmuProcessor& p, const juce::File& to, const std::function<void()>& between) {
    PluginWaveEdits::save(p, kOsc, to);
    const bool saved = comesToSay(p, "Saved");
    between();
    PluginWaveEdits::loadSaved(p);
    return saved;
}

} // namespace

void waveSaveSlotChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check) {
    setParam(p, Params::kEncodeType, kLiteChoice);
    auto* page = pageWithWave(ed, p, folder, kWaveSeconds, check);
    if (page == nullptr) return;
    const juce::File plain = PluginWaveEdits::fileOf(p, kOsc);
    check(PluginWaveEdits::offered(plain) == plain.getSiblingFile(plain.getFileNameWithoutExtension() + " edit.wav"),
          "a wave at no slot should be offered beside itself, as before");

    const juce::File waves = folder.getChildFile("Slots.prj").getChildFile("Wave");
    const juce::File own = waves.getChildFile("005 Line.wav");
    check(waves.createDirectory() && plain.copyFileTo(own), "the project's wave should be made");
    p.loadFile(own, kOsc);
    check(comesToSay(p, "Encoded as LITE"), "the project's wave isn't LITE: " + p.getStatusText().toStdString());
    const juce::File offer = PluginWaveEdits::offered(own);
    check(offer == waves.getChildFile("006 Line edit.wav"),
          "a project's wave should be offered its folder's next slot: " + offer.getFileName().toStdString());

    check(PluginWaveEdits::truncate(p, kOsc, kKeepFrom, kKeepTo, kBwdMode), "the wave's Truncate is refused");
    settled(p);
    check(savedThen(p, offer, [] {}), "the cut wave isn't saved: " + p.getStatusText().toStdString());
    check(oscFile(p) == offer.getFullPathName() && !PluginWaveEdits::edit(p, kOsc).cut,
          "once saved, the OSC should play the saved file, the session's cut in it: " + oscFile(p).toStdString());
    const long kept = kKeepTo - kKeepFrom + 1;
    check(waitFor([&] {
              page->refresh();
              return page->view(kOsc).frames() == kept;
          }),
          "the saved file should play the kept frames, cut once: " + std::to_string(page->view(kOsc).frames()));

    settled(p);
    const auto backToOwn = [&] { p.loadFile(own, kOsc); };
    const bool moved = savedThen(p, nextSlotFile(waves, "Later", "wav"), backToOwn);
    check(moved && oscFile(p) == own.getFullPathName(),
          "a save whose OSC has another file since should leave it there: " + oscFile(p).toStdString());
    settled(p);
    setParam(p, Params::kEncodeType, kAuto);
}
