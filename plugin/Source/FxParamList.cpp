// A list of effect parameters: see FxParamList.h (out of FxPanel.cpp, v801).
#include "FxParamList.h"
#include "XtFxValueText.h"
#include <cmath>

namespace {
constexpr int kParamH = 24, kNameW = 130, kValueW = 92, kScrollBarW = 12, kEdge = 4, kColumnGap = 16;
}

void styleFxLabel(juce::Label& l, const Ui::Palette& c) {
    l.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    l.setColour(juce::Label::textColourId, c.label);
    l.setJustificationType(juce::Justification::centredLeft);
    l.setMinimumHorizontalScale(0.7f);
}

void styleFxSlider(juce::Slider& s, int textBoxW, const Ui::Palette& c) {
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setColour(juce::Slider::textBoxTextColourId, c.text);
    s.setColour(juce::Slider::textBoxBackgroundColourId, c.field);
    s.setColour(juce::Slider::textBoxOutlineColourId, c.line);
    s.setColour(juce::Slider::trackColourId, c.accent);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxW, 20);
}

FxParamList::FxParamList(const Ui::Palette& palette, Source source, int columns)
    : colours_(palette), source_(std::move(source)), columns_(juce::jmax(1, columns)) {
    setViewedComponent(&grid_, false);
    setScrollBarsShown(true, false);
}

FxParamList::~FxParamList() { setViewedComponent(nullptr, false); }

void FxParamList::show(const std::vector<XtFxParam>& params) {
    while (rows_.size() < params.size()) {
        auto row = std::make_unique<Row>();
        styleFxLabel(row->name, colours_);
        styleFxSlider(row->value, kValueW, colours_);
        grid_.addChildComponent(row->name);
        grid_.addChildComponent(row->value);
        rows_.push_back(std::move(row));
    }
    for (size_t i = 0; i < rows_.size(); ++i) {
        const bool shown = i < params.size();
        rows_[i]->name.setVisible(shown);
        rows_[i]->value.setVisible(shown);
        rows_[i]->value.onValueChange = nullptr;
        rows_[i]->id = -1;
        if (shown) give(*rows_[i], params[i]);
    }
    shown_ = (int)params.size();
    lay();
    setViewPosition(0, 0);
}

void FxParamList::give(Row& row, const XtFxParam& p) {
    row.id = p.id;
    row.def = p.def;
    row.name.setText(p.name, juce::dontSendNotification);
    // The text before the range, as setRange() shows it: the same number can read differently on the next parameter.
    row.value.textFromValueFunction = [this, p](double v) {
        return juce::String(source_.text(p, (int)std::lround(v)));
    };
    row.value.valueFromTextFunction = [this, &row, p](const juce::String& typed) {
        const auto text = [this, &p](int v) { return source_.text(p, v); };
        const int now = (int)std::lround(row.value.getValue());
        return (double)xtValueOfText(text, p.low, p.high, typed.toStdString(), now);
    };
    row.value.setRange(p.low, p.high, 1.0);
    row.value.setDoubleClickReturnValue(true, p.def);
    row.value.onValueChange = [this, &row] { source_.set(row.id, (int)std::lround(row.value.getValue())); };
}

void FxParamList::follow() {
    for (auto& row : rows_)
        if (row->id >= 0 && !row->value.isMouseButtonDown(true) && !row->value.hasKeyboardFocus(true))
            row->value.setValue(source_.get(row->id, row->def), juce::dontSendNotification);
}

void FxParamList::resized() {
    juce::Viewport::resized();
    lay();
}

// Down the first column as far as the place goes, or an even share of the columns where the list is longer
void FxParamList::lay() {
    const int width = getWidth() - kScrollBarW;
    const int down = columns_ == 1 ? juce::jmax(1, shown_)
                                   : juce::jmax(1, getHeight() / kParamH, (shown_ + columns_ - 1) / columns_);
    const int columnW = (width - (columns_ - 1) * kColumnGap) / columns_;
    grid_.setSize(width, juce::jmin(down, shown_) * kParamH);
    for (int i = 0; i < (int)rows_.size(); ++i) {
        juce::Rectangle<int> b((i / down) * (columnW + kColumnGap), (i % down) * kParamH, columnW, kParamH);
        rows_[(size_t)i]->name.setBounds(b.removeFromLeft(kNameW));
        rows_[(size_t)i]->value.setBounds(b.withTrimmedRight(kEdge));
    }
}
