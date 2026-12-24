// VSynthEmuSampleEditTest (v727; HARDWARE_FIRMWARE.md {#sample-edit-page}): the XT's SAMPLE edits from the WAVE page's
// row, each pressed on a stereo wave's Edit region, through rom.2's EXECUTE, to the file the OSC then plays:
// - with no samples folder chosen a press asks for one, and nothing comes of it where none is picked;
// - each edit's samples by SampleEditLaws, the loops after it, LITE; the file it was made from never touched, a new one
//   each time;
// - Undo, an edit at a time, Truncate's too, to the wave, the session's edits, the loops and the region as they were;
//   none once the OSC has another wave;
// - a Truncate of the session's in the wave an edit is made of; an edit's OSC given another wave while it is made keeps
//   it; a refusal said and nothing written; the buttons at rest while one is made; the numbers typed;
// - a session saved after an edit plays the edited wave; a 48 kHz wave edited as the XT holds it.
// What rom.2 does with every wave and region is xt_waveedit's to check.
#include "SampleEditLaws.h"
#include "TestMain.h"
#include "WavePageTest.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginWaveEdit.h"

namespace {
using namespace WavePageTest;
using namespace SampleEditLaws;
using Row = SampleEditRow;
using Point = WaveEditView::Point;
constexpr int kRate = 44100;
constexpr int kAlternate = 2;   // Loop Mode, which the backward loop plays by with none of its own
constexpr float kLite = 4.0f;

struct Rig {
    VSynthEmuProcessor p;
    WavePage page { p };
    int osc;
    juce::File work, folder, source;

    Rig(const juce::File& rom, const juce::File& at, int on)
        : osc(on), work(at), folder(at.getChildFile("Samples " + juce::String(on))),
          source(at.getChildFile("007 Tones.wav")) {
        folder.createDirectory();
        effectsOff(p);
        p.setRomFile(rom);
        setParam(p, Params::oscId(osc, Params::kOscType), 1.0f);
        setParam(p, Params::oscId(osc, Params::kEncodeType), kLite);
        setParam(p, Params::oscId(osc, Params::kLoopMode), static_cast<float>(kAlternate));
        page.setSize(1176, 640);
        juce::AudioBuffer<float> audio(2, kFrames);
        for (int i = 0; i < kFrames; ++i)
            for (int c = 0; c < 2; ++c)
                audio.setSample(c, i, 0.25f * std::cos(0.02f * static_cast<float>((c + 1) * i)));
        writeWav(source, audio, kRate, 16);
        load(source);
    }
    WaveEditView& view() { return page.view(osc); }
    PluginSampleEdit& edits() { return p.sampleEdit(); }
    juce::File file() const { return PluginWaveEdits::fileOf(p, osc); }
    int files() const { return folder.getNumberOfChildFiles(juce::File::findFiles); }
    void load(const juce::File& f) {
        p.loadFile(f, osc);
        page.showOsc(osc);
        settled();
    }
    // Every edit and encode asked for done, and the page's view of it
    void settled() {
        waitFor([this] {
            page.refresh();
            return !edits().busy() && !saysNow(p, "...");
        });
        page.refresh();
    }
    void points(long from, long to, long current) {
        dragTo(view(), Point::editEnd, view().frames() - 1);
        dragTo(view(), Point::editStart, from);
        dragTo(view(), Point::editEnd, to);
        view().setCurrent(current);
    }
    void press(Row::Button b) {
        page.edits().button(b).onClick();
        settled();
    }
    void undo() {
        page.edits().undo().onClick();
        settled();
    }
};

// What Undo should bring back
struct Seen {
    juce::File file;
    PluginWaveEdit edit;
    std::array<long, 6> at;
    bool operator==(const Seen&) const = default;
};
Seen seenOf(Rig& r) {
    const WaveEditView& v = r.view();
    return { r.file(), PluginWaveEdits::edit(r.p, r.osc),
             { v.frames(), v.at(Point::fwdStart), v.at(Point::fwdEnd), v.at(Point::editStart), v.at(Point::editEnd),
               v.at(Point::current) } };
}

void typedAs(TestChecks& check, Rig& r, Row::Value v, const juce::String& text, int want) {
    TypedValue& typed = r.page.edits().typed(v);
    typed.open();
    typed.field().setText(text);
    typed.field().onReturnKey();
    typed.field().onEscapeKey();
    const int now = juce::roundToInt(r.page.edits().value(v).getValue());
    check(now == want, "typed " + text.toStdString() + ": " + std::to_string(now));
}

// The folder asked for, and only then the edit made
void folderFirst(TestChecks& check, Rig& r) {
    int asked = 0;
    juce::File answer;
    r.page.edits().askFolder = [&](const std::function<void(const juce::File&)>& picked) {
        ++asked;
        picked(answer);
    };
    r.page.edits().button(Row::kReverse).onClick();
    check(asked == 1 && !r.edits().busy() && r.file() == r.source, "folder: an edit with none picked");
    answer = r.folder;
    r.press(Row::kReverse);
    check(asked == 2 && r.files() == 1 && r.file() == r.folder.getChildFile("001 Tones edit.wav"),
          "folder: the edit wasn't kept in the one picked: " + r.p.getStatusText().toStdString());
    r.press(Row::kReverse);
    check(asked == 2 && r.file() == r.folder.getChildFile("002 Tones edit.wav"),
          "folder: asked again, or a name grown: " + r.file().getFileName().toStdString());
    r.undo();
    r.undo();
    check(r.file() == r.source && r.files() == 2, "folder: two edits undone aren't the wave they began with");
}

// One edit on the source's region: the wave, the loops, LITE; then Undo
void editAndBack(TestChecks& check, Rig& r, const Law& law) {
    const std::string who = law.name;
    r.points(kFrom, kTo, kCurrent);
    dragTo(r.view(), Point::fwdEnd, kLoopTo);
    dragTo(r.view(), Point::fwdStart, kLoopFrom);
    const Seen before = seenOf(r);
    const Words was = fileWords(r.source), want = law.made(was);
    r.press(law.button);
    const juce::File made = r.file();
    const int off = furthest(fileWords(made), want);
    check(made != r.source && made.getParentDirectory() == r.folder, who + ": no file of its own");
    check(off <= law.off, who + ": " + std::to_string(off) + " off its law, " + r.p.getStatusText().toStdString());
    const WaveEditView& v = r.view();
    const long frames = static_cast<long>(want.size()) / law.channels;
    check(v.frames() == frames, who + ": the page shows " + std::to_string(v.frames()) + " frames");
    check(v.at(Point::fwdStart) == kLoopFrom + law.loopMoves && v.at(Point::fwdEnd) == kLoopTo + law.loopMoves,
          who + ": the forward loop at " + std::to_string(v.at(Point::fwdStart)));
    check(v.at(Point::bwdStart) == 0 && v.at(Point::bwdEnd) == frames - 1, who + ": the backward loop isn't the wave");
    check(PluginWaveEdits::backward(r.p, r.osc).bwdMode == kAlternate, who + ": the backward loop's mode changed");
    XtWaveFile read;
    check(readVSynthWave(made, read) && read.encodeType == 0, who + ": the file isn't an XT's, LITE");
    check(fileWords(r.source) == was, who + ": the file it was made from was written over");
    const int kept = r.files();
    r.undo();
    check(seenOf(r) == before, who + ": Undo isn't the wave as it was: " + r.file().getFileName().toStdString());
    check(r.files() == kept && made.existsAsFile(), who + ": Undo deleted the edit's file");
}

// Truncate, then an edit of what it left, then both undone; and the points each leaves
void onTopOfTruncate(TestChecks& check, Rig& r) {
    constexpr long kStart = 1000, kEnd = 2000;
    r.points(kFrom, kTo, kCurrent);
    const Seen first = seenOf(r);
    r.page.truncateButton().onClick();
    r.settled();
    r.points(kStart, kEnd, 0);
    const Seen cut = seenOf(r);
    check(cut.at[0] == kTo - kFrom + 1, "truncate: " + std::to_string(cut.at[0]) + " frames");
    r.press(Row::kClear);
    const Words whole = fileWords(r.source), made = fileWords(r.file());
    const Words left(stereoFrame(whole, kFrom), stereoFrame(whole, kTo + 1));
    Words want(left.begin(), stereoFrame(left, kStart));
    want.resize(static_cast<size_t>(kEnd + 1) * 2, 0);
    want.insert(want.end(), stereoFrame(left, kEnd + 1), left.end());
    check(furthest(made, want) == 0, "truncate: Clear isn't on the wave it left");
    check(r.view().at(Point::editStart) == kStart && r.view().at(Point::editEnd) == kEnd,
          "clear: the Edit region moved to " + std::to_string(r.view().at(Point::editStart)));
    r.undo();
    check(seenOf(r) == cut, "truncate: Undo of the edit isn't the Truncate's wave");
    r.undo();
    check(seenOf(r) == first, "truncate: Undo isn't the wave before it");
}

// What can't be done says so and leaves everything as it was
void refusedAtRest(TestChecks& check, Rig& r) {
    r.points(kFrom, kFrom, kCurrent);
    const Seen before = seenOf(r);
    const int files = r.files();
    r.page.edits().button(Row::kCut).onClick();
    check(!r.page.edits().button(Row::kTrim).isEnabled() && !r.view().editSamples(XtWaveFunction::trim, 10),
          "busy: another edit can be begun while one is made");
    r.page.refresh();
    check(!r.edits().busy() || (!r.page.truncateButton().isEnabled() && r.page.button(WavePage::kFit).isEnabled()),
          "busy: the page's own edits don't rest, or its zoom does");
    check(waitFor([&r] { return !r.edits().busy(); }), "busy: the edit doesn't end");
    r.page.refresh();
    check(r.p.getStatusText().contains("Edit region is empty") && seenOf(r) == before && r.files() == files,
          "refused: " + r.p.getStatusText().toStdString());
    check(r.page.edits().button(Row::kTrim).isEnabled() && r.page.truncateButton().isEnabled(),
          "busy: the buttons rest after it");
}

// Another wave loaded while an edit is made: it stays, the edit's file kept; and no Undo of the wave before
void anotherWave(TestChecks& check, Rig& r) {
    const juce::File other = r.work.getChildFile("Other.wav");
    r.source.copyFileTo(other);
    const int files = r.files();
    r.points(kFrom, kTo, kCurrent);
    r.press(Row::kReverse);
    check(r.edits().canUndo(r.osc) && !r.edits().canUndo(WavePage::kOscs - 1 - r.osc), "undo: not its OSC's alone");
    r.page.edits().button(Row::kReverse).onClick();
    r.p.loadFile(other, r.osc);
    r.settled();
    check(r.file() == other && r.files() == files + 2, "another wave: replaced by the edit of the one before");
    check(!r.edits().undo(r.osc) && r.file() == other, "another wave: Undo of the one before");
}

// LR-Mix refused on the mono it leaves; the session with the edited wave in it
void monoInASession(TestChecks& check, Rig& r) {
    r.load(r.source);
    r.press(Row::kLrMix);
    const Seen mono = seenOf(r);
    r.page.edits().button(Row::kLrMix).onClick();
    waitFor([&r] { return !r.edits().busy(); });
    const juce::String said = r.p.getStatusText();
    check(said.contains("mono already") && seenOf(r) == mono, "mono: " + said.toStdString());
    juce::MemoryBlock state;
    r.p.getStateInformation(state);
    VSynthEmuProcessor back;
    back.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(PluginWaveEdits::fileOf(back, r.osc) == mono.file && back.hasFileLoaded(r.osc) &&
              PluginWaveEdits::edit(back, r.osc) == mono.edit,
          "session: it comes back without the edited wave");
}

// A 48 kHz mono wave playing encoded as SOLO: edited as the XT holds it, at 44.1 kHz, the page's frames its file's
void anotherRate(TestChecks& check, Rig& r) {
    constexpr int kOther = 48000;
    constexpr float kSolo = 1.0f, kLevel = 0.5f;
    juce::AudioBuffer<float> audio(1, kOther / 2);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        audio.setSample(0, i, kLevel * std::sin(0.05f * static_cast<float>(i)));
    const juce::File file = r.work.getChildFile("Tone 48.wav");
    writeWav(file, audio, kOther, 16);
    setParam(r.p, Params::oscId(r.osc, Params::kEncodeType), kSolo);
    r.load(file);
    r.points(kFrom, kTo, 0);
    const long shown = r.view().frames();
    r.press(Row::kClear);
    const juce::AudioBuffer<float> made = readWav(r.file());
    const int from = static_cast<int>(kFrom), count = static_cast<int>(kTo - kFrom + 1);
    check(std::abs(shown - kRate / 2) < 2 && made.getNumSamples() == shown && r.view().frames() == shown,
          "48 kHz: " + std::to_string(shown) + " frames shown, " + std::to_string(made.getNumSamples()) + " kept");
    if (made.getNumSamples() != shown) return;
    const float rms = made.getRMSLevel(0, 0, from) * std::numbers::sqrt2_v<float>;
    check(made.getMagnitude(from, count) == 0.0f && std::abs(rms - kLevel) < 0.01f,
          "48 kHz: Clear left the region sounding, or the rest at " + std::to_string(rms));
    r.undo();
    check(r.file() == file && r.view().frames() == shown, "48 kHz: Undo isn't the wave as it was");
}

int run(const juce::File& rom, const juce::File& work) {
    TestChecks check { "sample edits" };
    const auto pass = [&](int osc, std::span<const Law> laws) {
        Rig r(rom, work, osc);
        check(r.view().frames() == kFrames, "the wave has " + std::to_string(r.view().frames()) + " frames");
        if (!r.p.sampling().folder().isDirectory()) folderFirst(check, r);
        r.p.sampling().setFolder(r.folder);
        typedAs(check, r, Row::kPercent, "50 %", kPercentAsked);
        typedAs(check, r, Row::kPercent, "130", kPercentAsked);   // past its range: refused
        typedAs(check, r, Row::kFade, "40", kFadeAsked);
        typedAs(check, r, Row::kSilence, "100 smp", kInserted);
        for (const Law& law : laws) editAndBack(check, r, law);
        onTopOfTruncate(check, r);
        refusedAtRest(check, r);
        anotherWave(check, r);
        monoInASession(check, r);
        anotherRate(check, r);
    };
    pass(0, all());
    pass(1, all().first(1));   // the other OSC by one edit
    return check.summary();
}
} // namespace

int main(int argc, char** argv) {
    return testMain(argc, argv, "sample edits", run);
}
