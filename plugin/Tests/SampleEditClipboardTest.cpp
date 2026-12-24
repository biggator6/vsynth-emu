// VSynthEmuSampleEditTest's clipboard and Region (v728; HARDWARE_FIRMWARE.md {#sample-edit-clipboard}): what Cut, Copy
// and Clear take, given back by Paste and Insert on the same OSC, the other (a mono wave: half the sum) and another
// zone; Copy leaving the wave, its files and Undo as they were; an empty clipboard; Region to a file, to the end of the
// other OSC's wave, and to an OSC with none, each undone.  The laws worked out here from the waves' own samples.
#include "SampleEditRig.h"
#include "../Source/PluginZonePanel.h"

namespace SampleEditRigged {
namespace {
constexpr int kMonoFrames = 9000;
constexpr long kRegionFrames = kTo - kFrom + 1;

Words between(const Words& w, long from, long to) {
    return { stereoFrame(w, from), stereoFrame(w, to + 1) };
}
// Half the sum of each stereo frame, as the XT puts a stereo wave into a mono one
Words halfSums(const Words& w) {
    Words out;
    for (size_t i = 0; i < w.size(); i += 2) out.push_back((w[i] + w[i + 1]) / 2);
    return out;
}
Words joined(std::initializer_list<Words> parts) {
    Words out;
    for (const Words& part : parts) out.insert(out.end(), part.begin(), part.end());
    return out;
}

juce::File monoWave(const juce::File& work) {
    juce::AudioBuffer<float> audio(1, kMonoFrames);
    for (int i = 0; i < kMonoFrames; ++i) audio.setSample(0, i, 0.3f * std::sin(0.05f * static_cast<float>(i)));
    const juce::File file = work.getChildFile("Mono.wav");
    writeWav(file, audio, kRate, 16);
    return file;
}

void holds(TestChecks& check, Rig& r, const Words& want, const std::string& who) {
    const int off = furthest(fileWords(r.file()), want);
    check(off == 0, who + ": " + std::to_string(off) + " off its law, " + r.p.getStatusText().toStdString());
}

// The region copied, over the end of its own wave, which grows; the region then what was pasted
void pasted(TestChecks& check, Rig& r) {
    constexpr long kAt = kFrames - 1000;
    const Words was = fileWords(r.source);
    r.points(0, kFrames - 1, kAt);
    const Seen before = seenOf(r);
    r.press(Row::kPaste);
    holds(check, r, joined({ between(was, 0, kAt - 1), between(was, kFrom, kTo) }), "paste");
    check(r.view().at(Point::editStart) == kAt && r.view().at(Point::editEnd) == kAt + kRegionFrames - 1,
          "paste: the Edit region isn't what was pasted: " + std::to_string(r.view().at(Point::editStart)));
    r.undo();
    check(seenOf(r) == before, "paste: Undo isn't the wave as it was");
}

// The same clipboard on the other OSC, whose wave is mono, and on another zone's
void insertedElsewhere(TestChecks& check, Rig& r, const juce::File& mono) {
    const Words taken = between(fileWords(r.source), kFrom, kTo);
    const Words was = fileWords(mono);
    const auto cut = was.begin() + kCurrent;
    const Words want = joined({ { was.begin(), cut }, halfSums(taken), { cut, was.end() } });
    const int home = r.osc;
    r.turnTo(WavePage::kOscs - 1 - home);
    r.load(mono);
    r.points(0, 100, kCurrent);
    r.press(Row::kInsert);
    holds(check, r, want, "insert on the other OSC");
    r.undo();
    check(r.file() == mono, "insert on the other OSC: Undo isn't its wave");
    r.turnTo(home);
    check(r.file() == r.source, "insert on the other OSC: this one's wave changed");
    juce::String why;   // refused while a wave is encoding: asked again, as a second click would
    const auto toZone = [&](int zone) {
        return waitFor([&] {
            return PluginZonePanel::select(r.p, zone, &why);
        });
    };
    check(toZone(1), "zone 2: " + why.toStdString());
    r.load(mono);
    r.points(0, 100, kCurrent);
    r.press(Row::kInsert);
    holds(check, r, want, "insert in another zone");
    check(toZone(0), "zone 1: " + why.toStdString());
    r.turnTo(home);
}

// Cut and Clear fill it as Copy does, an edit that doesn't leaves it, and 32 frames or fewer empty it
void filled(TestChecks& check, Rig& r) {
    const Words was = fileWords(r.source);
    long from = 100;
    for (const Row::Button b : { Row::kCut, Row::kClear }) {
        r.load(r.source);
        r.points(from, from + 499, 0);
        r.press(b);
        r.press(Row::kReverse);
        r.load(r.source);
        r.points(0, 100, 0);
        r.press(Row::kInsert);
        holds(check, r, joined({ between(was, from, from + 499), was }), "filled by " + std::to_string(b));
        from += 700;
    }
    r.points(0, 31, 0);
    r.press(Row::kCopy);
    check(!r.edits().hasClipboard() && !r.page.edits().button(Row::kPaste).isEnabled() &&
              r.p.getStatusText().contains("too few samples"),
          "copy of 32 samples: " + r.p.getStatusText().toStdString());
}

// Region to a file no OSC plays, then one too short, refused
void regionToFile(TestChecks& check, Rig& r) {
    r.load(r.source);
    r.points(kFrom, kTo, kCurrent);
    const Seen before = seenOf(r);
    const int files = r.files();
    r.press(Row::kRegion);
    const juce::File made = r.folder.getChildFile(r.p.getStatusText().fromLastOccurrenceOf("kept as ", false, false));
    check(made.getFileName().endsWith(" Tones region.wav") && r.files() == files + 1,
          "region: " + r.p.getStatusText().toStdString());
    check(furthest(fileWords(made), between(fileWords(r.source), kFrom, kTo)) == 0, "region: not its samples");
    check(seenOf(r) == before, "region: the wave it was taken from changed");
    r.points(kFrom, kFrom + 3, kCurrent);
    r.press(Row::kRegion);
    check(r.p.getStatusText().contains("too short") && r.files() == files + 1,
          "region of 4: " + r.p.getStatusText().toStdString());
}

// Region to the end of the other OSC's mono wave, undone there
void regionToOsc(TestChecks& check, Rig& r, const juce::File& mono) {
    const Words taken = between(fileWords(r.source), kFrom, kTo);
    const int home = r.osc, other = WavePage::kOscs - 1 - home;
    r.turnTo(other);
    r.load(mono);
    r.turnTo(home);
    Row& row = r.page.edits();
    check(row.regionTo().choice(Row::kToOther).getButtonText() == "OSC " + juce::String(other + 1),
          "region: its choice doesn't name the other OSC");
    row.regionTo().choice(Row::kToOther).setToggleState(true, juce::sendNotificationSync);
    r.points(kFrom, kTo, kCurrent);
    const Seen before = seenOf(r);
    r.press(Row::kRegion);
    check(seenOf(r) == before, "region to an OSC: the wave it was taken from changed");
    r.turnTo(other);
    holds(check, r, joined({ fileWords(mono), halfSums(taken) }), "region to an OSC");
    check(r.view().at(Point::editStart) == r.view().at(Point::fwdStart) &&
              r.view().at(Point::editEnd) == r.view().at(Point::fwdEnd),
          "region to an OSC: its Edit region is the other wave's");
    check(r.view().frames() == kMonoFrames + kRegionFrames && r.file().getFileName().endsWith(" Mono edit.wav"),
          "region to an OSC: it plays " + r.file().getFileName().toStdString());
    r.undo();
    check(r.file() == mono && r.view().frames() == kMonoFrames, "region to an OSC: Undo isn't its wave");
}

// And to an OSC with no wave, which Undo leaves with none
void regionToEmpty(TestChecks& check, const juce::File& rom, const juce::File& work, int home) {
    Rig r(rom, work, home);
    const int other = WavePage::kOscs - 1 - home;
    r.p.sampling().setFolder(r.folder);
    r.page.edits().regionTo().choice(Row::kToOther).setToggleState(true, juce::sendNotificationSync);
    r.points(kFrom, kTo, kCurrent);
    r.press(Row::kRegion);
    r.turnTo(other);
    holds(check, r, between(fileWords(r.source), kFrom, kTo), "region to an OSC with no wave");
    r.undo();
    check(!r.p.hasFileLoaded(other) && r.view().frames() == 0, "region to an OSC with no wave: Undo leaves one");
}
} // namespace

void copyWithNoFolder(TestChecks& check, const juce::File& rom, const juce::File& work) {
    Rig r(rom, work, 0);
    Row& row = r.page.edits();
    int asked = 0;
    row.askFolder = [&asked](const std::function<void(const juce::File&)>&) { ++asked; };
    check(!row.button(Row::kPaste).isEnabled() && !row.button(Row::kInsert).isEnabled() &&
              row.button(Row::kCopy).isEnabled(),
          "clipboard: Paste or Insert with nothing in it");
    r.points(kFrom, kTo, kCurrent);
    const Seen before = seenOf(r);
    r.press(Row::kCopy);
    check(asked == 0 && r.p.getStatusText().contains(juce::String(kRegionFrames) + " samples in the clipboard"),
          "copy: " + r.p.getStatusText().toStdString());
    check(seenOf(r) == before && !r.edits().canUndo(r.osc), "copy: the wave or its Undo changed");
    check(row.button(Row::kPaste).isEnabled() && row.button(Row::kInsert).isEnabled(), "copy: Paste stays at rest");
}

void clipboardChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    const juce::File mono = monoWave(work);
    constexpr int kHome = 0;
    Rig r(rom, work, kHome);
    r.p.sampling().setFolder(r.folder);
    check(!r.view().editSamples(XtWaveFunction::paste, 0), "clipboard: an edit begun with nothing in it");
    r.points(kFrom, kTo, kCurrent);
    r.press(Row::kCopy);
    pasted(check, r);
    insertedElsewhere(check, r, mono);
    filled(check, r);
    regionToFile(check, r);
    regionToOsc(check, r, mono);
    regionToEmpty(check, rom, work, WavePage::kOscs - 1 - kHome);
}
} // namespace SampleEditRigged
