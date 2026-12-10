#pragma once
// What the WAVE page's checks share (EditorWavePageTest.cpp, v479; EditorWaveCutTest.cpp, v480; EditorWaveZoomTest.cpp,
// v484; EditorWaveEventHelpTest.cpp, v657)
#include "EditorTest.h"
#include "TestControls.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiWavePage.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace WavePageTest {

inline constexpr auto kWait = std::chrono::milliseconds(50);
inline constexpr int kWaits = 600;   // 30 s for an encode

inline bool waitFor(const std::function<bool()>& done) {
    for (int i = 0; i < kWaits && !done(); ++i) std::this_thread::sleep_for(kWait);
    return done();
}

inline bool saysNow(VSynthEmuProcessor& p, const char* message) {
    return p.getStatusText().contains(message);
}

// The processor's status come to say `message`, waited for (EditorWaveEventTest.cpp's, v481; shared by v485)
inline bool comesToSay(VSynthEmuProcessor& p, const char* message) {
    return waitFor([&] { return saysNow(p, message); });
}

// XtSynth's own loop end from the controls the processor plays from (XtSynth::waveLoop's reading of the OSC's Loop
// Start and End: a share of the last frame, rounded)
inline long played(float share, long frames) {
    return std::lround((double)std::clamp(share, 0.0f, 1.0f) * (double)(frames - 1));
}

// The WAVE page shown with a test wave of `seconds` loaded into OSC 1, a PCM OSC, OSC 1 shown; none without the page
inline WavePage* pageWithWave(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, int seconds,
                              TestChecks& check) {
    auto* page = shownPage<WavePage>(ed, Blocks::kWavePage, check);
    if (page == nullptr) return nullptr;
    setParam(p, Params::kOscType, 1.0f);
    p.loadFile(writeTestWave(folder, seconds), 0);
    page->showOsc(0);
    const long frames = page->view(0).frames();
    check(frames == seconds * 44100L, "the page's wave has " + std::to_string(frames) + " frames");
    return page;
}

// An event edited at a frame through the page's buttons, Current put there first (EditorWaveEventTest.cpp's, v481;
// shared by v657's EditorWaveEventHelpTest.cpp)
inline void clickAt(WavePage& page, WavePage::Button b, long frame) {
    page.view(0).setCurrent(frame);
    page.button(b).onClick();
}

inline bool has(const std::vector<long>& events, long frame) {
    return std::ranges::find(events, frame) != events.end();
}

// v657's (EditorWaveEventHelpTest.cpp): the event buttons usable or greyed, and the wave's line saying why where
// they're greyed; each edit's result on the status line, several in one encode counted; a click on a ▼ putting Current
// on its event exactly, one under it not, and Start's line giving way to a ▼ on it.  On the page's BACKING wave
// (`found` its events as the encode found them), and on a V-Synth wave cut, which plays as LITE
void eventButtonsUsable(WavePage& page, bool usable, TestChecks& check);
void eventEditsSaid(WavePage& page, VSynthEmuProcessor& p, const std::vector<long>& found, TestChecks& check);
void markClicked(WavePage& page, VSynthEmuProcessor& p, const std::vector<long>& found, TestChecks& check);

// Whether the view draws its Playing line at `frame`: the key's Playing colour there, half way down the wave
// (EditorWavePlayTest.cpp's, v485; shared by v696's EditorWavePreviewTest.cpp)
inline bool drawnPlayingAt(WaveEditView& v, long frame) {
    const juce::Image shot = v.createComponentSnapshot(v.getLocalBounds());
    const auto at = juce::Point<float>(v.xOf(frame), (float)v.getHeight() / 2.0f).toInt();
    return shot.getPixelAt(at.x, at.y) == WaveEditView::colourOf(WaveEditView::Mark::playing);
}

// `checks` run on the WAVE page with the BACKING notes wave (writeNotes, below) in OSC 1 at Encode Depth 100, Playback
// Mode `c.mode`, OSC 2 off, Start Offset 0, Vari on, its encode done and at least kFewestSteps steps found; not run,
// and said by `c.who`, where it didn't come; then OSC 2's switch as it was and the encode's and the mode's defaults put
// back (EditorWaveStepTest.cpp's, v690; shared by v696's EditorWavePreviewTest.cpp)
inline constexpr int kFewestSteps = 5;
struct NotesCase {
    float mode;
    std::string who;
};
void onNotesWave(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, const NotesCase& c,
                 TestChecks& check, const std::function<void(WavePage&)>& checks);

// A drag of `p` from its handle to the x of `frame`, released there
inline void dragTo(WaveEditView& v, WaveEditView::Point p, long frame) {
    const auto from = v.handle(p);
    LayoutCheck::dragFrom(v, from, { v.xOf(frame), from.y });
}

// 4 s of notes half a second apart, each from near silence (a 220 Hz sine falling to 1/150 by the next): attacks the
// detection finds, where TestWave.h's line of notes, never quieter than 0.6 of its peak, has none at depth 100
// (EditorWaveEventTest.cpp's, v481; shared by v690's EditorWaveStepTest.cpp)
inline juce::File writeNotes(const juce::File& folder) {
    constexpr int kRate = 44100;
    constexpr int kFrames = 4 * kRate;
    juce::AudioBuffer<float> audio(1, kFrames);
    for (int i = 0; i < kFrames; ++i) {
        const double t = (double)i / kRate;
        const double env = std::exp(-10.0 * std::fmod(t, 0.5));
        audio.setSample(0, i, (float)(0.5 * env * std::sin(2.0 * std::numbers::pi * 220.0 * t)));
    }
    const juce::File file = folder.getChildFile("event_notes.wav");
    return writeWav(file, audio, kRate, 16) ? file : juce::File();
}

} // namespace WavePageTest
