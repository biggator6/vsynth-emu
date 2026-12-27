// VSynthEmuSampleEditTest's checks of the wave's Information on the WAVE page (v730; the XT's SAMPLE Information
// screen): Fine Tune and the backward Loop Mode set by the page's own controls, played, kept in the session's words,
// written into a saved wave with the OSC's Original Key, Original Tempo and Loop Mode, and read back from it; kept by a
// sample edit and put back by Undo; a value past the range refused
#include "SampleEditRig.h"
#include "../Source/PluginPlayedWave.h"

namespace SampleEditRigged {
namespace {
constexpr int kFine = -37, kKey = 71, kTempo = 987654, kOneShot = 0;
constexpr float kTempoShown = 98.7654f;
constexpr int kFirstMode = 1;   // One Shot's item in the box

void setInfoByHand(Rig& r) {
    WaveInfo& info = r.page.info(r.osc);
    typeInto(info.typedFineTune(), juce::String(kFine) + " cent");
    info.backwardMode().setSelectedId(kOneShot + kFirstMode, juce::sendNotificationSync);
    setParam(r.p, Params::oscId(r.osc, Params::kRootKey), kKey);
    setParam(r.p, Params::oscId(r.osc, Params::kOrigTempo), kTempoShown);
    r.settled();
}

XtWaveInfo infoIn(const XtWaveFile& w) {
    return { w.originalKey, w.headerCents, w.tempo, w.fwdMode, w.bwdMode };
}

// The page's controls: the wave plays them, the session keeps them and says so
void playedChecks(TestChecks& check, Rig& r) {
    WaveInfo& info = r.page.info(r.osc);
    const WaveEditView& v = r.view();
    check(juce::exactlyEqual(info.fineTune().dial().getValue(), 0.0)
              && info.backwardMode().getSelectedId() == kAlternate + kFirstMode,
          "a plain wave's Fine Tune should be 0 and its backward Loop Mode the forward's");
    setInfoByHand(r);
    const auto e = PluginWaveEdits::encoded(r.p, r.osc);
    check(e && e->headerCents == kFine && juce::exactlyEqual(e->tune.offset, static_cast<float>(kFine)),
          "Fine Tune typed should be what the wave plays with");
    const PluginWaveEdit loop = PluginWaveEdits::backward(r.p, r.osc);
    check(loop.backward && loop.bwdMode == kOneShot && loop.bwdStart == v.at(Point::fwdStart)
              && loop.bwdEnd == v.at(Point::fwdEnd),
          "the backward Loop Mode chosen should give the wave a backward loop of that mode at the forward loop's ends");
    check(info.fineTune().dial().getTextFromValue(info.fineTune().dial().getValue()) == "-37 cent"
              && info.backwardMode().getSelectedId() == kOneShot + kFirstMode,
          "the controls should show what was set");
    check(r.page.said().contains("its own backward loop, its own fine tune"),
          "the wave's line should say the session keeps them: " + r.page.said().toStdString());
    const PluginWaveEdit kept = PluginWaveEdits::edit(r.p, r.osc);
    check(waveEditFromText(waveEditText(kept)) == kept && kept.fine == kFine,
          "the session's words should give Fine Tune back: " + waveEditText(kept).toStdString());
    TypedValue& typed = info.typedFineTune();
    typed.open();
    typed.field().setText("51");
    typed.field().onReturnKey();
    check(typed.field().isVisible() && PluginWaveEdits::fine(r.p, r.osc) == kFine,
          "51 cents, past the range, should be refused and the field kept");
    typed.field().onEscapeKey();
    typeInto(typed, "+50");
    r.settled();
    const auto most = PluginWaveEdits::encoded(r.p, r.osc);   // Fine Tune the only edit since the last encode
    check(PluginWaveEdits::fine(r.p, r.osc) == kWaveFineMost && most && most->headerCents == kWaveFineMost,
          "+50 cents, the range's end, should be taken, and played with no other edit");
    typeInto(typed, juce::String(kFine));
    r.settled();
}

// The XT's writer: the five values in the file, and the file loaded again playing as it says
void savedChecks(TestChecks& check, Rig& r) {
    const XtWaveInfo want { kKey, kFine, kTempo, kAlternate, kOneShot };
    const juce::File to = r.work.getChildFile("Info " + juce::String(r.osc) + ".wav");
    PluginWaveEdits::save(r.p, r.osc, to);
    check(comesToSay(r.p, "Saved"), "the wave should be saved: " + r.p.getStatusText().toStdString());
    r.settled();
    XtWaveFile own;
    check(readVSynthWave(to, own) && infoIn(own) == want,
          "the saved wave should hold the page's Information: key " + std::to_string(own.originalKey) + ", "
              + std::to_string(own.headerCents) + " cent, tempo " + std::to_string(own.tempo) + ", modes "
              + std::to_string(own.fwdMode) + " " + std::to_string(own.bwdMode) + "; "
              + r.p.getStatusText().toStdString());
    r.load(to);
    const auto playedNow = [&r] { return PluginWaveEdits::played(r.p, r.osc, r.view().frames()); };
    check(!PluginWaveEdits::edit(r.p, r.osc).fine && PluginWaveEdits::fine(r.p, r.osc) == kFine
              && juce::exactlyEqual(r.page.info(r.osc).fineTune().dial().getValue(), static_cast<double>(kFine)),
          "the saved wave loaded should play its own Fine Tune, no edit of the session's");
    check(playedAsItsFile(playedNow(), own), "the saved wave loaded should play as its file holds it");
    setParam(r.p, Params::oscId(r.osc, Params::kRootKey), kKey + 1);
    check(!playedAsItsFile(playedNow(), own), "with another Original Key it should not play as its file");
    setParam(r.p, Params::oscId(r.osc, Params::kRootKey), kKey);
}

// A sample edit writes what the wave plays, its Fine Tune among it; Undo puts the session's back
void editedChecks(TestChecks& check, Rig& r) {
    r.load(r.source);
    r.p.sampling().setFolder(r.folder);
    setInfoByHand(r);
    const PluginWaveEdit before = PluginWaveEdits::edit(r.p, r.osc);
    r.press(Row::kReverse);
    XtWaveFile own;
    check(readVSynthWave(r.file(), own) && own.headerCents == kFine && own.originalKey == kKey
              && !PluginWaveEdits::edit(r.p, r.osc).fine && PluginWaveEdits::fine(r.p, r.osc) == kFine,
          "a sample edit's file should hold the Fine Tune and Original Key the wave had: "
              + r.file().getFileName().toStdString() + ", " + std::to_string(own.headerCents) + ", "
              + std::to_string(own.originalKey) + "; " + r.p.getStatusText().toStdString());
    r.undo();
    check(PluginWaveEdits::edit(r.p, r.osc) == before && PluginWaveEdits::fine(r.p, r.osc) == kFine,
          "Undo should put the session's Fine Tune back");
}
} // namespace

void infoChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    for (int osc = 0; osc < WavePage::kOscs; ++osc) {
        const juce::File at = work.getChildFile("Info of " + juce::String(osc));
        at.createDirectory();
        Rig r(rom, at, osc);
        playedChecks(check, r);
        savedChecks(check, r);
        editedChecks(check, r);
    }
}
} // namespace SampleEditRigged
