#pragma once
// D's look (research/UI_DESIGN.md, "The redesign, D": "The look"): its palette, the drawing's size and regions, its type,
// and the LookAndFeel that draws knobs, switches, boxes and buttons in it (UI step 1).
#include "UiParts.h"
#include "UiSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace Look {

// Each the skin worn's as it is used (v720; UiSkin.h, their values UiSkin.cpp's rows)
using Skins::Skin, Skins::Tone;
inline constexpr Tone ground { &Skin::ground };       // window, page bar
inline constexpr Tone header { &Skin::header };       // header, footer
inline constexpr Tone panel { &Skin::panel };         // rack panels, path blocks, the header's boxes
inline constexpr Tone raised { &Skin::raised };       // buttons and boxes on a panel
inline constexpr Tone lower { &Skin::lower };         // the lower panel
inline constexpr Tone field { &Skin::field };         // displays: the wave, curves, the pad, routes
inline constexpr Tone edge { &Skin::edge };           // a panel's border
inline constexpr Tone divider { &Skin::divider };     // lines between regions, the selected list entry, a big knob's cap
inline constexpr Tone track { &Skin::track };         // a knob's track, an outlined button
inline constexpr Tone text { &Skin::text };           // values, names on panels
inline constexpr Tone label { &Skin::label };         // a control's name
inline constexpr Tone muted { &Skin::muted };         // hints, secondary text
inline constexpr Tone dim { &Skin::dim };             // arrows and marks, never text
inline constexpr Tone accent { &Skin::accent };       // value arcs, the selected block, what is on
inline constexpr Tone mod { &Skin::mod };             // modulation, LFO curves, Matrix routes, the Time Trip
inline constexpr Tone ready { &Skin::ready };         // the ROM's state when it is loaded
inline constexpr Tone warning { &Skin::warning };     // the ROM's state when it isn't
inline constexpr Tone onLit { &Skin::onLit };         // text and marks on the accent or a block's colour
inline constexpr Tone whiteKey { &Skin::whiteKey };   // the footer's keys
inline constexpr Tone blackKey { &Skin::blackKey };

// D's colours as a page of cards takes them, in the skin worn: the Effects panel on D's FX page (UI step 4)
Ui::Palette cards();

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
    void wear();   // v720: the skin worn now, for every control drawn from here on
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
