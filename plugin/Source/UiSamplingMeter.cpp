// The SAMPLING page's bars (UiSamplingMeter.h, v721)
#include "UiSamplingMeter.h"
#include "UiLook.h"
#include "UiParts.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>

namespace {
constexpr int kDbW = 64, kBarGap = 6;
constexpr int kMarkW = 2;
constexpr float kFloorDb = -60.0f;   // the bars' left end
constexpr float kFall = 0.7f;        // a level's share kept from one read to the next
constexpr float kFull = 0.999f;      // a level that has met the word's end

float meterDb(float level) {
    return juce::Decibels::gainToDecibels(level, kFloorDb);
}

float shareOf(float db) {   // of a bar's width
    return juce::jlimit(0.0f, 1.0f, 1.0f - db / kFloorDb);
}
}

void SamplingMeter::show(const std::array<float, XtTake::kMeters>& now, bool live) {
    std::array<float, XtTake::kMeters> next {};
    for (size_t side = 0; live && side < now.size(); ++side) next[side] = std::max(now[side], levels_[side] * kFall);
    if (next == levels_) return;
    levels_ = next;
    repaint();
}

void SamplingMeter::mark(std::optional<float> decibels) {
    if (decibels == mark_) return;
    mark_ = decibels;
    repaint();
}

void SamplingMeter::paint(juce::Graphics& g) {
    auto r = getLocalBounds();
    const auto bars = r.withTrimmedRight(kDbW);
    const int h = (r.getHeight() - kBarGap) / XtTake::kMeters;
    const Ui::TextStyle style { Look::mono(11.0f), Look::label, juce::Justification::centredRight };
    for (const float level : levels_) {
        auto row = r.removeFromTop(h);
        r.removeFromTop(kBarGap);
        const float db = meterDb(level);
        const juce::String text = db <= kFloorDb ? juce::String("-") : juce::String(db, 1) + " dB";
        Ui::drawText(g, text, row.removeFromRight(kDbW), style);
        const auto bar = row.toFloat();
        Ui::fillRounded(g, bar, Look::field, 3.0f);
        Ui::fillRounded(g, bar.withWidth(bar.getWidth() * shareOf(db)), level >= kFull ? Look::warning : Look::accent, 3.0f);
    }
    if (!mark_) return;
    g.setColour(Look::text);
    const int at = juce::roundToInt(static_cast<float>(bars.getWidth() - kMarkW) * shareOf(*mark_));
    g.fillRect(bars.withX(at).withWidth(kMarkW));
}
