// The VC-2 PCM OSC's display: see UiVc2PcmDisplay.h (v704).
#include "UiVc2PcmDisplay.h"
#include "PluginVc2Waves.h"
#include "UiLook.h"
#include "UiParts.h"
#include "UiWaveDisplay.h"
#include "Vc2WavesInUse.h"
#include <limits>

namespace {
constexpr int kLineH = 16;                     // a line of words, as the OSC panel's others
constexpr float kTitlePoints = 11.0f, kNotePoints = 10.0f;
constexpr double kXtRate = 44100.0;            // [FW] the library's samples' rate
constexpr float kFullScale = 32768.0f;         // a 16-bit frame's
constexpr const char* kTypeNames[] = { "LITE", "SOLO", "", "BACKING", "", "ENSEMBLE" };   // by vpsc type, as the encodes

juce::String typeName(int type) {
    return type >= 0 && type < (int)std::size(kTypeNames) ? juce::String(kTypeNames[type]) : juce::String(type);
}

// A sample's 16-bit frames, its channels mixed, ±1
std::vector<float> channelsMixed(const Vc2WaveShown& s) {
    const size_t channels = (size_t)s.channels, n = s.frames.size() / channels;
    std::vector<float> mono(n);
    for (size_t i = 0; i < n; ++i) {
        float sum = 0.0f;
        for (size_t c = 0; c < channels; ++c) sum += (float)s.frames[i * channels + c];
        mono[i] = sum / ((float)channels * kFullScale);
    }
    return mono;
}
} // namespace

Vc2PcmDisplay::Vc2PcmDisplay() : Vc2PcmDisplay(Source { vc2WavesShared, vc2WavesStatus }) {}

Vc2PcmDisplay::Vc2PcmDisplay(Source source) : source_(std::move(source)) {}

Vc2PcmDisplay::Words Vc2PcmDisplay::words(int number, const juce::String& text) {
    make(number);
    const juce::String title = "Wave " + text;
    if (waves_ == nullptr) return { title, "The VC-2's wave library: " + juce::String(source_.status()) };
    if (!shown_) return { title, "No wave at this number in the VC-2's library" };
    const juce::String named = title + "  " + juce::String(shown_->name);
    if (!shown_->sample) return { named, "No sample at C4, velocity 127" };
    if (!vc2WaveTypeDrawn(shown_->type))
        return { named, "Its sample is " + typeName(shown_->type) + ": its first band isn't its audio, so not drawn" };
    return { named, {} };
}

const std::optional<Vc2WaveShown>& Vc2PcmDisplay::shown(int number) {
    make(number);
    return shown_;
}

Vc2PcmDisplay::Source vc2SessionWaves(const PluginVc2Waves& waves) {
    return { [&waves] { return waves.waves(); }, vc2WavesStatus };
}

const PluginWaveView* Vc2PcmDisplay::view(int number) {
    make(number);
    return view_.get();
}

juce::String Vc2PcmDisplay::state(int number) const {
    const auto waves = source_.waves();
    const juce::String loaded = waves == waves_ ? "as drawn" : "loaded";   // v810: others than the last drawn
    return juce::String(number) + "|" + (waves != nullptr ? loaded : juce::String(source_.status()));
}

void Vc2PcmDisplay::paint(juce::Graphics& g, juce::Rectangle<int> area, int number, const juce::String& text,
                          juce::Colour colour) {
    const Words w = words(number, text);
    Ui::drawText(g, w.title, area.removeFromTop(kLineH), { Look::sans(kTitlePoints), Look::label });
    if (w.note.isNotEmpty())
        Ui::drawText(g, w.note, area.removeFromTop(kLineH), { Look::sans(kNotePoints), Look::muted });
    if (view_) WaveDisplay::paintWave(g, area.toFloat(), *view_, {}, colour);
}

void Vc2PcmDisplay::make(int number) {
    const auto waves = source_.waves();
    if (number == number_ && waves == waves_) return;
    number_ = number;
    waves_ = waves;
    shown_.reset();
    view_.reset();
    if (waves == nullptr || number < 0 || number > std::numeric_limits<uint16_t>::max()) return;
    shown_ = vc2WaveShown(*waves, static_cast<uint16_t>(number), kKey, kVelocity);
    if (shown_ && !shown_->frames.empty())
        view_ = std::make_unique<PluginWaveView>(PluginWaveView::of(channelsMixed(*shown_), kXtRate));
}
