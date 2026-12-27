// VSynthEmuEditorTest's checks of the SAMPLING page's templates (EditorTest.h; v725): the eight by name on their card,
// inside it; one chosen, its settings the rows'; Name... over the chosen one's; Load..., Save... and Factory asked
// before any are replaced, a no leaving them; what came of it said, a refusal in its colour; none of it live while a
// take is under way.  What is kept and written is VSynthEmuSamplingTest's to check.
#include "EditorTest.h"
#include "TestMidi.h"
#include "../Source/UiSamplingPage.h"
#include <string>

namespace {
constexpr int kMic = 0, kResampl = 3;
using Templates = SamplingTemplateBar;

struct Asked {
    juce::String question;
    bool answer = true;
};

void chosenShown(SamplingPage& page, Templates& bar, VSynthEmuProcessor& p, TestChecks& check) {
    page.refresh();
    check(bar.names().choice(kMic).getButtonText() == "Mic" &&
              bar.names().choice(kResampl).getButtonText() == "Resampl" &&
              bar.names().choice(kResampl).getToggleState(),
          "sampling: the templates aren't named, or Resampl isn't chosen");
    bar.names().onChange(kMic);
    check(p.sampling().templates().chosen() == static_cast<size_t>(kMic) &&
              page.choice(PluginSampling::kType).choice(1).getToggleState() &&
              page.choice(PluginSampling::kSource).choice(PluginSampling::kInput).getToggleState(),
          "sampling: Mic chosen, the rows aren't MIX and INPUT");
    juce::Slider& gain = page.dial(PluginSampling::kPreGain);
    gain.setValue(9, juce::sendNotificationSync);
    bar.names().onChange(kResampl);
    const double other = gain.getValue();
    bar.names().onChange(kMic);
    check(juce::roundToInt(other) == p.sampling().templates().all()[kResampl].at(0x4fd) &&
              juce::roundToInt(gain.getValue()) == 9,
          "sampling: Pre Gain's knob doesn't follow the template chosen: " + std::to_string(other) + ", " +
              std::to_string(gain.getValue()));
    const juce::Component* card = bar.getParentComponent();
    check(card->getLocalBounds().contains(bar.getBounds()) && bar.getX() > 0 && bar.getWidth() == Templates::width(),
          "sampling: the templates don't fit their card's title line");
}

void renamed(SamplingPage& page, Templates& bar, TestChecks& check) {
    bar.button(Templates::kName).onClick();
    const auto over = bar.getLocalArea(&bar.names(), bar.names().choice(kMic).getBounds());
    check(bar.renamer().isVisible() && bar.renamer().getText() == "Mic" && bar.renamer().getBounds() == over,
          "sampling: Name... opens no editor over the chosen template's name");
    bar.renamer().setText("Voice");
    bar.renamer().onReturnKey();
    page.refresh();
    check(!bar.renamer().isVisible() && bar.names().choice(kMic).getButtonText() == "Voice",
          "sampling: the template is " + bar.names().choice(kMic).getButtonText().toStdString() + ", not Voice");
    bar.button(Templates::kName).onClick();
    bar.renamer().setText("Other");
    bar.renamer().onEscapeKey();
    page.refresh();
    check(!bar.renamer().isVisible() && bar.names().choice(kMic).getButtonText() == "Voice",
          "sampling: Escape keeps the name typed");
    bar.button(Templates::kName).onClick();
    bar.renamer().setText("   ");
    bar.renamer().onReturnKey();
    check(bar.names().choice(kMic).getButtonText() == "1", "sampling: a template with no name has no number either");
    bar.button(Templates::kName).onClick();
    bar.renamer().setText("Voice");
    bar.renamer().onReturnKey();
}

void projectFiles(SamplingPage& page, Templates& bar, const juce::File& work, TestChecks& check) {
    const juce::File project = work.getChildFile("PageTemplates.prj");
    project.getChildFile("Patch").createDirectory();
    juce::File chosen = work;
    Asked asked;
    bar.chooseProject = [&chosen](const juce::String&, const auto& reply) { reply(chosen); };
    bar.ask = [&asked](const juce::String& question, const juce::String&, const auto& reply) {
        asked.question = question;
        reply(asked.answer);
    };
    const auto pressed = [&](Templates::Button b, bool yes) {
        asked = { {}, yes };
        bar.button(b).onClick();
    };
    const auto name = [&bar] { return bar.names().choice(kMic).getButtonText(); };
    pressed(Templates::kSave, true);
    check(page.said().contains("isn't a V-Synth project") && page.warns(),
          "sampling: a folder that is no project isn't refused: " + page.said().toStdString());
    chosen = project;
    pressed(Templates::kSave, false);
    check(asked.question.isEmpty() && page.said() == "Saved the templates in PageTemplates.prj" && !page.warns(),
          "sampling: saved in a new project, it asks, or says " + page.said().toStdString());
    pressed(Templates::kFactory, false);
    check(asked.question.contains("factory") && name() == "Voice", "sampling: Factory doesn't ask, or takes a no");
    pressed(Templates::kFactory, true);
    check(name() == "Mic", "sampling: Factory leaves " + name().toStdString());
    pressed(Templates::kSave, false);
    check(asked.question.contains("PageTemplates.prj"), "sampling: Save over a project's templates doesn't ask");
    pressed(Templates::kLoad, false);
    check(name() == "Mic" && asked.question.contains("PageTemplates.prj"), "sampling: Load takes a no");
    pressed(Templates::kLoad, true);
    check(name() == "Voice" && page.said() == "Loaded the templates of PageTemplates.prj",
          "sampling: loaded, the first is " + name().toStdString() + ": " + page.said().toStdString());
    pressed(Templates::kFactory, true);
}
} // namespace

void samplingTemplateChecks(SamplingPage& page, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    Templates& bar = page.templates();
    chosenShown(page, bar, p, check);
    renamed(page, bar, check);
    projectFiles(page, bar, work, check);
    const auto live = [&] {
        page.refresh();
        return (bar.names().isEnabled() ? 1 : 0) + (bar.button(Templates::kLoad).isEnabled() ? 1 : 0);
    };
    const int before = live();
    page.button(SamplingPage::kArm).onClick();
    for (int b = 0; b < 200 && p.sampling().phase() == PluginSampling::Phase::arming; ++b) {
        p.fxTick();
        playMessages(p, {}, 480);
    }
    const int ready = live();
    p.sampling().start();
    p.fxTick();
    playMessages(p, {}, 480);
    check(before == 2 && ready == 2 && live() == 0,
          "sampling: the templates or their buttons are live, or not, as a take is under way");
    page.button(SamplingPage::kCancel).onClick();
    bar.names().onChange(kResampl);
}
