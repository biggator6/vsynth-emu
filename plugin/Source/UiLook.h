#pragma once
// D's look (research/UI_DESIGN.md, "The redesign, D": "The look"): its palette, the drawing's size and regions, its type,
// and the LookAndFeel that draws knobs, switches, boxes and buttons in it (UI step 1).
#include "UiParts.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace Look {

inline const juce::Colour ground  { 0xFF141518 };   // window, page bar
inline const juce::Colour header  { 0xFF0F1012 };   // header, footer
inline const juce::Colour panel   { 0xFF1C1E22 };   // rack panels, path blocks, the header's boxes
inline const juce::Colour raised  { 0xFF24272D };   // buttons and boxes on a panel
inline const juce::Colour lower   { 0xFF1A1C20 };   // the lower panel
inline const juce::Colour field   { 0xFF0F1012 };   // displays: the wave, curves, the pad, routes
inline const juce::Colour edge    { 0xFF2C2F36 };   // a panel's border
inline const juce::Colour divider { 0xFF2A2D33 };   // lines between regions, the selected list entry, a big knob's cap
inline const juce::Colour track   { 0xFF33363D };   // a knob's track, an outlined button
inline const juce::Colour text    { 0xFFECEDEF };   // values, names on panels
inline const juce::Colour label   { 0xFFA3A8B2 };   // a control's name
inline const juce::Colour muted   { 0xFF8E949F };   // hints, secondary text
inline const juce::Colour dim     { 0xFF6B717C };   // arrows and marks, never text
inline const juce::Colour accent  { 0xFFF5A524 };   // value arcs, the selected block, what is on
inline const juce::Colour mod     { 0xFF46C2E0 };   // modulation, LFO curves, Matrix routes, the Time Trip
inline const juce::Colour ready   { 0xFF5FD28B };   // the ROM's state when it is loaded
inline const juce::Colour warning { 0xFFE8743B };   // the ROM's state when it isn't

// D's colours as a page of cards takes them: the Effects panel on D's FX page (UI step 4)
inline const Ui::Palette cards { ground, panel, edge, label, text, field, accent };

// The drawing's own size, scaled whole between these (UI_DESIGN.md, "The window")
inline constexpr int width = 1200, height = 750;
inline constexpr float minScale = 0.75f, maxScale = 2.0f;   // v719; 0.8 to 1.2 before
// The regions, top to bottom, and the rack's and lower panel's insets
inline constexpr int headerH = 48, pageBarH = 34, pathH = 52, rackH = 304, lowerH = 272, footerH = 40;
inline constexpr int inset = 12, gap = 8, radius = 8;

// The names' face and the values' face, at a size in the drawing's units (a CSS px of the mock-up)
juce::Font sans(float size, const char* style = "Regular", float spacing = 0.0f);
juce::Font mono(float size);
// A switch (Feel::drawToggleButton): its pill's width, the gap before its text, and the text's face, which it cuts with
// dots and never squeezes (v202: the layout check measures a switch's text by them)
inline constexpr float switchPillW = 26.0f, switchGap = 8.0f;
// A bar's fill over its field, enabled and not (UiFields.h's Bar; v658: named, so the colour checks see its blend)
inline constexpr float barFillAlpha = 0.6f, barFillAlphaOff = 0.25f;
juce::Font switchFont();
// A label of text alone in a face and colour: no border, no clicks, squeezed to 80% before it is cut
void setTextLook(juce::Label& l, const juce::Font& font, juce::Colour colour,
                 juce::Justification just = juce::Justification::centred);

// A label's text now, in the colour that says what it means (a state: ready or not, a name or none)
void showText(juce::Label& l, const juce::String& words, juce::Colour colour);
// A label's line set, and the label shown or hidden (v715: DETAILS', the routes' and the lower panel's)
void showLine(juce::Label& l, const juce::String& words, bool shown);

// A block's own colour (v658, UiBlockColours.h), set on the component that holds the block's controls (a rack panel,
// a block's views in the lower panel): what it holds draws in it where it drew the accent
inline constexpr int blockColourId = 0x7a5c0001;
// The colour a control draws in: its block's, from the nearest component that holds one, else the accent
juce::Colour blockColour(const juce::Component& c);

// A rack panel's frame: its face and its border, `lit` (its block's colour, v658) when its block is selected
void paintPanel(juce::Graphics& g, juce::Rectangle<int> bounds, bool selected, juce::Colour lit = accent);
// A rack panel's name, a label (so the layout's check sees it whole)
void panelName(juce::Label& l, const juce::String& name);
// A control's name, over or beside a bar or a box, as a knob's is under it (UI step 3)
void fieldName(juce::Label& l, const juce::String& name);

// Where a knob's sweep starts and ends: 135° to 405° in the mock-up's angles, from 12 o'clock as JUCE counts them
inline constexpr float sweepStart = 1.25f * juce::MathConstants<float>::pi;
inline constexpr float sweepEnd = 2.75f * juce::MathConstants<float>::pi;

// A slider's properties a knob's modulation ring reads: where the modulation reaches, as proportions of the range
inline const juce::Identifier modLo { "modLo" }, modHi { "modHi" };
// A toggle drawn as a power dot rather than a switch, by this property
inline const juce::Identifier power { "power" };
// A control that is the editor's own and no parameter's, by this property (v453: the V-Synth's Pad Hold, where the
// VC-2's is a parameter of the same name); the editor's test doesn't look for a parameter it moves
inline const juce::Identifier editorsOwn { "editorsOwn" };

class Feel : public juce::LookAndFeel_V4 {
public:
    Feel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                          juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted,
                              bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return sans(11.0f, "Bold"); }
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return sans(11.0f, "Semibold"); }
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getLabelFont(juce::Label& l) override { return l.getFont(); }
};

}
