// PATCH Copy's and RHYTHM Copy's window: see UiPatchCopy.h (v736).
#include "UiPatchCopy.h"
#include "PluginKitKeys.h"
#include "PluginProcessor.h"
#include "UiLook.h"
#include <utility>

namespace {
constexpr int kLineH = 24, kNameW = 40, kCellW = 84, kPad = 12, kButtonW = 80;
constexpr int kTemp = 1, kStoredFirst = 2;   // the source box's items: TEMP, then the project's
constexpr int kItemFirst = 1;                // the others', as an item's ID can't be 0
constexpr int kZoneParts = 4;                // the parts of a zone, the first row of buttons
constexpr int kGroup = 7360;                 // the buttons' radio group, each row's its parent's own
// The windows' buttons, XtCopyPart's order [MAN p. 73]
constexpr std::array<const char*, kXtCopyParts> kPartNames { "ZONE", "OSC", "COSM", "TVA", "MFX", "CHORUS", "REVERB",
                                                             "ARP", "STEP MOD" };

int chosenIn(const juce::ComboBox& box) { return box.getSelectedId() - kItemFirst; }
size_t partRow(int part) { return part < kZoneParts ? 0 : 1; }
} // namespace

PatchCopyView::PatchCopyView(VSynthEmuProcessor& p, ListedProject project, std::function<void()> done)
    : processor_(p), project_(everyCategory(std::move(project))), kit_(PluginKits::playing(p) != 0), done_(std::move(done)) {
    Look::setTextLook(title_, Look::sans(12.0f, "Bold", 0.1f), Look::text, juce::Justification::centredLeft);
    title_.setText(kit_ ? "RHYTHM COPY" : "PATCH COPY", juce::dontSendNotification);
    for (juce::Label* l : { &from_, &to_, &said_ })
        Look::setTextLook(*l, Look::sans(11.0f), Look::label, juce::Justification::centredLeft);
    from_.setText("From", juce::dontSendNotification);
    to_.setText("To", juce::dontSendNotification);
    for (juce::Label* l : { &title_, &from_, &to_, &said_ }) addAndMakeVisible(*l);
    std::array<juce::StringArray, 2> names;
    for (int part = 0; part < static_cast<int>(kXtCopyParts); ++part)
        names[partRow(part)].add(kPartNames[static_cast<size_t>(part)]);
    for (size_t row = 0; row < parts_.size(); ++row) {
        parts_[row] = std::make_unique<Ui::Segmented>(names[row], kGroup, Look::cards());
        const int first = row == 0 ? 0 : kZoneParts;
        parts_[row]->onChange = [this, first](int i) { choosePart(static_cast<XtCopyPart>(first + i)); };
        addAndMakeVisible(*parts_[row]);
    }
    for (juce::ComboBox& b : boxes_) {
        b.getProperties().set(Look::editorsOwn, true);
        addAndMakeVisible(b);
    }
    fill();
    for (juce::ComboBox& b : boxes_) b.onChange = [this] { show(); };
    execute_.onClick = [this] { copy(); };
    addAndMakeVisible(execute_);
    choosePart(XtCopyPart::zone);
    setSize(kWidth, kHeight);
}

void PatchCopyView::open(VSynthEmuProcessor& p, const ListedProject& project, juce::Component& at,
                         std::function<void()> done) {
    juce::CallOutBox::launchAsynchronously(std::make_unique<PatchCopyView>(p, project, std::move(done)),
                                           at.getScreenBounds(), nullptr);
}

juce::Button& PatchCopyView::partButton(XtCopyPart part) {
    const int at = static_cast<int>(part);
    const size_t row = partRow(at);
    return parts_[row]->choice(row == 0 ? at : at - kZoneParts);
}

// The source: what plays, then the project's; the zones or the kit's keys, on the panel's; an OSC's or a COSM's two
void PatchCopyView::fill() {
    juce::ComboBox& from = boxes_[kFrom];
    from.addItem(kit_ ? "The kit playing" : "The patch playing", kTemp);
    const PatchLister& list = patchLister(kit_);
    for (int i = 0; i < list.count(project_); ++i) {
        from.addItem(list.name(project_, i), kStoredFirst + i);
        from.setItemEnabled(kStoredFirst + i, list.here(project_, i));
    }
    from.setSelectedId(kTemp, juce::dontSendNotification);
    const int count = kit_ ? kKitKeys : kXtZones;
    const int key = PluginKitKeys::current(processor_).value_or(kKitFirstKey) - kKitFirstKey;
    for (const Box b : { kFromAt, kToAt }) {
        for (int i = 0; i < count; ++i)
            boxes_[b].addItem(kit_ ? Ui::keyName(kKitFirstKey + i) : "Zone " + juce::String(i + 1), kItemFirst + i);
        boxes_[b].setSelectedId(kItemFirst + (kit_ ? key : processor_.panelZone()), juce::dontSendNotification);
    }
}

void PatchCopyView::choosePart(XtCopyPart part) {
    part_ = part;
    for (int i = 0; i < static_cast<int>(kXtCopyParts); ++i) {
        const auto each = static_cast<XtCopyPart>(i);
        partButton(each).setToggleState(each == part, juce::dontSendNotification);
    }
    const juce::String unit = part == XtCopyPart::cosm ? "COSM " : "OSC ";
    for (const Box b : { kFromUnit, kToUnit }) {
        const int was = juce::jmax(0, chosenIn(boxes_[b]));
        boxes_[b].clear(juce::dontSendNotification);
        for (int i = 0; i < 2; ++i) boxes_[b].addItem(unit + juce::String(i + 1), kItemFirst + i);
        boxes_[b].setSelectedId(kItemFirst + was, juce::dontSendNotification);
        boxes_[b].setEnabled(xtCopyOfTwo(part));
    }
    for (const Box b : { kFromAt, kToAt }) boxes_[b].setEnabled(xtCopyOfZone(part));
    show();
}

PluginCopyAsk PatchCopyView::asked() const {
    PluginCopyAsk ask;
    ask.part = part_;
    const int stored = boxes_[kFrom].getSelectedId() - kStoredFirst;
    if (stored >= 0) ask.stored = kit_ ? stored + 1 : stored;   // a kit by its number
    const int first = kit_ ? kKitFirstKey : 0;
    ask.fromAt = first + chosenIn(boxes_[kFromAt]);
    ask.toAt = first + chosenIn(boxes_[kToAt]);
    ask.fromUnit = chosenIn(boxes_[kFromUnit]);
    ask.toUnit = chosenIn(boxes_[kToUnit]);
    return ask;
}

void PatchCopyView::show() {
    const juce::String none = PluginPatchCopy::whyNot(asked());
    execute_.setEnabled(none.isEmpty());
    // The XT's copy of the pattern runs on over the steps, so it is said before it is made
    const bool brings = none.isEmpty() && part_ == XtCopyPart::arpeggio;
    Look::showText(said_, brings ? juce::String("Brings the Step Modulator's settings too, as on the XT") : none,
                   Look::muted);
}

void PatchCopyView::copy() {
    std::string why;
    const bool made = PluginPatchCopy::run(processor_, project_.project, asked(), &why);
    const juce::String word = made ? juce::String("Completed!") : "Not copied: " + juce::String(why);
    Look::showText(said_, word, made ? Look::text : Look::warning);
    if (made && done_) done_();
}

void PatchCopyView::resized() {
    auto r = getLocalBounds().reduced(kPad, 8);
    const auto line = [&r] {
        const auto cells = r.removeFromTop(kLineH);
        r.removeFromTop(Look::gap);
        return cells;
    };
    title_.setBounds(line());
    for (const auto& p : parts_) p->setBounds(line());
    const auto cellsOf = [&](juce::Label& name, Box at, Box unit) {
        auto cells = line();
        name.setBounds(cells.removeFromLeft(kNameW));
        boxes_[unit].setBounds(cells.removeFromRight(kCellW));
        cells.removeFromRight(Look::gap);
        boxes_[at].setBounds(cells.removeFromRight(kCellW));
        cells.removeFromRight(Look::gap);
        return cells;
    };
    boxes_[kFrom].setBounds(cellsOf(from_, kFromAt, kFromUnit));
    cellsOf(to_, kToAt, kToUnit);
    auto foot = r.removeFromTop(kLineH);
    execute_.setBounds(foot.removeFromRight(kButtonW));
    said_.setBounds(foot);
}

void PatchCopyView::paint(juce::Graphics& g) { g.fillAll(Look::panel); }
