// The Multi Step Modulator's MENU on the shown track's graph (UiMsm.h; v742; research/UI_DESIGN.md
// {#msm-menu}): the XT's [MAN p. 84]: Reset, Invert, Reverse and the two Shifts (XtMsmGraph.h), its sixteen
// presets, each drawn beside its name, Copy Graph from another track or from a track of a patch of the
// project browsed, and Hand Draw.
#include "PluginProject.h"
#include "UiLook.h"
#include "UiMsm.h"
#include "XtFiles.h"
#include "XtMsm.h"
#include <algorithm>
#include <string>
#include <utility>

namespace {
constexpr int kPickW = 170, kPickH = 30, kGraphW = 84, kPickPad = 8;
constexpr float kMost = 63.0f;   // a step's

// A preset in the menu: its name, then its graph about its middle line
class PresetPick : public juce::PopupMenu::CustomComponent {
public:
    PresetPick(juce::String name, const XtMsmGraph& graph) : name_(std::move(name)), graph_(graph) {}
    void getIdealSize(int& w, int& h) override {
        w = kPickW;
        h = kPickH;
    }
    void paint(juce::Graphics& g) override {
        const bool lit = isItemHighlighted();
        if (lit) g.fillAll(findColour(juce::PopupMenu::highlightedBackgroundColourId));
        const auto ink = lit ? juce::PopupMenu::highlightedTextColourId : juce::PopupMenu::textColourId;
        auto r = getLocalBounds().reduced(kPickPad, 3);
        const auto drawing = r.removeFromRight(kGraphW).toFloat();
        g.setColour(findColour(ink));
        g.setFont(Look::sans(12.0f));
        g.drawText(name_, r, juce::Justification::centredLeft);
        if (!lit) g.setColour(Look::mod);
        const float w = drawing.getWidth() / static_cast<float>(graph_.size());
        for (size_t s = 0; s < graph_.size(); ++s) {
            const float high = static_cast<float>(graph_[s]) / kMost * drawing.getHeight() / 2;
            const float top = drawing.getCentreY() - std::max(high, 0.0f);
            const float x = drawing.getX() + static_cast<float>(s) * w;
            g.fillRect(x, top, w - 1, std::max(std::abs(high), 1.0f));
        }
    }

private:
    const juce::String name_;
    const XtMsmGraph graph_;
};

// A track's graph in a patch's file; false, `why` saying why, for one that can't be read
bool graphOf(const juce::File& patch, int track, XtMsmGraph& graph, std::string* why) {
    const auto bytes = fileBytesOf(patch);
    XtPatchFile read;
    if (!bytes) return xtfile::fail(why, (patch.getFileName() + " can't be read").toRawUTF8());
    if (!xtPatchRead(bytes->data(), bytes->size(), read, why)) return false;
    const XtMsmSettings s = xtMsmSettingsOf(read.store);
    std::copy_n(s.track[track].steps, graph.size(), graph.begin());
    return true;
}
}   // namespace

void MsmView::copyGraph(const juce::File& patch, int from) {
    XtMsmGraph graph {};
    std::string why;
    if (graphOf(patch, from, graph, &why)) shownTrack().putGraph(graph);
    else refused("Graph not copied", why);
}

// An item that does `act` to the view, if it is still there once it is chosen
void MsmView::addTo(juce::PopupMenu& menu, juce::PopupMenu::Item item, std::function<void(MsmView&)> act) {
    item.action = [view = juce::Component::SafePointer<MsmView>(this), act = std::move(act)] {
        if (view != nullptr) act(*view);
    };
    menu.addItem(std::move(item));
}

juce::PopupMenu MsmView::presetMenu() {
    juce::PopupMenu menu;
    for (int n = 0; n < kXtMsmPresetGraphs; ++n) {
        if (n == kXtMsmPresetGraphs / 2) menu.addColumnBreak();
        juce::PopupMenu::Item item("Preset " + juce::String(n + 1));
        item.customComponent = new PresetPick(item.text, xtMsmPresetGraph(n));
        addTo(menu, std::move(item), [n](MsmView& v) { v.shownTrack().putGraph(xtMsmPresetGraph(n)); });
    }
    return menu;
}

// The other tracks', then the patches of the project the patch box browses, the factory's with none browsed
juce::PopupMenu MsmView::copyMenu() {
    juce::PopupMenu menu;
    for (int t = 0; t < kTracks; ++t) {
        juce::PopupMenu::Item item("From track " + juce::String(t + 1));
        item.isEnabled = t != shown();
        addTo(menu, std::move(item), [t](MsmView& v) { v.shownTrack().putGraph(v.track(t).graph()); });
    }
    menu.addSeparator();
    const juce::String browsed = state_.state[modePatches(PluginMode::vsynth).browsedKey].toString();
    const ProjectPatches project = browsedProject(PluginMode::vsynth, browsed);
    juce::PopupMenu patches;
    for (const juce::File& patch : project.patches) {
        juce::PopupMenu tracks;
        for (int t = 0; t < kTracks; ++t)
            addTo(tracks, juce::PopupMenu::Item("Track " + juce::String(t + 1)),
                  [patch, t](MsmView& v) { v.copyGraph(patch, t); });
        patches.addSubMenu(patch.getFileNameWithoutExtension(), std::move(tracks));
    }
    menu.addSubMenu("From a patch of " + projectName(project), std::move(patches), !project.patches.isEmpty());
    return menu;
}

juce::PopupMenu MsmView::graphMenu() {
    juce::PopupMenu menu;
    for (const XtMsmGraphEdit& e : kXtMsmGraphMenu) {
        addTo(menu, juce::PopupMenu::Item(e.name), [run = e.run](MsmView& v) {
            XtMsmGraph g = v.shownTrack().graph();
            run(g);
            v.shownTrack().putGraph(g);
        });
        if (&e == kXtMsmGraphMenu.data()) menu.addSeparator();
    }
    menu.addSubMenu("Preset", presetMenu(), xtMsmTablesLoaded());   // rom.2's: none without it
    menu.addSubMenu("Copy Graph", copyMenu());
    menu.addSeparator();
    juce::PopupMenu::Item draw("Hand Draw");
    draw.isTicked = handDraw_;
    addTo(menu, std::move(draw), [](MsmView& v) { v.setHandDraw(!v.handDraw_); });
    return menu;
}

void MsmView::setHandDraw(bool on) {
    handDraw_ = on;
    for (const auto& t : tracks_) t->bars().setHandDraw(on);
}
