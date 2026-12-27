#pragma once
// The panel's zone at the page bar's right end (v684; research/UI_DESIGN.md, "The window"): ‹ ZONE 03 › in the zone's
// colour, as the XT shows its zone at its screen's top right and SHIFT + cursor moves it.  An arrow asks for the zone
// before or after (onSelect); none past zone 1 or zone 16.  While a switch would be refused (a wave encoding) both
// arrows are off, the zone greyed, and the reason the arrows' tooltip.  The V-Synth mode's alone: the VC-2 has its two
// zones' chips (d-3).  v733: in Rhythm mode ‹ KEY C#4 ›, a kit's key, in its patch's colour, from C2 to C7.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class VSynthEmuProcessor;

class ZoneSelector : public juce::Component {
public:
    ZoneSelector();
    std::function<void(int at)> onSelect;
    // Where the panel is, a zone of a patch or a key of a kit, of which first to last there are, its name and colour;
    // and whether a switch can be made now
    struct Shown {
        int at = 0, first = 0, last = 0;
        juce::String name;
        juce::Colour colour;
        bool free = true;
        bool operator==(const Shown&) const = default;
    };
    static Shown ofPanel(VSynthEmuProcessor& p);
    void show(const Shown& shown, const juce::String& why);   // `why` a switch can't be; repainted on a change only
    int zone() const { return shown_.at; }
    juce::String name() const { return shown_.name; }
    juce::Button& before() { return before_; }
    juce::Button& after() { return after_; }
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::TextButton before_ { juce::String::fromUTF8("\xe2\x80\xb9") };   // ‹
    juce::TextButton after_ { juce::String::fromUTF8("\xe2\x80\xba") };    // ›
    Shown shown_;
    void ask(int step);
};
