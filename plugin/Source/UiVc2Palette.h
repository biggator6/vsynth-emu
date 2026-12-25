#pragma once
// The VC-2's PATCH PALETTE (v814; research/UI_DESIGN_VC2.md, "The patch palette"; the XT's PATCH PALETTE page): the
// patches kept at hand, a bank of eight at a time, in a window at the header's PALETTE button.  A click on one loads it
// and puts its mic setting on; Set keeps the patch playing and the mic setting that's on there.  Its line at the foot
// says what couldn't be done and why.
#include "UiVc2ProjectCard.h"
#include <array>
#include <functional>
#include <memory>

// One of the bank's eight: its number, its patch, its mic setting, and Set
struct Vc2PaletteLine {
    juce::Label number;
    juce::TextButton patch;
    juce::ComboBox mic;
    juce::TextButton set { "Set" };
};

class Vc2PaletteCard final : public Vc2KeptCard<PluginVc2Palette, &PluginVc2Play::palette>, private juce::Timer {
public:
    using Load = std::function<bool(const juce::File&)>;   // a patch loaded as the patch box loads one; false if it won't
    Vc2PaletteCard(VSynthEmuProcessor& p, Load load);
    ~Vc2PaletteCard() override;
    // In a window at `at`, a control of the drawing's: the header's button.  The caller closes it (`leave`) before the
    // processor goes
    static Vc2PaletteCard* open(VSynthEmuProcessor& p, juce::Component& at, Load load);
    void leave();
    void refresh() override;
    void showBank(size_t bank);
    size_t bank() const { return bank_; }
    juce::TextButton& bankButton(size_t bank) { return *banks_[bank]; }
    Vc2PaletteLine& line(size_t n) { return *lines_[n]; }
    juce::String said() const { return said_->getText(); }

private:
    void timerCallback() override { refresh(); }
    size_t entry(size_t n) const { return bank_ * kVc2PaletteNumbers + n; }
    void say(const juce::String& what);
    void recall(size_t n);
    void keep(size_t n);
    void drawn(size_t n, const PluginVc2Palette::Favourite& f, const juce::File& browsed, int micOn);
    const Load load_;
    size_t bank_ = 0;
    std::array<juce::TextButton*, kVc2PaletteBanks> banks_ {};
    std::array<std::unique_ptr<Vc2PaletteLine>, kVc2PaletteNumbers> lines_;
    juce::Label* said_ = nullptr;
    juce::String shown_;   // what the lines were drawn from: a folder is read only as it changes
};
