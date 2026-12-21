#pragma once
// D's lower panel (research/UI_DESIGN.md, "The blocks and the lower panel"; UI step 3): the selected block's name over its
// list (SELECTED, DETAILS, ENVELOPES, LFOs), and the chosen view: SELECTED, the block's envelopes, its LFO and what
// reaches it (MOD, which has none of them, shows its DETAILS there); DETAILS, its other settings; ENVELOPES and LFOs,
// every one at once, a click opening its block.  Each block's views are made once from its kind's row and its index;
// only the shown ones are visible, and only they follow what moves.
#include "UiBlockKinds.h"
#include "UiDetails.h"
#include "UiEnvelope.h"
#include "UiLfo.h"
#include "UiOverviews.h"
#include "UiRoutes.h"
#include "UiTabs.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>

// The list: its names down its width, the chosen one filled
class ViewList : public Tabs {
public:
    ViewList();
    std::vector<juce::Rectangle<int>> tabs() const override;

protected:
    void paintTab(juce::Graphics& g, int tab, juce::Rectangle<int> r) const override;
};

class LowerPanel : public juce::Component {
public:
    // Made from a mode's path (v453: the VC-2's for a zone; the V-Synth's by default)
    explicit LowerPanel(Controls::State& state, const Blocks::Path& path = Blocks::kPath);
    enum class View { selected, details, envelopes, lfos };

    std::function<void(int block)> onSelect;   // a click on an overview's tile: an index into Blocks::kPath
    void setSelected(int block);
    void showView(View v);
    View view() const { return (View)list_.chosen(); }
    void refresh();                            // the shown views' routes and faces, if what they follow has moved
    ViewList& list() { return list_; }

    // A block's views (none where its kind has none), and the overviews
    EnvelopeView* envelopes(int block) { return blocks_[(size_t)block].env.get(); }
    LfoView* lfo(int block) { return blocks_[(size_t)block].lfo.get(); }
    RoutesView* routes(int block) { return blocks_[(size_t)block].routes.get(); }
    DetailsView& details(int block) { return *blocks_[(size_t)block].details; }
    Overview& allEnvelopes() { return allEnvelopes_; }
    Overview& allLfos() { return allLfos_; }
    const juce::Label& why() const { return why_; }   // v715: why the selected block is faint; hidden if it isn't

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // A column of SELECTED: its view and its width across
    struct Column {
        juce::Component* view;
        int width;
    };
    struct BlockViews {
        std::unique_ptr<EnvelopeView> env;
        std::unique_ptr<LfoView> lfo;
        std::unique_ptr<RoutesView> routes;
        std::unique_ptr<DetailsView> details;
        std::array<Column, 3> columns() const;
    };
    ViewList list_;
    juce::Label name_, why_;
    std::array<BlockViews, Blocks::kCount> blocks_;
    EnvelopesOverview allEnvelopes_;
    LfosOverview allLfos_;
    Blocks::Path path_;
    int selected_ = Blocks::kFirstSelected;
    std::optional<juce::Colour> lit_;   // the selected block's colour (v658); none: a mode without block colours
    void showNow();
    juce::Rectangle<int> viewArea() const;
};
