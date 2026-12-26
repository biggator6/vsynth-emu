#pragma once
// Upright bars across, each a parameter to drag, filled in `mod` from its range's zero, its name under it (v453, moved out
// of the MSM's track as it was: its 16 steps, research/UI_DESIGN.md, "The pages"; and the VC-2's Scale Tune, twelve
// bars a key, research/UI_DESIGN_VC2.md, "PLAY", d-7).  A row of no parameter makes no bar.
// With Hand Draw (v742, the XT's: the MSM's steps) a stroke across sets every bar it passes to where it
// passed, those it jumped over along its line; the bars keep their wheel, double-click and MIDI learn.
#include "UiControlGrid.h"
#include <memory>
#include <optional>
#include <vector>

class UprightBars : public juce::Component {
public:
    UprightBars(Controls::State& state, const ControlGrid::Rows& rows);
    int made() const { return (int)bars_.size(); }
    juce::Slider& bar(size_t i) { return *bars_[i]; }
    void resized() override;
    // Every bar's value; all of them set as one edit, the gestures of those that change open together
    std::vector<double> values() const;
    void setValues(const std::vector<double>& to);
    void setHandDraw(bool on);
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

private:
    using Held = std::unique_ptr<juce::Slider::ScopedDragNotification>;   // a bar's gesture, open
    size_t barAt(float x) const;
    void drawTo(juce::Point<float> to);
    bool handDraw_ = false;
    std::optional<juce::Point<float>> pen_;   // where the stroke is, while there is one
    std::vector<std::unique_ptr<juce::Slider>> bars_;
    std::vector<std::unique_ptr<Controls::State::SliderAttachment>> atts_;
    std::vector<std::unique_ptr<juce::Label>> names_;
    std::vector<Held> held_;   // last: a stroke cut short closes its gestures before the bars go
};
