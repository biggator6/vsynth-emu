#pragma once
// The VC-2 mode's WAVES page (v811; research/UI_DESIGN_VC2.md, "WAVES"; the manual, pp. 34 and 35): the session's wave
// library (PluginVc2Waves), its 127 numbers down the left, and of the one chosen the picture the PCM OSC draws, its
// Preview (PluginVc2Preview.h), Import, and the XT's four tools: Copy, Move and Exchange with the number in the box
// beside them, which Search Empty sets to the first empty one, and Delete.  What a tool would lose is asked about first.
// On its title, how many are used and "Read project's".  A change is loaded by rom.4, about 2 s, in which another waits;
// what it came to is said under the tools, as is why a wave can't be heard.
#include "UiVc2ProjectCard.h"
#include "UiVc2WavesView.h"
#include <functional>
#include <memory>

class Vc2WavesCard final : public Vc2KeptCard<PluginVc2Waves, &PluginVc2Play::ownWaves> {
public:
    explicit Vc2WavesCard(VSynthEmuProcessor& p);
    void refresh() override;   // the library, the preview and what the patch plays as they stand: the page's timer
    Vc2WavesView& view() { return *view_; }
    // A wave file asked for: the page's chooser, or a check's answer
    std::function<void(std::function<void(const juce::File&)>)> chooseFile;

private:
    // A tool on the wave chosen and the number in the box, and whether it loses the wave there
    struct Tool {
        const char* name;
        const char* tip;
        bool (Vc2WaveLibrary::*does)(int from, int to);
        bool replaces;
    };
    static const Tool kTools[];
    void addButtons();
    void launchChooser(std::function<void(const juce::File&)> chosen);
    void preview();
    void import();
    void use(const Tool& tool);
    void remove();
    void changed(bool made, int then, const std::string& why);   // the number `then` chosen, or why not said
    void change(const PluginVc2Waves::Change& change, int then);
    juce::String aboutChosen();
    Vc2WavesView* view_ = nullptr;   // the card's body, its own
    juce::TextButton* hear_ = nullptr;
    std::unique_ptr<juce::FileChooser> chooser_;
    PluginVc2Waves::Now now_;        // as last shown
    juce::String refused_;           // why the last change wasn't made, till another is
};

class Vc2WavesPage final : public juce::Component {
public:
    explicit Vc2WavesPage(VSynthEmuProcessor& p);
    void refresh() { card_.refresh(); }   // the editor's timer, while the page shows
    Vc2WavesCard& card() { return card_; }
    void resized() override;

private:
    Vc2WavesCard card_;
};
