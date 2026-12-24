// The SAMPLING page's templates (UiSamplingTemplates.h, v725)
#include "UiSamplingTemplates.h"
#include "UiLook.h"
#include "UiSamplingRows.h"

namespace {
constexpr int kButtonW = 62, kChoices = static_cast<int>(kXtTemplates);
constexpr std::array<const char*, SamplingTemplateBar::kButtons> kButtonNames { "Name...", "Load...", "Save...",
                                                                                "Factory" };
}

SamplingTemplateBar::SamplingTemplateBar(VSynthEmuProcessor& p, int group, Said said)
    : processor_(p), said_(std::move(said)) {
    juce::StringArray numbers;
    for (int t = 1; t <= kChoices; ++t) numbers.add(juce::String(t));
    names_ = SamplingRows::switchOf(numbers, group, [this](int to) {
        processor_.sampling().chooseTemplate(static_cast<size_t>(to));
        said_({}, false);
    });
    addAndMakeVisible(*names_);
    for (size_t b = 0; b < kButtons; ++b) {
        buttons_[b] = std::make_unique<juce::TextButton>(kButtonNames[b]);
        buttons_[b]->getProperties().set(Look::editorsOwn, true);
        addAndMakeVisible(*buttons_[b]);
    }
    renamer_.setInputRestrictions(static_cast<int>(kXtTemplateName));
    renamer_.onName = [this](const juce::String& name) {
        processor_.sampling().renameTemplate(name);
        said_({}, false);
    };
    addChildComponent(renamer_);
    buttons_[kName]->onClick = [this] {
        const SamplingTemplates& held = processor_.sampling().templates();
        const int at = static_cast<int>(held.chosen());
        renamer_.begin(getLocalArea(names_.get(), names_->choice(at).getBounds()), held.all()[held.chosen()].name);
    };
    buttons_[kLoad]->onClick = [this] { load(); };
    buttons_[kSave]->onClick = [this] { save(); };
    buttons_[kFactory]->onClick = [this] { factory(); };
    chooseProject = [this](const juce::String& title, std::function<void(const juce::File&)> chosen) {
        chooser_ = std::make_unique<juce::FileChooser>(title, processor_.lastPatchFolder());
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [reply = std::move(chosen)](const juce::FileChooser& c) {
                                  if (c.getResult() != juce::File()) reply(c.getResult());
                              });
    };
}

int SamplingTemplateBar::width() {
    return SamplingRows::widthOf(kChoices) + static_cast<int>(kButtons) * (Look::gap + kButtonW);
}

void SamplingTemplateBar::replacing(const juce::String& question, std::function<void()> then) {
    juce::Component::SafePointer<SamplingTemplateBar> self(this);
    ask(question, "Replace", [self, act = std::move(then)](bool yes) {
        if (yes && self != nullptr) act();
    });
}

void SamplingTemplateBar::load() {
    chooseProject("Load the sampling templates of a V-Synth project", [this](const juce::File& project) {
        replacing("Replace the eight templates with those of " + project.getFileName() + "?", [this, project] {
            juce::String why;
            const bool loaded = processor_.sampling().loadTemplates(project, why);
            said_(loaded ? "Loaded the templates of " + project.getFileName() : why, !loaded);
        });
    });
}

void SamplingTemplateBar::save() {
    chooseProject("Save the sampling templates in a V-Synth project", [this](const juce::File& project) {
        const auto write = [this, project] {
            juce::String why;
            const bool saved = processor_.sampling().saveTemplates(project, why);
            said_(saved ? "Saved the templates in " + project.getFileName() : why, !saved);
        };
        if (project.getChildFile(kXtTemplateFile).existsAsFile())
            replacing("Replace the eight templates of " + project.getFileName() + " with these?", write);
        else write();
    });
}

void SamplingTemplateBar::factory() {
    replacing("Replace the eight templates with the XT's factory ones?", [this] {
        const bool made = processor_.sampling().factoryTemplates();
        said_(made ? "The factory templates, with the metronome off" : "The firmware's templates won't read", !made);
    });
}

void SamplingTemplateBar::show(bool rests) {
    PluginSampling& s = processor_.sampling();
    const bool made = s.readTemplates();
    const SamplingTemplates& held = s.templates();
    for (int t = 0; t < kChoices; ++t) {
        const juce::String name(held.all()[static_cast<size_t>(t)].name);
        names_->setName(t, name.trim().isEmpty() ? juce::String(t + 1) : name);   // unnamed, or none read: its number
    }
    names_->setIndex(static_cast<int>(held.chosen()));
    names_->setEnabled(made && !rests);
    for (auto& b : buttons_) b->setEnabled(made && !rests);
}

void SamplingTemplateBar::resized() {
    auto r = getLocalBounds();
    names_->setBounds(r.removeFromLeft(SamplingRows::widthOf(kChoices)));
    for (auto& b : buttons_) b->setBounds(r.removeFromLeft(Look::gap + kButtonW).withTrimmedLeft(Look::gap));
}
