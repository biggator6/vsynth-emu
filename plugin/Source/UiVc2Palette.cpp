// The PATCH PALETTE: see UiVc2Palette.h (v814).  Its check is VSynthEmuEditorTest's (EditorVc2PaletteTest.cpp).
#include "UiVc2Palette.h"
#include "PluginProject.h"
#include "UiLook.h"
#include <algorithm>
#include <initializer_list>
#include <utility>
#include <vector>

namespace {
constexpr int kWidth = 420, kLineH = 26, kGap = 4, kNumberW = 20, kMicW = 72, kSetW = 44, kSayH = 18;
constexpr int kBankH = 24, kRefreshHz = 5, kBankGroup = 0x5642;
const char* const kEmpty = "(empty)";

// The banks, the lines and what is said, one over the other
class PaletteBody final : public juce::Component {
public:
    juce::OwnedArray<juce::TextButton> banks;
    std::vector<Vc2PaletteLine*> lines;
    juce::Label said;
    static constexpr int kHeight =
        kBankH + 2 * kGap + static_cast<int>(kVc2PaletteNumbers) * (kLineH + kGap) + kSayH;

    void resized() override {
        auto area = getLocalBounds();
        auto top = area.removeFromTop(kBankH);
        const int each = (top.getWidth() + kGap) / std::max(1, banks.size());
        for (juce::TextButton* b : banks) b->setBounds(top.removeFromLeft(each).withTrimmedRight(kGap));
        area.removeFromTop(2 * kGap);
        for (Vc2PaletteLine* l : lines) {
            auto row = area.removeFromTop(kLineH);
            area.removeFromTop(kGap);
            l->number.setBounds(row.removeFromLeft(kNumberW));
            l->set.setBounds(row.removeFromRight(kSetW));
            row.removeFromRight(kGap);
            l->mic.setBounds(row.removeFromRight(kMicW));
            row.removeFromRight(kGap);
            l->patch.setBounds(row);
        }
        said.setBounds(area.removeFromTop(kSayH));
    }
};
} // namespace

Vc2PaletteCard::Vc2PaletteCard(VSynthEmuProcessor& p, Load load)
    : Vc2KeptCard(p, "PATCH PALETTE", "patch palette"), load_(std::move(load)) {
    pressToRead();
    auto made = std::make_unique<PaletteBody>();
    for (size_t b = 0; b < banks_.size(); ++b) {
        juce::TextButton& button = *made->banks.add(new juce::TextButton(juce::String(b + 1)));
        button.setTooltip("Bank " + juce::String(b + 1));
        button.setClickingTogglesState(true);
        button.setRadioGroupId(kBankGroup);
        button.onClick = [this, b] { showBank(b); };
        made->addAndMakeVisible(button);
        banks_[b] = &button;
    }
    for (size_t n = 0; n < lines_.size(); ++n) {
        lines_[n] = std::make_unique<Vc2PaletteLine>();
        Vc2PaletteLine& l = *lines_[n];
        Look::setTextLook(l.number, Look::mono(11.0f), Look::label, juce::Justification::centredLeft);
        l.number.setText(juce::String(n + 1), juce::dontSendNotification);
        l.patch.setTooltip("Load it, and put its mic setting on");
        l.patch.onClick = [this, n] { recall(n); };
        for (int m = 1; m <= static_cast<int>(kVc2MicSettings); ++m) l.mic.addItem("Mic " + juce::String(m), m);
        l.mic.setTooltip("The mic setting that goes with it");
        l.mic.onChange = [this, n] {
            PluginVc2Palette::Favourite f = session().now().all[entry(n)];
            f.mic = lines_[n]->mic.getSelectedId();
            session().put(entry(n), f);
        };
        l.set.setTooltip("Keep the patch playing here, with the mic setting that's on");
        l.set.onClick = [this, n] { keep(n); };
        const std::initializer_list<juce::Component*> parts { &l.number, &l.patch, &l.mic, &l.set };
        for (juce::Component* c : parts) made->addAndMakeVisible(c);
        made->lines.push_back(&l);
    }
    said_ = &made->said;
    Look::setTextLook(*said_, Look::sans(11.0f), Look::warning, juce::Justification::centredLeft);
    said_->setMinimumHorizontalScale(0.5f);
    made->addAndMakeVisible(*said_);
    setBody(std::move(made));
    setSize(kWidth, heightFor(PaletteBody::kHeight));
    showBank(0);
    startTimerHz(kRefreshHz);
}

Vc2PaletteCard::~Vc2PaletteCard() { stopTimer(); }

Vc2PaletteCard* Vc2PaletteCard::open(VSynthEmuProcessor& p, juce::Component& at, Load load) {
    auto card = std::make_unique<Vc2PaletteCard>(p, std::move(load));
    Vc2PaletteCard* made = card.get();
    juce::Component* bar = at.getParentComponent();   // the header, in the drawing: in it, so at its scale and look
    juce::Component* drawing = bar != nullptr ? bar->getParentComponent() : nullptr;
    if (drawing == nullptr) return nullptr;
    juce::CallOutBox::launchAsynchronously(std::move(card), drawing->getLocalArea(&at, at.getLocalBounds()), drawing);
    return made;
}

void Vc2PaletteCard::leave() {
    stopTimer();
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
}

void Vc2PaletteCard::showBank(size_t bank) {
    bank_ = bank;
    banks_[bank]->setToggleState(true, juce::dontSendNotification);
    say({});
    refresh();
}

void Vc2PaletteCard::say(const juce::String& what) { said_->setText(what, juce::dontSendNotification); }

void Vc2PaletteCard::refresh() {
    const PluginVc2Palette::Now n = session().now();
    const juce::String browsed = p_.apvts.state[modePatches(PluginMode::vc2).browsedKey].toString();
    const int micOn = p_.vc2Play().mics().now().at + 1;
    const juce::String from = juce::String(n.seq) + (n.ready ? " " : "-") + juce::String(bank_) + " "
                              + juce::String(micOn) + " " + browsed;
    if (from == shown_) return;
    shown_ = from;
    setHeading(n.ready ? "PATCH PALETTE" : "PATCH PALETTE (waits for rom.4)");
    const juce::File playing = browsed.isEmpty() ? juce::File() : juce::File(browsed);
    body()->setEnabled(n.ready);
    for (size_t k = 0; k < lines_.size(); ++k) drawn(k, n.all[entry(k)], playing, micOn);
}

void Vc2PaletteCard::drawn(size_t n, const PluginVc2Palette::Favourite& f, const juce::File& browsed, int micOn) {
    Vc2PaletteLine& l = *lines_[n];
    const bool empty = f.patch == juce::File();
    const juce::File file = PluginVc2Palette::there(f.patch);
    l.patch.setButtonText(empty ? juce::String(kEmpty)
                          : file == juce::File() ? f.patch.getFileNameWithoutExtension() + " (not there)"
                                                 : file.getFileNameWithoutExtension());
    l.patch.setEnabled(!empty);
    l.patch.setToggleState(file != juce::File() && file == browsed && f.mic == micOn, juce::dontSendNotification);
    l.mic.setSelectedId(f.mic, juce::dontSendNotification);
}

void Vc2PaletteCard::recall(size_t n) {
    const PluginVc2Palette::Favourite f = session().now().all[entry(n)];
    const juce::File file = PluginVc2Palette::there(f.patch);
    if (file == juce::File()) return say("Its file isn't there: " + f.patch.getFullPathName());
    if (!load_ || !load_(file)) return say(file.getFileName() + " doesn't load");
    p_.vc2Play().mics().choose(f.mic - 1);
    say({});
    refresh();
}

void Vc2PaletteCard::keep(size_t n) {
    const juce::String browsed = p_.apvts.state[modePatches(PluginMode::vc2).browsedKey].toString();
    if (browsed.isEmpty() || !juce::File(browsed).existsAsFile())
        return say("The patch playing has no file: save it first, then Set");
    session().put(entry(n), { juce::File(browsed), p_.vc2Play().mics().now().at + 1 });
    say({});
    refresh();
}
