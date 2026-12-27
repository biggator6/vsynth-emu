// A SHAPER page card's eight controls: see UiShaperControls.h (v743).
#include "UiShaperControls.h"
#include "PluginProject.h"
#include "PluginShaperIds.h"
#include "UiLook.h"

namespace {
constexpr int kNameH = 14, kWaveCells = 2;
constexpr float kNameSize = 10.0f, kFaintEmpty = 0.4f;
} // namespace

ShaperWaves::ShaperWaves(VSynthEmuProcessor& p, int osc, const juce::String& name) : processor_(p), osc_(osc) {
    Look::setTextLook(name_, Look::sans(kNameSize, "Semibold"), Look::label, juce::Justification::centredLeft);
    name_.setText(name, juce::dontSendNotification);
    box_.setTitle(name);
    box_.getProperties().set(Look::editorsOwn, true);
    auto waves = PluginShaper::waveFolder().findChildFiles(juce::File::findFiles, false);
    waves.sort();
    for (const juce::File& wave : waves) {
        const auto number = slotOfFile(wave);
        if (!number) continue;
        box_.addItem(wave.getFileNameWithoutExtension(), *number);
        files_.add(wave.getFileName());
    }
    box_.onChange = [this] {
        if (box_.getSelectedId() > 0) (void)PluginShaper::setWave(processor_, osc_, box_.getSelectedId());
    };
    addAndMakeVisible(box_);
    addAndMakeVisible(name_);
    refresh();
}

void ShaperWaves::refresh() {
    const juce::String playing = processor_.getLoadedFileName(osc_);
    const int item = files_.indexOf(playing);
    if (item >= 0) box_.setSelectedItemIndex(item, juce::dontSendNotification);
    else if (box_.getText() != playing) box_.setText(playing, juce::dontSendNotification);
}

void ShaperWaves::resized() {
    auto r = getLocalBounds();
    name_.setBounds(r.removeFromTop(kNameH));
    box_.setBounds(r);
}

ShaperKnob shaperKnob(const XtShaperControl& control, const std::string& label) {
    return { shaperParameter(control.id, control.line), juce::String(label).replaceCharacter('\n', ' ').trim() };
}

juce::String shaperWaveKey(int osc) {
    return "shaperWave" + juce::String(osc);
}

std::unique_ptr<ControlGrid> shaperGrid(VSynthEmuProcessor& p, const std::vector<XtShaperControl>& rows,
                                        const ShaperKnobs& knobs) {
    ControlGrid::Rows made;
    for (const ShaperKnob& knob : knobs)
        if (knob.parameter) made.emplace_back(*knob.parameter, knob.label);
    auto grid = std::make_unique<ControlGrid>(p.apvts, made);
    for (size_t i = 0; i < knobs.size(); ++i) {
        if (knobs[i].parameter) continue;
        if (const auto osc = shaperWaveOsc(rows[i].id)) {
            auto waves = std::make_unique<ShaperWaves>(p, *osc, knobs[i].label);
            grid->insert(i, std::move(waves), shaperWaveKey(*osc), kWaveCells, Field::kHeight);
            continue;
        }
        auto none = std::make_unique<juce::Label>();
        Look::setTextLook(*none, Look::sans(kNameSize), Look::muted);
        none->setText("not assigned", juce::dontSendNotification);
        none->setAlpha(kFaintEmpty);
        grid->insert(i, std::move(none), {}, 1, Field::kHeight);
    }
    return grid;
}
