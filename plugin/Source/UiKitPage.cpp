// The ZONES page in Rhythm mode: see UiKitPage.h (v733).
#include "UiKitPage.h"
#include "PluginProcessor.h"
#include "UiControlGrid.h"
#include "UiFooter.h"
#include "UiLook.h"
#include "UiParts.h"
#include <algorithm>

namespace {
constexpr int kKeysH = 30, kNamesH = 14, kBarGap = 6, kValueH = 14, kValueW = 40;   // the graph's
constexpr int kSaysGap = 24, kArrowW = 28, kByW = 170, kAmountsW = 300;
constexpr int kOctave = 12;
constexpr float kFaint = 0.3f;
const juce::Identifier kByKeyboard { "kitByKeyboard" };

int slotOfKey(int key) { return xtKitSlot(key).value_or(0); }

juce::StringArray amountNames() {
    juce::StringArray names;
    for (const KitAmount& a : kKitAmounts) names.add(a.name);
    return names;
}

// What an OSC of the panel's plays: ANALOG, its wave by its file's name, the input; none switched off
juce::String playsHere(const VSynthEmuProcessor& p, const XtSynth::OscControls& o, int osc) {
    if (!o.on) return {};
    const juce::String wave = p.getLoadedFileName(osc);
    const std::array<juce::String, 3> types { "analog", wave.isEmpty() ? juce::String("no wave") : wave, "EXT IN" };
    const auto type = (size_t)juce::jlimit(0, (int)types.size() - 1, o.oscType);
    return "OSC " + juce::String(osc + 1) + " plays " + types[type];
}

// The five knobs, with what plays the key beside them
class KeyBody : public juce::Component {
public:
    explicit KeyBody(Controls::State& state) : knobs_(state, rows()) {
        Look::setTextLook(says, Look::sans(12.0f), Look::label, juce::Justification::centredLeft);
        addAndMakeVisible(knobs_);
        addAndMakeVisible(says);
    }
    juce::Label says;
    int height() const { return knobs_.heightFor(kKnobsW); }
    void resized() override {
        auto r = getLocalBounds();
        knobs_.setBounds(r.removeFromLeft(kKnobsW));
        r.removeFromLeft(kSaysGap);
        says.setBounds(r);
    }

private:
    static constexpr int kKnobsW = (int)kKitAmounts.size() * (ControlGrid::kCell + ControlGrid::kGap);
    ControlGrid knobs_;
    static ControlGrid::Rows rows() {
        ControlGrid::Rows made;
        for (const KitAmount& a : kKitAmounts) made.push_back({ a.id, a.name });
        return made;
    }
};
} // namespace

void KitGraph::show(Shown shown) {
    if (shown == shown_) return;
    shown_ = std::move(shown);
    repaint();
}

juce::Rectangle<int> KitGraph::column(int key) const {
    const int at = key - kKitFirstKey, x = getWidth() * at / kKitKeys;
    return { x, 0, getWidth() * (at + 1) / kKitKeys - x, getHeight() };
}

void KitGraph::mouseDown(const juce::MouseEvent& e) {
    for (int key = kKitFirstKey; key <= kKitLastKey && onPick; ++key)
        if (column(key).contains(e.getPosition())) return onPick(key);
}

// From where the amount is 0 to where it is, as its knob's arc: Pan's from its middle
void KitGraph::paintBar(juce::Graphics& g, int key) const {
    const KitKey& k = shown_.keys[(size_t)(key - kKitFirstKey)];
    const int value = k.amount[shown_.amount];
    const auto whole = column(key).withTrimmedTop(kValueH).withTrimmedBottom(kKeysH + kNamesH + kBarGap).toFloat();
    const bool selected = shown_.selected == key;
    const auto yOf = [&](float v) { return whole.getBottom() - whole.getHeight() * shown_.range->convertTo0to1(v); };
    const float zero = yOf(0.0f), at = yOf((float)value);
    if (selected) Ui::fillRounded(g, whole, Look::divider, 3.0f);
    const float top = std::min(zero, at), bottom = std::max(top + 1.0f, std::max(zero, at));
    const juce::Colour colour = Footer::zoneColour(slotOfKey(key));
    Ui::fillRounded(g, whole.reduced(2.0f, 0.0f).withTop(top).withBottom(bottom),
                    k.sounds ? colour : colour.withAlpha(kFaint), 2.0f);
    if (!selected) return;
    const auto text = column(key).withHeight(kValueH).withSizeKeepingCentre(kValueW, kValueH);
    Ui::drawText(g, juce::String(value), text.constrainedWithin(getLocalBounds()),
                 { Look::mono(11.0f), Look::text, juce::Justification::centred });
}

void KitGraph::paintKey(juce::Graphics& g, int key) const {
    const auto its = column(key).withTrimmedBottom(kNamesH);
    const auto face = its.withTop(its.getBottom() - kKeysH).toFloat().reduced(1.0f, 0.0f);
    const juce::Colour colour = juce::MidiMessage::isMidiNoteBlack(key) ? Look::blackKey : Look::whiteKey;
    Ui::fillRounded(g, face, shown_.selected == key ? (juce::Colour)Look::accent : colour, 2.0f);
    if (key % kOctave != 0) return;
    const auto name = column(key).removeFromBottom(kNamesH).withSizeKeepingCentre(kValueW, kNamesH);
    Ui::drawText(g, Ui::keyName(key), name.constrainedWithin(getLocalBounds()),
                 { Look::mono(10.0f), Look::label, juce::Justification::centred });
}

void KitGraph::paint(juce::Graphics& g) {
    Ui::fillRounded(g, getLocalBounds().withTrimmedBottom(kNamesH).toFloat(), Look::field, 4.0f);
    if (shown_.keys.size() != (size_t)kKitKeys || shown_.range == nullptr) return;
    for (int key = kKitFirstKey; key <= kKitLastKey; ++key) {
        paintBar(g, key);
        paintKey(g, key);
    }
}

KitPage::KitPage(VSynthEmuProcessor& p) : processor_(p) {
    kitCard_ = std::make_unique<Card>("SETUP");
    graph_ = &kitCard_->setBody(std::make_unique<KitGraph>());
    graph_->onPick = [this](int key) { pick(key); };
    const Tabs::Style style { Look::sans(11.0f, "Bold", 0.06f), 0, 12 };
    amounts_ = &kitCard_->toTitle(std::make_unique<Tabs>(amountNames(), style), kAmountsW);
    amounts_->onChoose = [this](int) { refresh(); };
    keyCard_ = std::make_unique<Card>("KEY");
    auto body = std::make_unique<KeyBody>(p.apvts);
    says_ = &body->says;
    bodyH_ = body->height();
    keyCard_->setBody(std::move(body));
    byKeyboard_ = &keyCard_->toTitle(std::make_unique<juce::ToggleButton>("Select Note by KBD"), kByW);
    byKeyboard_->setToggleState(p.apvts.state.getProperty(kByKeyboard, true), juce::dontSendNotification);
    byKeyboard_->getProperties().set(Look::editorsOwn, true);   // no parameter's
    byKeyboard_->setTooltip("The key played, on a MIDI keyboard or below, is the one edited");
    byKeyboard_->onClick = [this] {
        processor_.apvts.state.setProperty(kByKeyboard, byKeyboard_->getToggleState(), nullptr);
    };
    const auto arrow = [this](const char* text, const char* id, int by) {
        auto* made = &keyCard_->toTitle(std::make_unique<juce::TextButton>(juce::String::fromUTF8(text)), kArrowW);
        made->setComponentID(id);
        made->onClick = [this, by] { step(by); };
        return made;
    };
    after_ = arrow("\xe2\x80\xba", "kitKeyAfter", 1);
    before_ = arrow("\xe2\x80\xb9", "kitKeyBefore", -1);
    addAndMakeVisible(*kitCard_);
    addAndMakeVisible(*keyCard_);
}

void KitPage::step(int by) {
    if (const auto key = PluginKitKeys::current(processor_)) pick(*key + by);
}

// A key played before the page showed isn't picked as it does
void KitPage::visibilityChanged() {
    heard_ = processor_.midiIn().lastHeard();
    wanted_.reset();
}

void KitPage::takePlayed() {
    const uint32_t now = processor_.midiIn().lastHeard();
    if (now == heard_) return;
    heard_ = now;
    const int key = PluginMidiIn::keyHeard(now);
    if (byKeyboard_->getToggleState() && key >= kKitFirstKey && key <= kKitLastKey) pick(key);
}

void KitPage::refresh() {
    takePlayed();
    const bool free = !PluginZonePanel::busy(processor_);
    if (wanted_ && free) {   // refused by an encode a switch itself began, it is asked for again (PluginZonePanel.h)
        juce::String why;
        const bool there = PluginKitKeys::select(processor_, *wanted_, &why);
        if (there || why != kZoneSwitchBusy) wanted_.reset();
    }
    const auto key = PluginKitKeys::current(processor_);
    const auto amount = (size_t)amounts_->chosen();
    graph_->show({ PluginKitKeys::all(processor_), key, amount,
                   processor_.apvts.getParameter(kKitAmounts[amount].id) });
    before_->setEnabled(free && key && *key > kKitFirstKey);
    after_->setEnabled(free && key && *key < kKitLastKey);
    const juce::String tip = free ? juce::String() : juce::String(kZoneSwitchBusy);
    for (juce::TextButton* b : { before_, after_ }) b->setTooltip(tip);
    showKey(key);
}

// The card's name the key's, and the line beside its knobs: the patch it is of, its zone, and what plays it or why it is
// silent
void KitPage::showKey(std::optional<int> key) {
    keyCard_->setHeading(key ? "KEY " + Ui::keyName(*key) : juce::String("KEY"));
    const XtSynth::Controls c = processor_.currentControls();
    juce::StringArray plays { playsHere(processor_, c, 0), playsHere(processor_, c.osc2, 1) };
    plays.removeEmptyStrings();
    const int kit = PluginKits::playing(processor_), slot = processor_.panelNumber() / kXtZones;
    const juce::String of = kitLabel(kit) + ", patch " + juce::String(kitPatchNumber(std::max(kit, 1), slot))
                            + ", zone " + juce::String(processor_.panelZone() + 1);
    const juce::String what = plays.isEmpty() ? juce::String("OSCs off, silent") : plays.joinIntoString(", ");
    Look::showText(*says_, of + ": " + what, Look::label);
}

void KitPage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    keyCard_->setBounds(r.removeFromBottom(keyCard_->heightFor(bodyH_)));
    r.removeFromBottom(Look::gap);
    kitCard_->setBounds(r);
}

KitZonesPage::KitZonesPage(VSynthEmuProcessor& p) : ZonesPage(p), processor_(p), kit_(p) {
    addChildComponent(kit_);
    showMode();
}

void KitZonesPage::showMode() {
    const bool kit = PluginKits::playing(processor_) != 0;
    if (kit_.isVisible() == kit) return;
    showCards(!kit);
    kit_.setVisible(kit);
}

void KitZonesPage::visibilityChanged() {
    showMode();
    kit_.visibilityChanged();
}

void KitZonesPage::refreshKit() {
    showMode();
    if (kit_.isVisible()) kit_.refresh();
}

void KitZonesPage::resized() {
    ZonesPage::resized();
    kit_.setBounds(getLocalBounds());
}
