// The patch box's PATCH / RHYTHM switch: see UiRhythmSwitch.h (v732).
#include "UiRhythmSwitch.h"
#include "UiLook.h"
#include "UiParts.h"

namespace {
constexpr int kGap = 2;
constexpr const char* kPatchTip = "Patch mode: one patch on every key, the one browsed before RHYTHM was chosen";
constexpr const char* kRhythmTip = "Rhythm mode: a kit of five patches (493 to 512), an octave of keys each from C2; "
                                   "keys below C2 and above C7 are silent";
}

RhythmSwitch::RhythmSwitch() {
    for (juce::TextButton* b : { &patch_, &rhythm_ }) {
        b->getProperties().set(Look::editorsOwn, true);   // the box's, no parameter's
        b->onClick = [this, b] { chosen(b == &rhythm_); };
        addAndMakeVisible(*b);
    }
    patch_.setTooltip(kPatchTip);
    rhythm_.setTooltip(kRhythmTip);
    patch_.setToggleState(true, juce::dontSendNotification);
}

void RhythmSwitch::chosen(bool rhythm) {
    if (rhythm != shown_ && onChoose) onChoose(rhythm);
}

void RhythmSwitch::show(bool rhythm, const juce::String& noKit) {
    if (rhythm == shown_ && noKit == noKit_) return;
    shown_ = rhythm;
    noKit_ = noKit;
    patch_.setToggleState(!rhythm, juce::dontSendNotification);
    Ui::showSwitch(rhythm_, rhythm, noKit.isEmpty() ? juce::String(kRhythmTip) : noKit, noKit.isEmpty());
}

void RhythmSwitch::resized() {
    auto r = getLocalBounds();
    patch_.setBounds(r.removeFromTop((getHeight() - kGap) / 2));
    r.removeFromTop(kGap);
    rhythm_.setBounds(r);
}
