// Upright bars across (UiBars.h; v453, moved out of UiMsm.cpp's track)
#include "UiBars.h"
#include "UiLook.h"
#include <algorithm>

namespace {
constexpr int kNameH = 14, kGap = 4;
}

UprightBars::UprightBars(Controls::State& state, const ControlGrid::Rows& rows) {
    for (const auto& [id, name] : rows) {
        if (state.getParameter(id) == nullptr) continue;
        auto bar = std::make_unique<LearnSlider>(juce::Slider::LinearBarVertical, juce::Slider::NoTextBox);
        bar->setTitle(name);
        bar->setColour(juce::Slider::trackColourId, Look::mod);
        atts_.push_back(Controls::attached<Controls::State::SliderAttachment>(*bar, state, id));
        Controls::showEditorText(*bar, state, id);
        addAndMakeVisible(*bar);
        bars_.push_back(std::move(bar));
        auto label = std::make_unique<juce::Label>();
        Look::setTextLook(*label, Look::mono(10.0f), Look::label);
        label->setText(name, juce::dontSendNotification);
        addAndMakeVisible(*label);
        names_.push_back(std::move(label));
    }
}

// The bars across, each its name under it
void UprightBars::resized() {
    auto r = getLocalBounds();
    auto names = r.removeFromBottom(kNameH);
    const int n = juce::jmax(1, (int)bars_.size());
    const int w = (r.getWidth() - (n - 1) * kGap) / n;
    for (size_t i = 0; i < bars_.size(); ++i) {
        const int x = r.getX() + (int)i * (w + kGap);
        bars_[i]->setBounds(x, r.getY(), w, r.getHeight());
        names_[i]->setBounds(x, names.getY(), w, kNameH);
    }
}

std::vector<double> UprightBars::values() const {
    std::vector<double> all;
    for (const auto& b : bars_) all.push_back(b->getValue());
    return all;
}

void UprightBars::setValues(const std::vector<double>& to) {
    const size_t n = std::min(to.size(), bars_.size());
    std::vector<Held> open(n);
    for (size_t i = 0; i < n; ++i)
        if (!juce::exactlyEqual(bars_[i]->getValue(), to[i])) open[i] = std::make_unique<Held::element_type>(*bars_[i]);
    for (size_t i = 0; i < n; ++i)
        if (open[i] != nullptr) bars_[i]->setValue(to[i], juce::sendNotificationSync);
}

// While it is on, the presses are the row's own, not each bar's
void UprightBars::setHandDraw(bool on) {
    handDraw_ = on;
    for (const auto& b : bars_) b->setInterceptsMouseClicks(!on, !on);
}

size_t UprightBars::barAt(float x) const {
    const auto under = std::ranges::find_if(bars_, [x](const auto& b) {
        return x < static_cast<float>(b->getRight()) + kGap / 2.0f;
    });
    return static_cast<size_t>(std::min(under, bars_.end() - 1) - bars_.begin());
}

// From the pen to `to`: each bar the line crosses at its height at the bar's middle, the one under `to` at `to`'s
void UprightBars::drawTo(juce::Point<float> to) {
    const juce::Point<float> from = pen_.value_or(to);
    const size_t first = barAt(from.x), last = barAt(to.x);
    held_.resize(bars_.size());
    for (size_t i = std::min(first, last); i <= std::max(first, last); ++i) {
        if (i == first && first != last) continue;   // set as the pen came to it
        juce::Slider& bar = *bars_[i];
        const auto middle = static_cast<float>(bar.getBounds().getCentreX());
        const float along = i == last ? 1.0f : (middle - from.x) / (to.x - from.x);
        const float y = from.y + (to.y - from.y) * along - static_cast<float>(bar.getY());
        const double up = juce::jlimit(0.0, 1.0, 1.0 - static_cast<double>(y) / bar.getHeight());
        if (held_[i] == nullptr) held_[i] = std::make_unique<Held::element_type>(bar);
        bar.setValue(bar.proportionOfLengthToValue(up), juce::sendNotificationSync);
    }
    pen_ = to;
}

// A right-click learns for the bar under it, as on the bar itself (MidiLearn::Menus hears it after this)
void UprightBars::mouseDown(const juce::MouseEvent& e) {
    if (!handDraw_ || bars_.empty()) return;
    const bool menu = e.mods.isPopupMenu();
    MidiLearn::attach(*this, menu ? MidiLearn::learnsFor(*bars_[barAt(e.position.x)]) : juce::String());
    if (!menu) drawTo(e.position);
}

void UprightBars::mouseDrag(const juce::MouseEvent& e) {
    if (pen_) drawTo(e.position);
}

void UprightBars::mouseUp(const juce::MouseEvent&) {
    pen_.reset();
    held_.clear();
}

void UprightBars::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!handDraw_ || bars_.empty()) return;
    juce::Slider& bar = *bars_[barAt(e.position.x)];
    bar.mouseDoubleClick(e.getEventRelativeTo(&bar));
}

void UprightBars::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (!handDraw_ || bars_.empty()) return juce::Component::mouseWheelMove(e, w);
    juce::Slider& bar = *bars_[barAt(e.position.x)];
    bar.mouseWheelMove(e.getEventRelativeTo(&bar), w);
}
