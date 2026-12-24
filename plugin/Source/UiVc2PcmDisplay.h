#pragma once
// The VC-2 PCM OSC's display (v704; UiVc2Rack's paintVc2Display): its Wave Number and the library's name of it over the
// picture of the sample C4 plays at velocity 127 (Vc2WaveShown; the key and velocity the user took, 2026-12-15, "Yes,
// after v703"), in the OSC's colour as D draws a loaded wave (WaveDisplay::paintWave); or why there's none: the library
// not loaded (its load's status, Vc2WavesInUse.h), no wave at the number, a sample whose type keeps no audio to draw.
// Made again only when the number or the library moves.  Message thread.
#include "PluginWaveView.h"
#include "Vc2WaveShown.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>

class Vc2PcmDisplay {
public:
    static constexpr uint8_t kKey = 60, kVelocity = 127;
    // Where the loaded waves and their load's state come from: the process's (vc2Waves(), vc2WavesStatus()), from v810 a
    // session's (PluginVc2Waves), or a check's
    struct Source {
        std::function<std::shared_ptr<const Vc2LoadedWaves>()> waves;
        std::function<std::string()> status;
    };
    Vc2PcmDisplay();
    explicit Vc2PcmDisplay(Source source);
    // The words it draws for Wave Number `number`, `text` as the Wave Number's control shows it: the line over the picture,
    // and the one under it, empty for none
    struct Words {
        juce::String title, note;
    };
    Words words(int number, const juce::String& text);
    // v811: the sample it draws the number from; none with no wave there, or no library
    const std::optional<Vc2WaveShown>& shown(int number);
    // The picture it draws for the number: none when there's nothing to draw
    const PluginWaveView* view(int number);
    // What its drawing is made from, so its panel repaints when that moves: the number and the library's state
    juce::String state(int number) const;
    void paint(juce::Graphics& g, juce::Rectangle<int> area, int number, const juce::String& text, juce::Colour colour);

private:
    Source source_;
    std::optional<int> number_;   // none till the first draw
    std::shared_ptr<const Vc2LoadedWaves> waves_;   // held, so others are never taken for them
    std::optional<Vc2WaveShown> shown_;
    std::unique_ptr<PluginWaveView> view_;
    void make(int number);
};

// v811, the rack's own till then: a display of a session's waves (PluginVc2Waves), the process's load its status
class PluginVc2Waves;
Vc2PcmDisplay::Source vc2SessionWaves(const PluginVc2Waves& waves);
