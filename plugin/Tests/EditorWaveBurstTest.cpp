// v706: a burst of event edits made faster than the encode runs costs about one encode, not one an edit.  The pool
// has one thread (PluginProcessor.h's encodePool_), and an encode a newer one had replaced ran to its end before the
// newer one began, so each edit of a burst added one encode's time to the wait for the last
// (research/HARDWARE_FIRMWARE.md {#encode-superseded}).  On the BACKING notes wave (onNotesWave): one edit's encode
// timed, then kBurst adds in a row, each in the middle of a step of its own, made through the page's Add button with
// no wait between them; all done within kAllowed times the one, each added event then played, and the status line
// counting the burst, as the last encode judges them all.
#include "WavePageTest.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace WavePageTest;

namespace {

constexpr int kBurst = 4;          // the edits in a row, after the one timed
constexpr double kAllowed = 2.5;   // the burst's wait in the one edit's: an encode for each would take kBurst of them
constexpr float kStepMode = 2.0f;  // Playback Mode STEP, as the notes wave's other checks play it [FW]

// The seconds from `edit` until the status no longer says an encode is under way
double secondsEncoding(VSynthEmuProcessor& p, const std::function<void()>& edit) {
    const auto from = std::chrono::steady_clock::now();
    edit();
    waitFor([&] { return !saysNow(p, "Encoding"); });
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

// The middle of the wave's step `k`, between its found events
long middleOf(const std::vector<long>& found, size_t k) {
    return (found[k] + found[k + 1]) / 2;
}

void burstEncodedOnce(WavePage& page, VSynthEmuProcessor& p, TestChecks& check) {
    const std::vector<long> found = page.view(0).events();
    if (found.size() < (size_t)kBurst + 2) {
        check(false, "burst: the notes wave has " + std::to_string(found.size()) + " events, too few for its steps");
        return;
    }
    const double one = secondsEncoding(p, [&] { clickAt(page, WavePage::kAddEvent, middleOf(found, 0)); });
    const double burst = secondsEncoding(p, [&] {
        for (size_t k = 1; k <= (size_t)kBurst; ++k) clickAt(page, WavePage::kAddEvent, middleOf(found, k));
    });
    check(burst <= kAllowed * one, "burst: " + std::to_string(kBurst) + " event edits in a row took " +
                                       std::to_string(burst) + " s, one edit's encode " + std::to_string(one) +
                                       " s: the encodes they replaced ran on");
    std::printf("burst: %d event edits in a row encoded in %.2f s, one edit in %.2f s\n", kBurst, burst, one);
    page.refresh();
    for (size_t k = 0; k <= (size_t)kBurst; ++k)
        check(has(page.view(0).events(), middleOf(found, k)),
              "burst: the event added at " + std::to_string(middleOf(found, k)) + " doesn't play");
    check(saysNow(p, (std::to_string(kBurst) + " event edits taken").c_str()),
          "burst: the status doesn't count the burst's edits: " + p.getStatusText().toStdString());
}

} // namespace

void waveBurstChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check) {
    onNotesWave(ed, p, folder, { kStepMode, "burst" }, check,
                [&](WavePage& page) { burstEncodedOnce(page, p, check); });
}
