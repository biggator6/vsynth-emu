// The WAVE page's view and the XT's SAMPLE edits (UiWaveEdit.h, v727): what an edit is given of the view's points, and
// where they are after it, which rom.2 says (PluginSampleEdit)
#include "UiWaveEdit.h"

bool WaveEditView::editSamples(XtWaveFunction function, int value, std::optional<int> addTo) {
    if (frames_ <= 0) return false;
    const PluginSampleEdit::Points at { frames_, editFrom_, editTo_, this->at(Point::current) };
    return processor_.sampleEdit().begin(osc_, { function, at, value, addTo });
}

bool WaveEditView::undoEdit() {
    return processor_.sampleEdit().undo(osc_);
}

void WaveEditView::takeEditPoints() {
    const auto left = processor_.sampleEdit().takePoints(osc_, frames_);
    if (!left) return;
    editFrom_ = left->from;
    editTo_ = left->to;
    if (left->current) setCurrent(*left->current);
}
