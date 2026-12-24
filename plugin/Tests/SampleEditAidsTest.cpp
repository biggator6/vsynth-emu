// VSynthEmuSampleEditTest's aids (v729; HARDWARE_FIRMWARE.md {#sample-edit-aids}): on the WAVE page, the point chosen by
// a press on its handle or the wave, Adjust and Zero Cross Search moving it, Length Lock on them and on a drag, and
// Original Tempo from the loop.  rom.2's sums are xt_waveaids' to check; here, that each button reaches them with the
// page's own points and samples, and that what they say is put where it belongs.
#include "SampleEditRig.h"
#include <ranges>

namespace SampleEditRigged {
namespace {
using Aids = WaveAidsRow;
constexpr long kLast = kFrames - 1;

// Both channels rising through zero together, so a stereo wave has a place to find
juce::File risingWave(const juce::File& work) {
    juce::AudioBuffer<float> audio(2, kFrames);
    for (int i = 0; i < kFrames; ++i) {
        const float s = 0.4f * std::sin(0.05f * static_cast<float>(i) + 0.3f);
        audio.setSample(0, i, s);
        audio.setSample(1, i, 0.5f * s);
    }
    const juce::File file = work.getChildFile("Rising.wav");
    writeWav(file, audio, kRate, 16);
    return file;
}

// The first frame from `from`, by `step`, the wave rises through zero at
long rising(const Words& w, long from, long step) {
    const auto at = [&](long f) { return *stereoFrame(w, f); };
    long f = from;
    while (f > 0 && f < kLast && !(at(f - 1) <= 0 && at(f) >= 0)) f += step;
    return f;
}

void push(Rig& r, Aids::Button b) {
    r.page.aids().button(b).onClick();
    r.settled();
}

void isAt(TestChecks& check, Rig& r, Point p, long want, const std::string& who) {
    const long now = r.view().at(p);
    check(now == want, who + ": at " + std::to_string(now) + ", not " + std::to_string(want));
}

// Each point named once it is pressed; Start Offset's line, no point of the XT's screens, leaves the last
void chosenByPress(TestChecks& check, Rig& r) {
    const auto named = [&](const char* want) {
        r.page.refresh();
        check(r.page.aids().point() == want, "chosen: " + r.page.aids().point().toStdString() + ", not " + want);
    };
    named("Edit Start");
    r.points(kFrom, kTo, kCurrent);
    named("Edit End");
    dragTo(r.view(), Point::fwdEnd, kLoopTo);
    named("Loop End");
    dragTo(r.view(), Point::fwdStart, kLoopFrom);
    named("Loop Start");
    dragTo(r.view(), Point::start, 500);
    named("Loop Start");
    const juce::Point<float> clear { r.view().xOf(kCurrent), r.view().handle(Point::current).y };
    LayoutCheck::dragFrom(r.view(), clear, clear);
    named("Current");
    r.view().setCurrent(kCurrent);
}

// Edit Start and Current between the loop, the region and the wave's ends
void adjusted(TestChecks& check, Rig& r) {
    r.view().choose(Point::editStart);
    push(r, Aids::kAdjustLeft);
    isAt(check, r, Point::editStart, kCurrent, "Adjust left");
    push(r, Aids::kAdjustLeft);
    isAt(check, r, Point::editStart, 0, "Adjust left again");
    push(r, Aids::kAdjustRight);
    push(r, Aids::kAdjustRight);
    isAt(check, r, Point::editStart, kCurrent, "Adjust right to Edit End, refused");
    r.view().choose(Point::fwdStart);
    push(r, Aids::kAdjustLeft);
    isAt(check, r, Point::fwdStart, kCurrent, "Adjust, the loop's start");
    isAt(check, r, Point::fwdEnd, kLoopTo, "Adjust, the loop's end");
}

void crossed(TestChecks& check, Rig& r) {
    const Words w = fileWords(r.file());
    r.view().choose(Point::fwdEnd);
    const long right = rising(w, kLoopTo + 2, 1);
    push(r, Aids::kZeroRight);
    isAt(check, r, Point::fwdEnd, right, "Zero Cross right");
    push(r, Aids::kZeroLeft);
    isAt(check, r, Point::fwdEnd, rising(w, right - 2, -1), "Zero Cross left");
    r.view().choose(Point::current);
    push(r, Aids::kZeroRight);
    isAt(check, r, Point::current, rising(w, kCurrent + 2, 1), "Zero Cross, Current");
}

// Length Lock: the other end moves as far, by a button or a drag, and stops with it at the wave's end
void lockedTogether(TestChecks& check, Rig& r) {
    push(r, Aids::kLock);
    check(r.page.aids().button(Aids::kLock).getToggleState(), "Length Lock isn't lit");
    const std::array<std::pair<Point, Point>, 3> regions { { { Point::editStart, Point::editEnd },
                                                             { Point::fwdStart, Point::fwdEnd },
                                                             { Point::bwdStart, Point::bwdEnd } } };
    for (const auto& [from, to] : regions) {
        const std::string who = "Length Lock, region " + std::to_string(static_cast<int>(from));
        const long length = r.view().at(to) - r.view().at(from);
        dragTo(r.view(), from, 1000);
        r.settled();
        check(std::abs(r.view().at(from) - 1000) < 30, who + ": its start didn't follow the drag");
        isAt(check, r, to, r.view().at(from) + length, who + ", its end");
        dragTo(r.view(), from, kLast);
        r.settled();
        isAt(check, r, to, kLast, who + ", its end at the wave's");
        isAt(check, r, from, kLast - length, who + ", its start there");
        push(r, Aids::kAdjustLeft);
        check(r.view().at(to) < kLast, who + ": Adjust moved nothing");
        isAt(check, r, from, r.view().at(to) - length, who + ", its start by Adjust");
        dragTo(r.view(), to, length + 500);
        r.settled();
        check(std::abs(r.view().at(from) - 500) < 30, who + ": its start didn't follow its end's drag");
        isAt(check, r, to, r.view().at(from) + length, who + ", its end dragged");
    }
    push(r, Aids::kLock);
    const long end = r.view().at(Point::fwdEnd);
    dragTo(r.view(), Point::fwdStart, 0);
    isAt(check, r, Point::fwdEnd, end, "Length Lock off");
}

void isTempo(TestChecks& check, Rig& r, float want, const std::string& who) {
    const float now = r.p.apvts.getRawParameterValue(Params::oscId(r.osc, Params::kOrigTempo))->load();
    check(std::abs(now - want) < 0.01f, who + ": " + std::to_string(now) + ", not " + std::to_string(want));
}

// The loop's length in beats, counted at the OSC's tempo; then by hand, the tempo set from it, and following the loop
void tempoFromLoop(TestChecks& check, Rig& r, const juce::File& other) {
    constexpr float kMinute = 60.0f * static_cast<float>(kRate), kDefault = 120.0f;
    r.load(r.source);
    dragTo(r.view(), Point::fwdStart, 0);
    dragTo(r.view(), Point::fwdEnd, kLast);
    r.settled();
    Aids& aids = r.page.aids();
    const auto counts = [&](int measures, int beat, const std::string& who) {
        const int m = juce::roundToInt(aids.value(Aids::kMeasures).getValue());
        const int b = juce::roundToInt(aids.value(Aids::kBeat).getValue());
        check(m == measures && b == beat, who + ": Meas " + std::to_string(m) + " Beat " + std::to_string(b));
    };
    isTempo(check, r, kDefault, "Original Tempo at first");
    counts(0, 1, "half a second at 120");
    typeInto(aids.typed(Aids::kBeats), "5");
    typeInto(aids.typed(Aids::kUnit), "/8");
    typeInto(aids.typed(Aids::kUnit), "3");   // no such unit: refused
    typeInto(aids.typed(Aids::kMeasures), "1");
    typeInto(aids.typed(Aids::kBeat), "-2");
    check(aids.value(Aids::kUnit).getTextFromValue(aids.value(Aids::kUnit).getValue()) == "/8", "Sign's unit typed");
    constexpr float kQuarters = 1.5f;   // three of 1/8 in the loop
    const float want = kQuarters * kMinute / static_cast<float>(kLast);
    isTempo(check, r, kDefault, "Original Tempo before it is set");
    push(r, Aids::kSetTempo);
    isTempo(check, r, want, "Original Tempo set");
    check(aids.tempo() == "Original Tempo " + juce::String(want, 2) + " BPM", "said: " + aids.tempo().toStdString());
    counts(1, -2, "the count once set");
    dragTo(r.view(), Point::fwdEnd, kLoopTo);
    r.settled();
    counts(1, -2, "the count by hand, the loop another");
    push(r, Aids::kSetTempo);
    const float shorter = kQuarters * kMinute / static_cast<float>(r.view().at(Point::fwdEnd));
    isTempo(check, r, shorter, "Original Tempo of a shorter loop");
    r.load(other);
    const int beats = juce::roundToInt(aids.value(Aids::kBeats).getValue());
    check(beats == 5 && aids.value(Aids::kBeat).getValue() >= 0.0, "another wave's isn't counted afresh");
}

void aidsOn(TestChecks& check, const juce::File& rom, const juce::File& work, int osc) {
    Rig r(rom, work, osc);
    r.load(risingWave(work));
    chosenByPress(check, r);
    adjusted(check, r);
    crossed(check, r);
    lockedTogether(check, r);
    tempoFromLoop(check, r, risingWave(work));
    r.turnTo(WavePage::kOscs - 1 - osc);
    const bool awake = std::ranges::any_of(std::views::iota(0, static_cast<int>(Aids::kButtons)), [&](int b) {
        return r.page.aids().button(static_cast<Aids::Button>(b)).isEnabled();
    });
    check(!awake, "the aids' buttons aren't at rest on an OSC with no wave");
}
} // namespace

void aidsChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    for (int osc = 0; osc < WavePage::kOscs; ++osc) aidsOn(check, rom, work, osc);
}
} // namespace SampleEditRigged
