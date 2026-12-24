// The WAVES page's body: see UiVc2WavesView.h (v811).  Checked by VSynthEmuEditorTest (EditorVc2WavesTest.cpp).
#include "UiVc2WavesView.h"
#include "UiLook.h"
#include "UiParts.h"
#include <utility>

namespace {
constexpr int kListW = 320, kPictureH = 260, kLineH = 26, kToW = 220, kWordH = 16, kAboutLines = 4, kChangeLines = 5;
constexpr int kPictureInset = 8, kDigits = 3;

juce::String numbered(int number) { return juce::String(number).paddedLeft('0', kDigits); }
} // namespace

Vc2WavesView::Vc2WavesView(Vc2PcmDisplay::Source source) : picture_(std::move(source)) {
    addAndMakeVisible(list_);
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) to_.addItem(numbered(n), n);
    to_.setSelectedId(1, juce::dontSendNotification);
    nameNumbers();
    to_.setTooltip("The other number: where Copy and Move put the wave, and what Exchange trades it for");
    to_.getProperties().set(Look::editorsOwn, true);   // no parameter (LayoutCheck's walk)
    addAndMakeVisible(to_);
}

Vc2WavesView::~Vc2WavesView() = default;

juce::TextButton& Vc2WavesView::add(Button b) {
    auto button = std::make_unique<juce::TextButton>(b.name);
    button->setTooltip(b.tip);
    button->onClick = std::move(b.does);
    addAndMakeVisible(*button);
    buttons_.push_back({ std::move(button), b.line, b.width, b.lit });
    return *buttons_.back().button;
}

void Vc2WavesView::light(const State& s) {
    for (const Made& m : buttons_) m.button->setEnabled(m.lit(s));
}

void Vc2WavesView::show(const Vc2WaveLibrary& library, const std::set<int>& played) {
    if (list_.show(library, played)) nameNumbers();
}

void Vc2WavesView::nameNumbers() {
    const int chosen = to_.getSelectedId();
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) {
        const LibraryRow& row = list_.rowOf(n);
        to_.changeItemText(n, numbered(n) + (row.filled ? "  " + juce::String(row.name) : juce::String("  (empty)")));
    }
    to_.setText(to_.getItemText(to_.indexOfItemId(chosen)), juce::dontSendNotification);
}

void Vc2WavesView::draw(uint64_t seq) {
    const std::pair<int, uint64_t> of { list_.chosen(), seq };
    if (std::exchange(drawn_, of) != of) repaint(pictureArea_);
}

void Vc2WavesView::say(const juce::String& about, const juce::String& change) {
    if (std::exchange(about_, about) != about) repaint(aboutArea_);
    if (std::exchange(change_, change) != change) repaint(changeArea_);
}

void Vc2WavesView::paint(juce::Graphics& g) {
    Ui::fillRounded(g, pictureArea_.toFloat(), Look::field, 6.0f);
    const int number = list_.chosen();
    picture_.paint(g, pictureArea_.reduced(kPictureInset), number, numbered(number), Look::accent);
    Ui::drawWrapped(g, about_, aboutArea_, { Look::sans(11.0f), Look::label }, kAboutLines);
    Ui::drawWrapped(g, change_, changeArea_, { Look::sans(11.0f), Look::text }, kChangeLines);
}

void Vc2WavesView::layLine(Line line, juce::Rectangle<int> r) {
    if (line == Line::tools) {
        to_.setBounds(r.removeFromLeft(kToW));
        r.removeFromLeft(Look::gap);
    }
    for (const Made& m : buttons_) {
        if (m.line != line) continue;
        m.button->setBounds(r.removeFromLeft(m.width));
        r.removeFromLeft(Look::gap);
    }
}

void Vc2WavesView::resized() {
    auto r = getLocalBounds();
    list_.setBounds(r.removeFromLeft(kListW));
    r.removeFromLeft(Look::gap);
    pictureArea_ = r.removeFromTop(kPictureH);
    for (const Line line : { Line::wave, Line::tools }) {
        r.removeFromTop(Look::gap);
        layLine(line, r.removeFromTop(kLineH));
    }
    r.removeFromTop(Look::gap);
    aboutArea_ = r.removeFromTop(kAboutLines * kWordH);
    changeArea_ = r.removeFromTop(kChangeLines * kWordH);
}
