#pragma once
// What VSynthEmuSampleEditTest's files share (v727's, out of SampleEditTest.cpp in v728 for the clipboard's checks): a
// processor with the image and the WAVE page, a stereo wave on the OSC tested, and the row's buttons pressed
#include "SampleEditLaws.h"
#include "WavePageTest.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginWaveEdit.h"

namespace SampleEditRigged {
using namespace WavePageTest;
using namespace SampleEditLaws;
using Row = SampleEditRow;
using Point = WaveEditView::Point;
inline constexpr int kRate = 44100;
inline constexpr int kAlternate = 2;   // Loop Mode, which the backward loop plays by with none of its own

struct Rig {
    VSynthEmuProcessor p;
    WavePage page { p };
    int osc;   // the one the page shows
    juce::File work, folder, source;

    Rig(const juce::File& rom, const juce::File& at, int on)
        : osc(on), work(at), folder(at.getChildFile("Samples " + juce::String(on))),
          source(at.getChildFile("007 Tones.wav")) {
        constexpr float kPcm = 1.0f, kLite = 4.0f;
        folder.createDirectory();
        effectsOff(p);
        p.setRomFile(rom);
        for (int o = 0; o < WavePage::kOscs; ++o) {
            setParam(p, Params::oscId(o, Params::kOscType), kPcm);
            setParam(p, Params::oscId(o, Params::kEncodeType), kLite);
            setParam(p, Params::oscId(o, Params::kLoopMode), static_cast<float>(kAlternate));
        }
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
        turnTo(osc);
    }
    void turnTo(int o) {
        osc = o;
        page.showOsc(o);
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

// A number typed over its bar, and the field left
inline void typeInto(TypedValue& typed, const juce::String& text) {
    typed.open();
    typed.field().setText(text);
    typed.field().onReturnKey();
    typed.field().onEscapeKey();
}

// What Undo should bring back
struct Seen {
    juce::File file;
    PluginWaveEdit edit;
    std::array<long, 6> at;
    bool operator==(const Seen&) const = default;
};
inline Seen seenOf(Rig& r) {
    const WaveEditView& v = r.view();
    return { r.file(), PluginWaveEdits::edit(r.p, r.osc),
             { v.frames(), v.at(Point::fwdStart), v.at(Point::fwdEnd), v.at(Point::editStart), v.at(Point::editEnd),
               v.at(Point::current) } };
}

// The clipboard and Region (SampleEditClipboardTest.cpp, v728), each on processors of its own: Copy with no samples
// folder chosen yet, so before the others; then the rest
void copyWithNoFolder(TestChecks& check, const juce::File& rom, const juce::File& work);
void clipboardChecks(TestChecks& check, const juce::File& rom, const juce::File& work);
// The SAMPLE screens' aids (SampleEditAidsTest.cpp, v729)
void aidsChecks(TestChecks& check, const juce::File& rom, const juce::File& work);
// The wave's Information (SampleInfoTest.cpp, v730)
void infoChecks(TestChecks& check, const juce::File& rom, const juce::File& work);
} // namespace SampleEditRigged
