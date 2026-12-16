// D's LIBRARY page (UiLibraryPage.h; v611)
#include "UiLibraryPage.h"
#include "PluginProject.h"
#include "UiLook.h"
#include <array>

namespace {

// The project of the patch the patch box browses, the factory project when none
juce::File browsedProject(const VSynthEmuProcessor& p) {
    const ModePatches& m = modePatches(PluginMode::vsynth);
    const juce::File browsed(p.apvts.state[m.browsedKey].toString());
    return browsed.existsAsFile() ? projectOf(browsed, m.extension).project : factoryProject(PluginMode::vsynth);
}

juce::File noProject(const VSynthEmuProcessor&) {
    return {};
}

// Each pane's home, by its index: the first the browsed patch's project, the second none until one is opened
using Home = juce::File (*)(const VSynthEmuProcessor&);
constexpr std::array<Home, kLibraryPanes> kHomes { browsedProject, noProject };

}

LibraryPage::LibraryPage(VSynthEmuProcessor& p) : processor_(p) {
    for (int pane = 0; pane < kLibraryPanes; ++pane) {
        auto& made = *panes_.emplace_back(std::make_unique<LibraryPane>(p, pane));
        made.onSelect = [this](int chosen) {
            others(chosen, [](LibraryPane& other) {
                other.clearSelection();
            });
        };
        made.onSaved = [this, pane](const juce::File& folder) {
            others(pane, [&folder](LibraryPane& other) {
                other.savedElsewhere(folder);
            });
        };
        addAndMakeVisible(made);
    }
}

void LibraryPage::others(int pane, const std::function<void(LibraryPane&)>& act) {
    for (int other = 0; other < kLibraryPanes; ++other)
        if (other != pane) act(*panes_[static_cast<size_t>(other)]);
}

juce::File LibraryPage::firstFolder(int pane) const {
    const juce::String kept = processor_.apvts.state[libraryPaneKey(pane)].toString();
    return kept.isNotEmpty() ? juce::File(kept) : kHomes[static_cast<size_t>(pane)](processor_);
}

void LibraryPage::visibilityChanged() {
    if (!isVisible() || opened_) return;
    opened_ = true;
    for (int pane = 0; pane < kLibraryPanes; ++pane) {
        LibraryPane& shown = *panes_[static_cast<size_t>(pane)];
        const juce::File folder = firstFolder(pane);
        if (folder != juce::File() && shown.project() == nullptr) shown.open(folder);   // v613: none held
    }
}

void LibraryPage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    const int width = (r.getWidth() - Look::gap * (kLibraryPanes - 1)) / kLibraryPanes;
    for (auto& pane : panes_) {
        pane->setBounds(r.removeFromLeft(width));
        r.removeFromLeft(Look::gap);
    }
}
