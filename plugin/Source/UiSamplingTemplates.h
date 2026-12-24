#pragma once
// The SAMPLING page's templates (v725; research/UI_DESIGN.md {#sampling-page}): the eight by name, one chosen, on the
// title line of the card of the settings they hold; Name..., over the chosen one's; Load... and Save..., a V-Synth
// project's eight, asked before any are replaced; Factory, the XT's own eight.  What came of a press is said on the page.
#include "PluginProcessor.h"
#include "UiAsk.h"
#include "UiParts.h"
#include <array>
#include <functional>
#include <memory>

class SamplingTemplateBar : public juce::Component {
public:
    using Said = std::function<void(const juce::String& line, bool refused)>;   // after each press, empty for no more
    // `group`: a free radio group
    SamplingTemplateBar(VSynthEmuProcessor& p, int group, Said said);
    enum Button : size_t { kName, kLoad, kSave, kFactory, kButtons };
    juce::Button& button(Button b) { return *buttons_[b]; }
    Ui::Segmented& names() { return *names_; }
    Ui::Renamer& renamer() { return renamer_; }
    static int width();
    void show(bool rests);   // the names as they are, none of it pressed while it rests, or before there are any
    void resized() override;

    Ui::Ask ask = Ui::askByAlert;
    // How a project's folder is chosen (a file dialog; the checks' own): none chosen, not answered
    std::function<void(const juce::String& title, std::function<void(const juce::File& project)>)> chooseProject;

private:
    void load();
    void save();
    void factory();
    // After a yes, with the bar still there
    void replacing(const juce::String& question, std::function<void()> then);
    VSynthEmuProcessor& processor_;
    Said said_;
    std::unique_ptr<Ui::Segmented> names_;
    std::array<std::unique_ptr<juce::TextButton>, kButtons> buttons_;
    Ui::Renamer renamer_;
    std::unique_ptr<juce::FileChooser> chooser_;
};
