#pragma once
// The WAVES page's body as it's laid out and drawn (v811; UiVc2WavesCard.h, which decides what it shows and does): the
// list down the left; at the right the chosen wave's picture, a line of buttons on that wave alone, a line of the tools
// that take another number, that number's box before them, and the words under both.
#include "UiVc2PcmDisplay.h"
#include "UiVc2WaveList.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <utility>
#include <vector>

class Vc2WavesView final : public juce::Component {
public:
    explicit Vc2WavesView(Vc2PcmDisplay::Source source);
    ~Vc2WavesView() override;
    // What a button is lit by: whether a change can be made, the wave chosen and whether it's there and can be heard,
    // and the box's number
    struct State {
        bool idle = false, filled = false, heard = false;
        int chosen = 0, to = 0;
    };
    enum class Line { wave, tools };
    struct Button {
        Line line;
        const char* name;
        int width;
        const char* tip;
        std::function<void()> does;
        bool (*lit)(const State&);
    };
    juce::TextButton& add(Button b);
    void light(const State& s);
    // The library's rows, in the list and in the box
    void show(const Vc2WaveLibrary& library, const std::set<int>& played);
    // The picture again, when the wave chosen or the library moved, `seq` its number (PluginVc2Waves)
    void draw(uint64_t seq);
    void say(const juce::String& about, const juce::String& change);
    Vc2WaveList& list() { return list_; }
    juce::ComboBox& to() { return to_; }
    Vc2PcmDisplay& picture() { return picture_; }
    const juce::String& about() const { return about_; }
    const juce::String& change() const { return change_; }
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Made {
        std::unique_ptr<juce::TextButton> button;
        Line line;
        int width;
        bool (*lit)(const State&);
    };
    void nameNumbers();   // the box's items, by the list's rows
    void layLine(Line line, juce::Rectangle<int> r);
    Vc2WaveList list_;
    juce::ComboBox to_;
    Vc2PcmDisplay picture_;
    std::vector<Made> buttons_;
    juce::Rectangle<int> pictureArea_, aboutArea_, changeArea_;
    std::pair<int, uint64_t> drawn_ {};   // the number and the library last drawn
    juce::String about_, change_;
};
