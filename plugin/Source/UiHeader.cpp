// D's header (UiHeader.h; UI step 1; the modes, v453)
#include "UiHeader.h"
#include "PluginFactoryBank.h"
#include "PluginParamIds.h"
#include "PluginVc2Params.h"
#include "UiControls.h"
#include "UiLook.h"
#include "UiParts.h"
#include "UiVc2Mic.h"
#include "XtBuildId.h"
#include <array>

namespace {
// Where each part sits, left to right, in the drawing's units (UI_DESIGN.md, "The window")
constexpr int kLeft = 16, kModeX = 176, kModeW = 64, kPatchW = 400, kCompareW = 62, kPatchH = 32;
constexpr int kTempoX = 812, kTempoLabelW = 46, kTempoW = 56, kEffectsW = 84, kRomStateW = 96, kRomW = 60;
constexpr int kButtonH = 26, kMicW = 84, kMicGap = 8, kPaletteW = 84;
constexpr int kVc2Tempo = 0x13a, kVc2Clock = 0x43;   // [FW] the VC-2's Patch Tempo and Clock Source (0 INT, 1 MIDI)
constexpr auto kOpen = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
constexpr std::array<const char*, 2> kModeName { "V-SYNTH", "VC-2" };   // in PluginMode's order, where the switch was

// The tempo played: the mode's Patch Tempo, or with its Clock Source on the host's the one the host tells, once it has
// told one (v712, v714 the VC-2's), to the hundredth as hosts show theirs
juce::String tempoPlayed(const VSynthEmuProcessor& p, juce::AudioProcessorValueTreeState& state) {
    const bool vc2 = p.mode() == PluginMode::vc2;
    const juce::String clock = vc2 ? vc2HostParamId(kVc2Clock, 0, 0) : juce::String(Params::kClockSource);
    const juce::String patch = vc2 ? vc2HostParamId(kVc2Tempo, 0, 0) : juce::String(Params::kPatchTempo);
    const float told = p.modulation().hostTempo();
    const bool onHost = state.getRawParameterValue(clock)->load() >= 0.5f;
    return onHost && told > 0.0f ? juce::String(told, 2) : Controls::currentText(state, patch);
}
}

Header::Header(VSynthEmuProcessor& p)
    : processor_(p), mode_(p.mode()), patch_(p), effectsAtt_(p.apvts, Params::kFxOn, effects_) {
    MidiLearn::attach(effects_, Params::kFxOn);   // v463
    Look::setTextLook(build_, Look::mono(10.0f), Look::muted, juce::Justification::centredLeft);
    build_.setText(juce::String(xtBuildId()) + "  " + xtBuildTime(), juce::dontSendNotification);
    Look::setTextLook(tempo_, Look::mono(11.0f), Look::text);
    Look::setTextLook(romState_, Look::sans(11.0f), Look::label, juce::Justification::centredRight);
    romState_.setMinimumHorizontalScale(0.5f);
    rom_.onClick = [this] { chooseRom(); };
    mic_.onClick = [this] { if (onMic) onMic(); };
    addChildComponent(mic_);
    paletteOpen_.setTooltip("The patches kept at hand: eight banks of eight, each with its mic setting");
    paletteOpen_.onClick = [this] { patch_.openPalette(paletteOpen_); };
    addChildComponent(paletteOpen_);
    const std::initializer_list<juce::Component*> parts = { &build_, &patch_, &tempo_, &romState_, &rom_, &effects_ };
    for (juce::Component* c : parts) addAndMakeVisible(c);
    mic_.setVisible(mode_ == PluginMode::vc2);
    paletteOpen_.setVisible(mode_ == PluginMode::vc2);
    patch_.setMode(mode_);
    refresh();
}

void Header::refresh() {
    const bool vc2 = mode_ == PluginMode::vc2;
    patch_.refresh();
    tempo_.setText(tempoPlayed(processor_, processor_.apvts), juce::dontSendNotification);
    Look::showText(romState_, processor_.getStatusText(), processor_.hasRom() ? Look::ready : Look::warning);
    if (!vc2) return;
    const bool heard = Vc2Mic::heard(processor_);   // the MIC chip: the vocoder heard as far as the editor sees, or why not
    mic_.setColour(juce::TextButton::textColourOffId, heard ? Look::ready : Look::warning);
    mic_.setTooltip(Vc2Mic::status(processor_));
}

void Header::resized() {
    const int mid = getHeight() / 2;
    build_.setBounds(kLeft, 29, kModeX - kLeft - 8, 13);
    patchBox_ = { (getWidth() - kPatchW) / 2, mid - kPatchH / 2, kPatchW, kPatchH };
    if (mode_ == PluginMode::vc2) {   // the MIC chip at the patch box's right, the box narrower by it
        auto whole = patchBox_;
        mic_.setBounds(whole.removeFromRight(kMicW).withSizeKeepingCentre(kMicW, kButtonH));
        patchBox_ = whole.withTrimmedRight(kMicGap);
        paletteOpen_.setBounds(patchBox_.getX() - kMicGap - kPaletteW, mid - kButtonH / 2, kPaletteW, kButtonH);
    }
    if (mode_ == PluginMode::vsynth) patchBox_ = patchBox_.withLeft(patchBox_.getX() - kCompareW);   // v739: Compare
    patch_.setBounds(patchBox_);
    tempoBox_ = { kTempoX + kTempoLabelW, mid - 12, kTempoW, 24 };
    tempo_.setBounds(tempoBox_);
    auto right = getLocalBounds().withLeft(tempoBox_.getRight() + 12).withTrimmedRight(Look::inset);
    effects_.setBounds(right.removeFromLeft(kEffectsW).withSizeKeepingCentre(kEffectsW, 24));
    rom_.setBounds(right.removeFromRight(kRomW).withSizeKeepingCentre(kRomW, kButtonH));
    right.removeFromRight(8);
    romState_.setBounds(right.removeFromRight(kRomStateW).withSizeKeepingCentre(kRomStateW, 20));
}

void Header::paint(juce::Graphics& g) {
    g.fillAll(Look::header);
    g.setColour(Look::divider);
    g.fillRect(getLocalBounds().removeFromBottom(1));
    Ui::drawText(g, "V-SYNTH EMU", { kLeft, 7, kModeX - kLeft, 22 }, { Look::sans(15.0f, "Bold", 0.12f), Look::text });
    Ui::drawText(g, kModeName[static_cast<size_t>(mode_)], { kModeX, getHeight() / 2 - 12, 2 * kModeW, 24 },
                 { Look::sans(13.0f, "Bold", 0.08f), Look::label, juce::Justification::centredLeft });
    Ui::fillRounded(g, tempoBox_.toFloat(), Look::panel, 4.0f);
    Ui::drawText(g, "Tempo", tempoBox_.translated(-kTempoLabelW, 0).withWidth(kTempoLabelW - 6),
                 { Look::sans(11.0f), Look::label, juce::Justification::centredRight });
}

void Header::chooseRom() {
    const juce::File home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
    chooser_ = std::make_unique<juce::FileChooser>("Choose the V-Synth XT firmware image (V-SynthXT.rom.2.bin)", home,
                                                   "*.bin");
    chooser_->launchAsync(kOpen, [this](const juce::FileChooser& fc) { romChosen(fc.getResult()); });
}

void Header::romChosen(const juce::File& file) {
    if (file.existsAsFile() && processor_.setRomFile(file)) playFactoryFirst(processor_);
    refresh();
}
