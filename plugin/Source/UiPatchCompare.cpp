// The patch box's Compare (v739; PluginCompare.h, research/UI_DESIGN.md {#patch-compare}): a switch, lit from the press
// while the saved patch loads and is heard, off again at the next press or by whatever ends it.
#include "PluginCompare.h"
#include "UiParts.h"
#include "UiPatchBox.h"

namespace {
constexpr const char* kTip = "Hear the saved patch, the one Save would replace, in place of the one being edited. "
                             "Press again to go back; an edit goes back too";
constexpr const char* kNothing = "Compare: no saved patch to hear. Load one, or save this one";
// In PluginCompare::State's order: off, loading, on
constexpr std::array<const char*, 3> kLines { "", "Compare: loading the saved patch",
                                              "Compare: the saved patch is heard" };
} // namespace

PatchBox::~PatchBox() {
    if (palette_ != nullptr) palette_->leave();
    vc2Compare_.end(processor_);
    processor_.compare().stop();   // nothing would show it goes on
}

void PatchBox::compare() {
    PluginCompare& c = processor_.compare();
    std::string why;
    if (c.state() != PluginCompare::State::off) {
        c.stop();
        return refresh();
    }
    const bool done = c.start(&why);
    said(done, "Not compared", why);
}

void PatchBox::showCompare() {
    const PluginCompare& c = processor_.compare();
    const bool any = c.saved() != juce::File();
    Ui::showSwitch(compare_, c.state() != PluginCompare::State::off, any ? kTip : kNothing, any);
}

juce::String PatchBox::compareLine() const {
    if (vc2Compare_.on()) return "comparing: Save... goes back to the edit";   // the VC-2's own (v804)
    return kLines[static_cast<size_t>(processor_.compare().state())];
}
