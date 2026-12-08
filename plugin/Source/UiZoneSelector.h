#pragma once
// The panel's zone at the page bar's right end (v684; research/UI_DESIGN.md, "The window"): ‹ ZONE 03 › in the zone's
// colour, as the XT shows its zone at its screen's top right and SHIFT + cursor moves it.  An arrow asks for the zone
// before or after (onSelect); none past zone 1 or zone 16.  While a switch would be refused (a wave encoding) both
// arrows are off, the zone greyed, and the reason the arrows' tooltip.  The V-Synth mode's alone: the VC-2 has its two
// zones' chips (d-3).
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class ZoneSelector : public juce::Component {
public:
    ZoneSelector();
    std::function<void(int zone)> onSelect;
    // The zone the parameters show, and whether a switch can be made now (why not, if not); repainted on a change only
    void show(int zone, bool free, const juce::String& why);
    int zone() const { return zone_; }
    juce::Button& before() { return before_; }
    juce::Button& after() { return after_; }
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::TextButton before_ { juce::String::fromUTF8("\xe2\x80\xb9") };   // ‹
    juce::TextButton after_ { juce::String::fromUTF8("\xe2\x80\xba") };    // ›
    int zone_ = 0;
    bool free_ = true;
    void ask(int step);
};
