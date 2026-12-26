// Randomize's window: see UiPatchRandom.h (v740).
#include "UiPatchRandom.h"
#include "PluginProcessor.h"
#include "UiLook.h"
#include <memory>
#include <utility>

namespace {
constexpr int kRowH = 24, kEdge = 12, kEdgeV = 8, kAmountW = 56, kTypesW = 120, kPressW = 90, kBackW = 60;
constexpr int kFirstRow = 5;   // the OSCs, their mixer and the COSMs; then the rest
constexpr int kValueW = 40;
constexpr float kTitleSize = 12.0f, kTextSize = 11.0f, kTitleSpacing = 0.1f;
} // namespace

PatchRandomView::PatchRandomView(VSynthEmuProcessor& p, std::function<void()> done)
    : processor_(p), random_(p.random()), done_(std::move(done)) {
    Look::setTextLook(title_, Look::sans(kTitleSize, "Bold", kTitleSpacing), Look::text,
                      juce::Justification::centredLeft);
    title_.setText("RANDOMIZE", juce::dontSendNotification);
    for (juce::Label* l : { &amountName_, &said_ })
        Look::setTextLook(*l, Look::sans(kTextSize), Look::label, juce::Justification::centredLeft);
    amountName_.setText("Amount", juce::dontSendNotification);
    const auto colours = Look::cards();
    for (size_t i = 0; i < parts_.size(); ++i) {
        juce::TextButton& b = parts_[i];
        b.setButtonText(randomPartName(static_cast<XtBlendPart>(i)));
        b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonOnColourId, colours.accent);
        b.setColour(juce::TextButton::textColourOnId, colours.onChosen);
        b.setColour(juce::TextButton::textColourOffId, colours.text);
        b.setToggleState(random_.ask.parts[i], juce::dontSendNotification);
        b.onClick = [this, i] {
            random_.ask.parts[i] = parts_[i].getToggleState();
            show();
        };
        addAndMakeVisible(b);
    }
    constexpr double kMost = 100.0;
    amount_.setSliderStyle(juce::Slider::LinearHorizontal);
    amount_.setTextBoxStyle(juce::Slider::TextBoxRight, false, kValueW, kRowH);
    amount_.getProperties().set(Look::editorsOwn, true);
    amount_.setRange(0.0, kMost, 1.0);
    amount_.setValue(random_.ask.amount, juce::dontSendNotification);
    amount_.onValueChange = [this] {
        random_.ask.amount = juce::roundToInt(amount_.getValue());
        show();
    };
    types_.setToggleState(random_.ask.types, juce::dontSendNotification);
    types_.setTooltip("Take the other patch's Types and switches too, so a part can become another kind of sound");
    types_.onClick = [this] { random_.ask.types = types_.getToggleState(); };
    types_.getProperties().set(Look::editorsOwn, true);
    randomize_.onClick = [this] { press(); };
    back_.onClick = [this] { undo(); };
    const std::initializer_list<juce::Component*> rest { &title_, &amountName_, &said_, &amount_,
                                                         &types_, &randomize_,  &back_ };
    for (juce::Component* c : rest) addAndMakeVisible(*c);
    show();
    setSize(kWidth, kHeight);
}

void PatchRandomView::open(VSynthEmuProcessor& p, juce::Component& at, std::function<void()> done) {
    juce::CallOutBox::launchAsynchronously(std::make_unique<PatchRandomView>(p, std::move(done)),
                                           at.getScreenBounds(), nullptr);
}

void PatchRandomView::show() {
    const bool any = random_.ask.any();
    randomize_.setEnabled(any && random_.ask.amount > 0 && processor_.hasRom());
    back_.setEnabled(random_.backs() > 0);
    const juce::String none = any ? "An Amount of 0 changes nothing" : "Choose the parts to change";
    Look::showText(said_, randomize_.isEnabled() ? juce::String() : none, Look::muted);
}

void PatchRandomView::after(bool done, const juce::String& word) {
    show();
    Look::showText(said_, word, done ? Look::text : Look::warning);
    if (done && done_) done_();
}

void PatchRandomView::press() {
    juce::StringArray left;
    std::string why;
    const bool done = random_.run(left, &why);
    const juce::String kept = left.isEmpty() ? juce::String()
                                             : ", but not " + left.joinIntoString(", ") + ": off, or none of its Type";
    after(done, done ? "Changed" + kept : "Not changed: " + juce::String(why));
}

void PatchRandomView::undo() {
    std::string why;
    const bool done = random_.back(&why);
    after(done, done ? juce::String("As before the last press") : "Not changed: " + juce::String(why));
}

void PatchRandomView::resized() {
    auto r = getLocalBounds().reduced(kEdge, kEdgeV);
    const auto line = [&r] {
        const auto cells = r.removeFromTop(kRowH);
        r.removeFromTop(Look::gap);
        return cells;
    };
    title_.setBounds(line());
    const int count = static_cast<int>(parts_.size());
    for (int first = 0; first < count; first += kFirstRow) {
        auto row = line();
        const int width = (row.getWidth() - (kFirstRow - 1) * Look::gap) / kFirstRow;
        for (int i = first; i < juce::jmin(count, first + kFirstRow); ++i) {
            parts_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(width));
            row.removeFromLeft(Look::gap);
        }
    }
    auto row = line();
    amountName_.setBounds(row.removeFromLeft(kAmountW));
    types_.setBounds(row.removeFromRight(kTypesW));
    row.removeFromRight(Look::gap);
    amount_.setBounds(row);
    said_.setBounds(line());
    auto foot = r.removeFromTop(kRowH);
    randomize_.setBounds(foot.removeFromRight(kPressW));
    foot.removeFromRight(Look::gap);
    back_.setBounds(foot.removeFromRight(kBackW));
}

void PatchRandomView::paint(juce::Graphics& g) { g.fillAll(Look::panel); }
