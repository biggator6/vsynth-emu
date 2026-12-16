// A LIBRARY pane (UiLibraryPane.h; v611)
#include "UiLibraryPane.h"
#include "UiCard.h"
#include "UiLook.h"
#include "UiParts.h"
#include <chrono>

namespace {
constexpr int kSizeW = 90;
constexpr int kTakeMs = 50;   // how often a read is looked at while it runs
}

juce::Identifier libraryPaneKey(int pane) {
    return juce::Identifier("libraryPane" + juce::String(pane + 1));
}

LibraryPane::LibraryPane(VSynthEmuProcessor& p, int pane)
    : processor_(p), pane_(pane), project_(p.library().panes[static_cast<size_t>(pane)]) {
    wireTools();
    for (const XtEditColumn& c : kXtEditColumns) {
        auto& made = *columns_.emplace_back(std::make_unique<LibraryColumn>(c.kind));
        made.onSelect = [this](XtEditKind kind, const std::vector<int>& numbers) { selected(kind, numbers); };
        addAndMakeVisible(made);
    }
    wireEdits();
    column(XtEditKind::patch).onDouble = [this](int number) { play(number); };
    edited({});   // v613: the project an earlier window held shown, its edits with it; the tools lit
}

LibraryPane::~LibraryPane() {
    stopTimer();
    for (auto& c : columns_) c->show(nullptr);
}

LibraryColumn& LibraryPane::column(XtEditKind kind) {
    return **std::ranges::find(columns_, kind, [](const auto& c) { return c->kind(); });
}

void LibraryPane::open(const juce::File& folder) {
    if (reading_.valid()) return;
    processor_.apvts.state.setProperty(libraryPaneKey(pane_), folder.getFullPathName(), nullptr);
    readingFolder_ = folder;
    reading_ = std::async(std::launch::async, [folder] { return libraryOpen(folder); });
    lightTools();
    startTimer(kTakeMs);
    repaint();
}

void LibraryPane::waitForRead() {
    if (!reading_.valid()) return;
    reading_.wait();
    take();
}

void LibraryPane::timerCallback() {
    if (reading_.valid() && reading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) take();
}

// The read's project listed: each column shown it before the one it showed goes
void LibraryPane::take() {
    stopTimer();
    hold(reading_.get());
}

void LibraryPane::hold(LibraryProject made) {
    auto held = std::make_unique<LibraryProject>(std::move(made));
    for (auto& c : columns_) c->show(held.get());
    project_ = std::move(held);
    edited({});
}

void LibraryPane::clearSelection() {
    for (auto& c : columns_) {
        c->clearSelection();
        c->light({});
    }
}

// A selection in one column: the other's cleared and its partners lit there, none lit in its own; the page told
void LibraryPane::selected(XtEditKind kind, const std::vector<int>& numbers) {
    for (auto& c : columns_) {
        if (c->kind() == kind) {
            c->light({});
            continue;
        }
        c->clearSelection();
        c->light(project_ ? libraryPartners(*project_, kind, numbers) : std::set<int> {});
    }
    if (onSelect) onSelect(pane_);
}

LibraryPane::Line LibraryPane::line() const {
    if (reading_.valid()) return { "Reading " + readingFolder_.getFileName() + "...", Look::muted };
    if (project_ == nullptr) return { "No project: Open... one", Look::muted };
    const juce::String name = libraryName(*project_);
    if (!project_->edit) return { name + ": " + juce::String(project_->why), Look::warning };
    if (!said_.empty()) return { name + ": " + juce::String(said_), Look::warning };
    juce::StringArray marks;   // v613: "edited" while the model holds edits its folder doesn't
    if (project_->readOnly) marks.add("read only");
    if (libraryEdited(*project_)) marks.add("edited");
    return { name + (marks.isEmpty() ? juce::String() : " (" + marks.joinIntoString(", ") + ")"), Look::text };
}

void LibraryPane::paint(juce::Graphics& g) {
    Look::paintPanel(g, getLocalBounds(), false);
    auto title = getLocalBounds().reduced(Card::kPad).removeFromTop(Card::kTitleH);
    const auto size = title.removeFromRight(kSizeW);
    const Line said = line();
    Ui::drawText(g, said.text, title, { Look::sans(12.0f, "Semibold"), said.colour });
    if (project_ != nullptr && project_->edit)
        Ui::drawText(g, juce::File::descriptionOfSizeInBytes((juce::int64)project_->waveBytes), size,
                     { Look::sans(11.0f), Look::muted, juce::Justification::centredRight });
}

void LibraryPane::resized() {
    auto r = getLocalBounds().reduced(Card::kPad);
    r.removeFromTop(Card::kTitleH + Card::kGap);   // the title line, painted
    layTools(r.removeFromTop(Card::kTitleH));
    r.removeFromTop(Card::kGap);
    const int count = static_cast<int>(columns_.size());
    const int width = (r.getWidth() - Look::gap * (count - 1)) / count;
    for (auto& c : columns_) {
        c->setBounds(r.removeFromLeft(width));
        r.removeFromLeft(Look::gap);
    }
}
