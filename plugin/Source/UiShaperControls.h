#pragma once
// A SHAPER page card's eight controls (v743; research/UI_DESIGN.md {#shaper-page}): the template's knobs or its
// switches, each made as its parameter is (ControlGrid), in the XT's order.  A Wave Number is a box of the factory
// project's waves (PluginShaper::setWave); a control the template leaves unassigned keeps its place, empty.
#include "PluginProcessor.h"
#include "PluginShaper.h"
#include "UiControlGrid.h"
#include "UiShaperPad.h"
#include <memory>
#include <vector>

// An OSC's wave, out of the factory project's, by its number
class ShaperWaves : public juce::Component {
public:
    ShaperWaves(VSynthEmuProcessor& p, int osc, const juce::String& name);
    juce::ComboBox& box() { return box_; }
    void refresh();   // the wave the OSC plays now, none of the project's shown as its own name
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    const int osc_;
    juce::ComboBox box_;
    juce::Label name_;
    juce::StringArray files_;   // by the box's items
};

// The rows of a list as controls: the parameter each is, and its name on one line
ShaperKnob shaperKnob(const XtShaperControl& control, const std::string& label);

// `rows` in a grid; `labels` a row's each
std::unique_ptr<ControlGrid> shaperGrid(VSynthEmuProcessor& p, const std::vector<XtShaperControl>& rows,
                                        const ShaperKnobs& knobs);
// The ID a wave box has in its grid
juce::String shaperWaveKey(int osc);
