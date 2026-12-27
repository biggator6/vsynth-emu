// The SHAPER page's Virtual Pad: see UiShaperPad.h (v743).
#include "UiShaperPad.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr float kRound = 4.0f, kDot = 14.0f, kLine = 1.5f, kOnAlpha = 0.9f, kOffAlpha = 0.35f, kFill = 0.12f;
constexpr float kRimEdge = 2.0f, kTextSize = 11.0f;
constexpr float kInner = static_cast<float>(kXtShaperPadInner), kRimW = static_cast<float>(kXtShaperPadSize) - kInner;
constexpr size_t kX = 0, kY = 1;

int padValue(const juce::RangedAudioParameter* param) {
    return param == nullptr ? 0 : juce::roundToInt(param->convertFrom0to1(param->getValue()));
}

juce::Colour padColour(size_t pad) {
    return pad == 0 ? juce::Colour(Look::accent) : juce::Colour(Look::mod);
}
} // namespace

void ShaperPadView::show(const std::optional<XtShaperSetup>& setup, const ShaperKnobs& knobs) {
    lift();
    setup_ = setup;
    for (size_t i = 0; i < moves_.size(); ++i) {
        const XtShaperPadSetup pad = setup ? setup->pads[i] : XtShaperPadSetup {};
        const std::array<std::optional<int>, 2> axes { pad.x, pad.y };
        for (size_t a = 0; a < axes.size(); ++a) {
            const ShaperKnob knob = axes[a] ? knobs[static_cast<size_t>(*axes[a])] : ShaperKnob {};
            moves_[i][a] = knob.parameter ? processor_.apvts.getParameter(*knob.parameter) : nullptr;
            names_[i][a] = knob.label;
        }
        pads_.on[i] = pad.on;
    }
    readValues();
    repaint();
}

void ShaperPadView::setOn(int pad, bool on) {
    pads_.on[static_cast<size_t>(pad)] = on;
    repaint();
}

void ShaperPadView::readValues() {
    for (size_t i = 0; i < moves_.size(); ++i) {
        values_[i] = { padValue(moves_[i][kX]), padValue(moves_[i][kY]) };
        const XtShaperPadSetup pad = setup_ ? setup_->pads[i] : XtShaperPadSetup {};
        pads_.pad[i] = XtShaperPad(pad, static_cast<int>(i), values_[i][kX], values_[i][kY]);
    }
}

void ShaperPadView::refresh() {
    if (pressed_) return;
    const auto was = values_;
    readValues();
    if (was != values_) repaint();
}

void ShaperPadView::press(XtShaperPoint at) {
    if (!setup_) return;
    readValues();
    pressed_ = true;
    send(pads_.down(at));
}

void ShaperPadView::drag(XtShaperPoint at) {
    if (pressed_) send(pads_.move(at));
}

void ShaperPadView::lift() {
    pads_.up();
    pressed_ = false;
    for (juce::RangedAudioParameter* param : open_) param->endChangeGesture();
    open_.clear();
    repaint();
}

// Y before X, as the XT sends them [FW 0x893bfc60]
void ShaperPadView::send(const XtShaperPads::Sent& sent) {
    for (size_t i = 0; i < sent.size(); ++i) {
        const std::array<std::pair<size_t, std::optional<int>>, 2> order { { { kY, sent[i].y }, { kX, sent[i].x } } };
        for (const auto& [axis, value] : order) {
            juce::RangedAudioParameter* param = moves_[i][axis];
            if (param == nullptr || !value) continue;
            if (std::ranges::find(open_, param) == open_.end()) {
                param->beginChangeGesture();
                open_.push_back(param);
            }
            param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(*value)));
        }
    }
    repaint();
}

float ShaperPadView::scale() const {
    return std::min(static_cast<float>(getWidth()) / kXtShaperPadW, static_cast<float>(getHeight()) / kXtShaperPadH);
}

XtShaperPoint ShaperPadView::pointAt(juce::Point<float> at) const {
    const juce::Point<float> from = placeOf(0.0f, 0.0f, 0.0f, 0.0f).getPosition();
    return { static_cast<int>(std::floor((at.x - from.x) / scale())),
             static_cast<int>(std::floor((at.y - from.y) / scale())) };
}

// The window's points as drawn: the window in the middle, as large as it fits
juce::Rectangle<float> ShaperPadView::placeOf(float x, float y, float w, float h) const {
    const float s = scale(), left = (static_cast<float>(getWidth()) - s * kXtShaperPadW) / 2.0f;
    const float top = (static_cast<float>(getHeight()) - s * kXtShaperPadH) / 2.0f;
    return { left + s * x, top + s * y, s * w, s * h };
}

void ShaperPadView::paint(juce::Graphics& g) {
    Ui::fillRounded(g, getLocalBounds().toFloat(), Look::field, kRound);
    if (!setup_) {
        Ui::drawText(g, "Choose a template", getLocalBounds(),
                     { Look::sans(kTextSize), Look::muted, juce::Justification::centred });
        return;
    }
    for (size_t i = pads_.pad.size(); i-- > 0;) paintPad(g, i);   // XY1 over XY2, as on the XT
}

void ShaperPadView::paintPad(juce::Graphics& g, size_t pad) const {
    const XtShaperPad& at = pads_.pad[pad];
    const float in = at.flipped() ? kRimW : 0.0f;
    const auto inner = placeOf(static_cast<float>(at.left()) + in, static_cast<float>(at.top()) + in, kInner, kInner);
    const juce::Colour colour = padColour(pad);
    if (pads_.on[pad]) Ui::fillRounded(g, inner, colour.withAlpha(kFill), kRound);
    Ui::outlineRounded(g, inner, colour.withAlpha(pads_.on[pad] ? kOnAlpha : kOffAlpha), kRound, kLine);
    for (const size_t axis : { kX, kY }) paintRim(g, pad, axis);
    paintPoint(g, pad);
}

// An axis's rim, where a finger sets that axis alone, with the knob it moves and its value along it; the X's under or
// over the square, the Y's beside it, its words turned
void ShaperPadView::paintRim(juce::Graphics& g, size_t pad, size_t axis) const {
    const juce::RangedAudioParameter* param = moves_[pad][axis];
    if (param == nullptr) return;
    const XtShaperPad& at = pads_.pad[pad];
    const float left = static_cast<float>(at.left()), top = static_cast<float>(at.top());
    const float start = at.flipped() ? kRimW : 0.0f, across = at.flipped() ? 0.0f : kInner;
    const bool turned = axis == kY;
    const auto rim = turned ? placeOf(left + across, top + start, kRimW, kInner)
                            : placeOf(left + start, top + across, kInner, kRimW);
    Ui::fillRounded(g, rim.reduced(kRimEdge), padColour(pad).withAlpha(kFill), kRound);
    juce::StringArray words { "XY" + juce::String(static_cast<int>(pad) + 1), turned ? "Y" : "X" };
    words.addArray({ names_[pad][axis], param->getCurrentValueAsText() });
    const juce::Graphics::ScopedSaveState as(g);
    if (turned)
        g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, rim.getCentreX(),
                                                       rim.getCentreY()));
    const auto line = turned ? rim.withSizeKeepingCentre(rim.getHeight(), rim.getWidth()) : rim;
    Ui::drawText(g, words.joinIntoString("  "), line.toNearestInt(),
                 { Look::sans(kTextSize, "Semibold"), Look::text, juce::Justification::centred });
}

// Where the two values are; a value past the pad's limits at that edge, hollow (the XT's arrow)
void ShaperPadView::paintPoint(juce::Graphics& g, size_t pad) const {
    const XtShaperPad& at = pads_.pad[pad];
    const float in = at.flipped() ? kRimW : 0.0f;
    const auto x = static_cast<float>(std::clamp(at.xAt(), 0.0, 1.0));
    const auto y = static_cast<float>(std::clamp(at.yAt(), 0.0, 1.0));
    const auto where = placeOf(static_cast<float>(at.left()) + in + kInner * x,
                               static_cast<float>(at.top()) + in + kInner * (1.0f - y), 0.0f, 0.0f);
    const bool past = at.xAt() < 0.0 || at.xAt() > 1.0 || at.yAt() < 0.0 || at.yAt() > 1.0;
    Ui::dot(g, where.getPosition(), kDot, padColour(pad).withAlpha(pads_.on[pad] ? 1.0f : kOffAlpha));
    if (past) Ui::dot(g, where.getPosition(), kDot / 2.0f, Look::field);
}
