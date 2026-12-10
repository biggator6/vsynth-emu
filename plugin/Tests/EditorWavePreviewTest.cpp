// VSynthEmuEditorTest's checks of the WAVE page's PREVIEW (EditorTest.h; v696, the user's "Yes, add PREVIEW": the XT's
// SAMPLE Encode screen's <PREVIEW>, rom.2's 0x8943dd5a; XtPreview.h, which xt_preview holds to the firmware). On the
// BACKING notes wave (onNotesWave), no note held, Current a quarter into a step:
// - Preview usable and hit at its painted centre (its own button back);
// - pressed: block after block the Playing line at the preview's place, Current on by whole blocks of the XT's (32
//   frames) and never at the event after Current, drawn there, and the button lit; then stopped by itself: no line,
//   the button out, the output silent; with Effects off, the output's energy while it played that of the wave's own
//   samples from Current at the outs' ⅛, over the blocks the XT hears (not the one it ends in), within 10%;
// - pressed and pressed again: stopped, silent; pressed, and its wave encoded anew under it: stopped (XtSynth's
//   pick-up stops it before the wave it reads is let go);
// - Effects on, on a processor of its own whose effects are up (throughChip): the chip silent with nothing asked, then
//   the preview through it at the plain way's energy, within 10% (the chip passes MAIN at the outs' level).
// The button greyed with the other event buttons on LITE: EditorWaveEventHelpTest.cpp's kEventButtons.
#include "TestMidi.h"
#include "WavePageTest.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

using namespace WavePageTest;
constexpr float kRetrigger = 0.0f;   // Playback Mode's: the preview plays the wave, not a note
constexpr long kXtBlock = 32;        // [FW 0x894a599e] the preview's block, the audio task's
constexpr int kMostBlocks = 300;     // host blocks a step's preview ends in, and more
constexpr int kTail = 4;             // host blocks for the rate converter's tail after the end
constexpr double kWaveRate = 44100.0;
constexpr double kAtOuts = 0.125;    // [FW 0x894a59b8] a sample << 12 onto the bus, played at 2^-30 (XtSynthOut.cpp)
constexpr double kSlack = 0.1;
constexpr int kStep = 1;             // the wave's second step, Current a quarter into it
constexpr int kQuietBlocks = 16;     // the chip's blocks with nothing asked, before its preview

// A played block's energy at the outs, both sides
double outsEnergy(const juce::AudioBuffer<float>& b) {
    double e = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i) e += (double)b.getSample(ch, i) * b.getSample(ch, i);
    return e;
}

// What a preview's blocks gave: the places the page read, the output's energy, the button lit and the line drawn at
// each place
struct Run {
    std::vector<long> places;
    double energy = 0.0;
    bool lit = true, drawn = true;
};

// Blocks played until the preview stops, the page refreshed after each, then the rate converter's tail
Run played(WavePage& page, VSynthEmuProcessor& p) {
    Run r;
    WaveEditView& v = page.view(0);
    for (int b = 0; b < kMostBlocks; ++b) {
        r.energy += outsEnergy(playMessages(p, {}));
        page.refresh();
        if (!v.previewing()) break;
        r.places.push_back(v.playing());
        r.lit = r.lit && page.button(WavePage::kPreview).getToggleState();
        r.drawn = r.drawn && drawnPlayingAt(v, v.playing());
    }
    for (int b = 0; b < kTail; ++b) r.energy += outsEnergy(playMessages(p, {}));
    return r;
}

// The energy the outs carry of the wave's samples from `from`, both sides, over the blocks the XT hears before `end`
// (block k heard only if it ends before the end's frame: the stop in it puts the flag down before the mix)
double heardEnergy(const juce::File& folder, long from, long end, double hostRate) {
    const juce::AudioBuffer<float> wave = readWav(folder.getChildFile("event_notes.wav"));
    const long heard = (end - from - 1) / kXtBlock * kXtBlock;
    double e = 0.0;
    for (long f = from; f < from + heard && f < wave.getNumSamples(); ++f) {
        const double s = wave.getSample(0, (int)f) * kAtOuts;
        e += 2.0 * s * s;
    }
    return e * hostRate / kWaveRate;
}

bool silentNext(VSynthEmuProcessor& p) {
    return outsEnergy(playMessages(p, {})) == 0.0;
}

// A press, as the page's own button takes it
void press(WavePage& page) {
    page.button(WavePage::kPreview).onClick();
}

// A block of a processor whose effects are ticked by hand, as its own thread would tick them (PluginTest's): the outs'
// energy
double tickedBlock(VSynthEmuProcessor& q) {
    q.fxTick();
    return outsEnergy(playMessages(q, {}));
}

// The preview previewed() measured: its place, its end, and the energy the plain way gives it
struct Span {
    long from, end;
    double want;
};

// Effects on: the preview heard through the chip, on a processor of its own.  The editor's is never prepared, so it
// has no effects thread and no chip, and its Effects on plays the plain way (v696: the plants editor-preview-chip-*
// went unseen there).  The wave encoded and the effects up: the chip's blocks with nothing asked silent, then the
// preview's blocks at the plain way's energy, within 10% (measured: 0.805 against 0.810).
void throughChip(const juce::File& rom, const juce::File& folder, const Span& s, TestChecks& check) {
    VSynthEmuProcessor q;
    q.fxManualTicks();
    setParam(q, Params::kFxOn, 1.0f);
    const bool romIn = q.setRomFile(rom);
    q.loadFile(folder.getChildFile("event_notes.wav"), 0);
    check(romIn && comesToSay(q, "Encoded as"), "preview: the chip's processor has no wave: " +
                                                    q.getStatusText().toStdString());
    q.fxTick();
    check(q.effectsRunning(), "preview: the effects didn't come up in the chip's processor");
    double quiet = 0.0, heard = 0.0;
    for (int b = 0; b < kQuietBlocks; ++b) quiet += tickedBlock(q);
    check(q.preview().start(0, s.from, s.end), "preview: the chip's preview not asked");
    int blocks = 0;
    do {
        heard += tickedBlock(q);
    } while (q.preview().osc() >= 0 && ++blocks < kMostBlocks);
    for (int b = 0; b < kTail; ++b) heard += tickedBlock(q);
    check(quiet == 0.0, "preview: the chip not silent with nothing asked: " + std::to_string(quiet));
    check(blocks < kMostBlocks && std::abs(heard - s.want) <= kSlack * s.want,
          "preview: heard through the chip " + std::to_string(heard) + " where the plain way gives " +
              std::to_string(s.want));
}

// The checks above, on the notes wave's page
void previewed(SynthEditor& ed, WavePage& page, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& folder,
               TestChecks& check) {
    WaveEditView& v = page.view(0);
    juce::Button& button = page.button(WavePage::kPreview);
    check(button.isEnabled() && hits(ed, button, button.getLocalBounds().getCentre()),
          "preview: Preview greyed, or not hit at its centre");
    const std::vector<long> events = v.events();
    const long from = events[kStep] + (events[kStep + 1] - events[kStep]) / 4, end = events[kStep + 1];
    v.setCurrent(from);
    check(v.eventAfter(from) == end, "preview: the event after Current isn't the next one");
    press(page);
    const Run r = played(page, p);
    const bool onBlocks = std::ranges::all_of(r.places, [&](long at) {
        return at > from && at < end && (at - from) % kXtBlock == 0;
    });
    check(!r.places.empty() && onBlocks && std::ranges::is_sorted(r.places),
          "preview: the line not on from Current by whole blocks before the next event");
    check(r.lit && r.drawn, "preview: the button not lit, or the line not drawn, while it played");
    check(v.playing() == -1 && !button.getToggleState() && silentNext(p),
          "preview: still shown, lit or heard after it ended");
    const double rate = p.getSampleRate() > 0.0 ? p.getSampleRate() : kWaveRate;
    const double want = heardEnergy(folder, from, end, rate);
    check(std::abs(r.energy - want) <= kSlack * want,
          "preview: heard " + std::to_string(r.energy) + " where the wave's samples give " + std::to_string(want));
    press(page);
    playMessages(p, {});
    page.refresh();
    press(page);
    holdBlocks(p, {}, kTail);
    page.refresh();
    check(!v.previewing() && silentNext(p), "preview: a second press didn't stop it");
    press(page);
    playMessages(p, {});
    p.loadFile(folder.getChildFile("event_notes.wav"), 0);   // the wave encoded anew under it: the one it reads goes
    check(comesToSay(p, "Encoded as BACKING"), "preview: not encoded anew: " + p.getStatusText().toStdString());
    playMessages(p, {});
    page.refresh();
    check(!v.previewing(), "preview: still playing when its wave was encoded anew");
    throughChip(rom, folder, { from, end, want }, check);
}

} // namespace

void wavePreviewChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& folder,
                       TestChecks& check) {
    const float fxWas = paramValue(p, Params::kFxOn);
    setParam(p, Params::kFxOn, 0.0f);
    onNotesWave(ed, p, folder, { kRetrigger, "preview" }, check,
                [&](WavePage& page) { previewed(ed, page, p, rom, folder, check); });
    setParam(p, Params::kFxOn, fxWas);
}
