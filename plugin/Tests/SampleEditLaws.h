#pragma once
// What each of the WAVE page's SAMPLE edits should leave of a stereo wave, for VSynthEmuSampleEditTest (v727), worked
// out here from the wave's own samples by the manual's words (pp. 116-117) and HARDWARE_FIRMWARE.md {#sample-edit}
#include "../Source/UiSampleEditRow.h"
#include <array>
#include <span>
#include <vector>

namespace SampleEditLaws {
// The wave tested, its Edit region and Current, and a loop past them; and the numbers typed
inline constexpr int kFrames = 22050;
inline constexpr long kFrom = 6000, kTo = 12000, kCurrent = 3000, kLoopFrom = 14000, kLoopTo = 20000;
inline constexpr int kPercentAsked = 50, kFadeAsked = 40, kInserted = 100;

using Words = std::vector<int>;   // a wave's samples as 16-bit words, its channels in turn
Words fileWords(const juce::File& f);
// The first word of a stereo wave's frame
inline Words::const_iterator stereoFrame(const Words& w, long frame) {
    return w.begin() + static_cast<std::ptrdiff_t>(frame) * 2;
}
// The furthest a word of one is from the other's; more than any for waves of other lengths
int furthest(std::span<const int> a, std::span<const int> b);

struct Law {
    SampleEditRow::Button button;
    const char* name;
    int off;                           // the furthest a word may be, where the XT's gain rounds
    Words (*made)(const Words& was);
    long loopMoves;                    // what the forward loop moves by
    int channels = 2;                  // the wave's after it
};
std::span<const Law> all();
} // namespace SampleEditLaws
