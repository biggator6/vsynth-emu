// What each of the WAVE page's SAMPLE edits should leave of a stereo wave (SampleEditLaws.h, v727)
#include "SampleEditLaws.h"
#include "TestWave.h"
#include <algorithm>
#include <climits>
#include <cstdlib>

namespace SampleEditLaws {
namespace {
constexpr double kFullScale = 32768.0;

Words cutOut(const Words& was) {   // the region's last frame stays, the wave's last goes
    Words out(was.begin(), stereoFrame(was, kFrom));
    out.insert(out.end(), stereoFrame(was, kTo), was.end() - 2);
    return out;
}

Words normalized(const Words& was) {   // the region but its last frame, its peak at the percent asked for
    const auto region = std::span(was).subspan(static_cast<size_t>(kFrom) * 2, static_cast<size_t>(kTo - kFrom) * 2);
    int peak = 1;
    for (const int v : region) peak = std::max(peak, std::abs(v));
    Words out(was.begin(), stereoFrame(was, kFrom));
    for (const int v : region) out.push_back(static_cast<int>(v * (kPercentAsked / 100.0) * kFullScale / peak));
    out.insert(out.end(), stereoFrame(was, kTo), was.end());
    return out;
}

Words turned(const Words& was) {   // whole frames, all of an odd count of them
    Words out(was.begin(), stereoFrame(was, kFrom));
    for (long i = kTo; i >= kFrom; --i) out.insert(out.end(), stereoFrame(was, i), stereoFrame(was, i + 1));
    out.insert(out.end(), stereoFrame(was, kTo + 1), was.end());
    return out;
}

Words faded(const Words& was) {   // the whole wave's ends; the fade out from the last frame's left down
    Words out = was;
    const size_t last = out.size() - 2;
    for (size_t i = 0; i < 2 * static_cast<size_t>(kFadeAsked); ++i) {
        const double gain = static_cast<double>(i / 2) / kFadeAsked;
        out[i] = static_cast<int>(was[i] * gain);
        out[last - i] = static_cast<int>(was[last - i] * gain);
    }
    return out;
}

Words mixed(const Words& was) {
    Words out;
    for (size_t i = 0; i < was.size(); i += 2) out.push_back((was[i] + was[i + 1]) / 2);
    return out;
}

Words silenced(const Words& was) {
    Words out(was.begin(), stereoFrame(was, kFrom));
    out.resize(static_cast<size_t>(kTo + 1) * 2, 0);
    out.insert(out.end(), stereoFrame(was, kTo + 1), was.end());
    return out;
}

Words widened(const Words& was) {
    Words out(was.begin(), stereoFrame(was, kCurrent));
    out.resize(static_cast<size_t>(kCurrent + kInserted) * 2, 0);
    out.insert(out.end(), stereoFrame(was, kCurrent), was.end());
    return out;
}

using Row = SampleEditRow;
constexpr std::array<Law, Row::kEdits> kLaws { {
    { Row::kCut, "Cut", 0, cutOut, -(kTo - kFrom + 1) },
    { Row::kNormalize, "Normalize", 1, normalized, 0 },
    { Row::kReverse, "Reverse", 0, turned, 0 },
    { Row::kTrim, "Trim", 1, faded, 0 },
    { Row::kLrMix, "LR-Mix", 0, mixed, 0, 1 },
    { Row::kClear, "Clear", 0, silenced, 0 },
    { Row::kZeroInsert, "Zero Insert", 0, widened, kInserted },
} };
} // namespace

std::span<const Law> all() {
    return kLaws;
}

Words fileWords(const juce::File& f) {
    const juce::AudioBuffer<float> audio = readWav(f);
    Words out;
    for (int i = 0; i < audio.getNumSamples(); ++i)
        for (int c = 0; c < audio.getNumChannels(); ++c)
            out.push_back(juce::roundToInt(audio.getSample(c, i) * static_cast<float>(kFullScale)));
    return out;
}

int furthest(std::span<const int> a, std::span<const int> b) {
    if (a.size() != b.size()) return INT_MAX;
    int most = 0;
    for (size_t i = 0; i < a.size(); ++i) most = std::max(most, std::abs(a[i] - b[i]));
    return most;
}
} // namespace SampleEditLaws
