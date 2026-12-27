// The WAVES page's list: see UiVc2WaveList.h (v811).  Checked by VSynthEmuEditorTest (EditorVc2WavesTest.cpp).
#include "UiVc2WaveList.h"
#include "UiLibraryColumn.h"
#include "UiLook.h"
#include <utility>

namespace {
std::vector<LibraryRow> waveRows(const Vc2WaveLibrary& library, const std::set<int>& played) {
    std::vector<LibraryRow> rows;
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) {
        const Vc2LibraryFile* f = library.at(n);
        rows.push_back({ n, f != nullptr ? f->name() : std::string(), f != nullptr, played.contains(n),
                         f != nullptr && f->link() });
    }
    return rows;
}
} // namespace

Vc2WaveList::Vc2WaveList() : rows_(waveRows({}, {})) {
    list_.setModel(this);
    list_.setRowHeight(LibraryColumn::kRowH);
    list_.setColour(juce::ListBox::backgroundColourId, Look::field);
    list_.setTitle("waves");
    addAndMakeVisible(list_);
    list_.selectRow(0);
}

Vc2WaveList::~Vc2WaveList() { list_.setModel(nullptr); }

bool Vc2WaveList::show(const Vc2WaveLibrary& library, const std::set<int>& played) {
    std::vector<LibraryRow> rows = waveRows(library, played);
    if (rows == rows_) return false;
    rows_ = std::move(rows);
    list_.repaint();
    return true;
}

void Vc2WaveList::choose(int number) { list_.selectRow(number - 1); }

int Vc2WaveList::chosen() const { return juce::jmax(0, list_.getSelectedRow()) + 1; }

void Vc2WaveList::resized() { list_.setBounds(getLocalBounds()); }

int Vc2WaveList::getNumRows() { return Vc2WaveLibrary::kNumbers; }

void Vc2WaveList::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (row < 0 || row >= getNumRows()) return;
    paintLibraryRow(g, { 0, 0, width, height }, rows_[(size_t)row], { selected, false, {} });
}

void Vc2WaveList::selectedRowsChanged(int) {
    if (onChoose) onChoose(chosen());
}

void Vc2WaveList::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (onHear) onHear(row + 1);
}

void Vc2WaveList::returnKeyPressed(int) {
    if (onHear) onHear(chosen());
}

void Vc2WaveList::deleteKeyPressed(int) {
    if (onDelete) onDelete(chosen());
}
