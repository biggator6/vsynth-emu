// VSynthEmuEditorTest's checks of the Time Trip pad (EditorTest.h; v202): what a press, a drag and a release send, the
// XT's pad controllers by the assigns as they stand (X then Y, 1…127 across and up, 0 and 0 to lift); Hold keeping the
// finger, the session keeping Hold, and Hold let go lifting it; an assign OFF leaving the pad nothing to send; and
// (v700) the finger the synth's pad has drawn, the host's controllers' as well as the pad's own.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "../Source/UiLook.h"
#include "../Source/UiTripColumn.h"

namespace {

const char* const kAssignX = "assignTripX";       // Time Trip Assign X's parameter
constexpr float kTripX = 82.0f, kOther = 20.0f;   // its default (CC82, the chart's) and another
constexpr float kOffs[] = { 0.0f, 32.0f };        // its two values that are OFF, "OFF" and "(OFF)" (0x894d82e0)

// The controllers as words: "82=64 83=64 "
std::string controllers(const std::vector<juce::MidiMessage>& got) {
    std::string s;
    for (const auto& m : got)
        s += std::to_string(m.getControllerNumber()) + "=" + std::to_string(m.getControllerValue()) + " ";
    return s;
}

void click(TripPad& pad, juce::Point<float> at) {
    LayoutCheck::pressAt(pad, at);
    pad.mouseUp(LayoutCheck::mouseAt(pad, at, at));
}

std::string where(juce::Point<float> at) {
    return std::to_string(juce::roundToInt(at.x)) + "," + std::to_string(juce::roundToInt(at.y));
}

// The centre, the top right and the bottom left, each clicked: X then Y, up being up, then 0 and 0; a drag from the
// centre to the right edge's middle
void padSends(TripPad& pad, VSynthEmuProcessor& p, TestChecks& check) {
    taken(p);
    const auto r = pad.getLocalBounds().toFloat();
    const juce::Point<float> topRight { r.getRight() - 0.5f, r.getY() + 0.5f };
    const juce::Point<float> bottomLeft { r.getX() + 0.5f, r.getBottom() - 0.5f };
    const std::pair<juce::Point<float>, std::string> cases[] = { { r.getCentre(), "82=64 83=64 82=0 83=0 " },
                                                                 { topRight, "82=127 83=127 82=0 83=0 " },
                                                                 { bottomLeft, "82=1 83=1 82=0 83=0 " } };
    for (const auto& [at, want] : cases) {
        click(pad, at);
        const std::string got = controllers(taken(p));
        check(got == want, "a click at " + where(at) + " sends " + got);
    }
    LayoutCheck::dragFrom(pad, r.getCentre(), { r.getRight() - 0.5f, r.getCentreY() });
    const std::string drag = controllers(taken(p));
    check(drag == "82=64 83=64 82=127 83=64 82=0 83=0 ", "a drag to the right edge sends " + drag);
}

// Hold on: a click leaves the finger where it was, the session keeps Hold; Hold off lifts it
void padHold(LayoutCheck& l, TripPad& pad, VSynthEmuProcessor& p, TestChecks& check) {
    juce::Button* hold = l.buttonOf("Pad Hold");
    check(hold != nullptr, "no Pad Hold under the pad");
    if (hold == nullptr) return;
    taken(p);
    hold->setToggleState(true, juce::sendNotificationSync);
    click(pad, pad.getLocalBounds().toFloat().getCentre());
    const std::string held = controllers(taken(p));
    check(held == "82=64 83=64 " && pad.finger().has_value(), "with Hold, a click sends " + held);
    check((bool)p.apvts.state.getProperty(TripColumn::kPadHold, false), "the session doesn't keep Hold");
    hold->setToggleState(false, juce::sendNotificationSync);
    const std::string lifted = controllers(taken(p));
    check(lifted == "82=0 83=0 " && !pad.finger().has_value(), "Hold let go sends " + lifted);
}

// Another controller on Time Trip Assign X: the pad sends it; each OFF: the pad sends nothing, and knows it (32 too, a
// controller's number that names none, as the firmware reads it)
void padAssigns(TripPad& pad, VSynthEmuProcessor& p, TestChecks& check) {
    taken(p);
    const auto centre = pad.getLocalBounds().toFloat().getCentre();
    setParam(p, kAssignX, kOther);
    click(pad, centre);
    const std::string other = controllers(taken(p));
    check(other == "20=64 83=64 20=0 83=0 ", "with Trip X on CC20, a click sends " + other);
    for (const float off : kOffs) {
        setParam(p, kAssignX, off);
        click(pad, centre);
        const std::string sent = controllers(taken(p));
        check(!pad.canSend() && sent.empty(), "with Trip X at " + std::to_string((int)off) + ", the pad sends " + sent);
    }
    setParam(p, kAssignX, kTripX);
}

// Whether the pad draws a finger at a value's point: the dot in the Time Trip's colour there, once the pad has
// followed the synth (its timer's work)
bool fingerDrawn(TripPad& pad, juce::Point<int> value) {
    pad.follow();
    return drawnIn(pad.createComponentSnapshot(pad.getLocalBounds()), pad.pointOf(value), Look::mod);
}

// v700: the finger the synth's pad has, drawn as the pad draws its own: the host's CC 82 100 and 83 30 (off the
// centre and the diagonals), CC 82 alone moving it, Trip X on CC 20 leaving CC 82 unseen and taking CC 20, CC 83 at 0
// lifting it; the mouse's own finger while it presses, and the synth's lifted by its release a block later.  OSC 1 on
// ANALOG, so the XT's players take every block with no wave.
void padFollows(TripPad& pad, VSynthEmuProcessor& p, TestChecks& check) {
    taken(p);
    const std::vector<juce::String> ids { "oscType", kAssignX };
    setParam(p, "oscType", 0.0f);
    const juce::Point<int> point { 100, 30 };
    check(pad.valueAt(pad.pointOf(point)) == point, "a value's point should read back as the value, as a click does");
    playMessages(p, { controller(82, 100), controller(83, 30) });
    check(fingerDrawn(pad, { 100, 30 }), "the host's CC 82 100 and 83 30 should draw the finger at 100, 30");
    playMessages(p, { controller(82, 20) });
    check(fingerDrawn(pad, { 20, 30 }) && !fingerDrawn(pad, { 100, 30 }), "CC 82 alone should move it to 20, 30");
    setParam(p, kAssignX, kOther);
    playMessages(p, { controller(82, 110) });
    check(fingerDrawn(pad, { 20, 30 }), "with Trip X on CC 20, CC 82 should leave it at 20, 30");
    playMessages(p, { controller(20, 110) });
    check(fingerDrawn(pad, { 110, 30 }), "and CC 20 move it to 110, 30");
    setParam(p, kAssignX, kTripX);
    playMessages(p, { controller(83, 0) });
    check(!fingerDrawn(pad, { 110, 30 }), "CC 83 at 0 should lift it");
    playMessages(p, { controller(82, 100), controller(83, 30) });
    const auto centre = pad.getLocalBounds().toFloat().getCentre();
    LayoutCheck::pressAt(pad, centre);
    check(fingerDrawn(pad, pad.valueAt(centre)) && !fingerDrawn(pad, { 100, 30 }), "a press should draw the mouse's");
    pad.mouseUp(LayoutCheck::mouseAt(pad, centre, centre));
    playMessages(p, {});
    check(!fingerDrawn(pad, pad.valueAt(centre)) && !fingerDrawn(pad, { 100, 30 }), "its release should lift it");
    toDefaults(p, ids);
}

// v700: the pad's timer runs only while the pad is drawn: not under an editor no host shows (as here, with no
// window), on SYNTH once the editor is shown, not under a page that hides the rack, and on SYNTH again
void padFollowsDrawn(TripPad& pad, SynthEditor& ed, TestChecks& check) {
    ed.showPage(Blocks::kSynthPage);
    check(!pad.following(), "the pad's timer should wait for the editor to be shown");
    ed.setVisible(true);
    check(pad.following(), "the pad's timer should run on SYNTH, the editor shown");
    ed.showPage(Blocks::kPlayPage);
    check(!pad.following(), "the pad's timer should stop under the PLAY page");
    ed.showPage(Blocks::kSynthPage);
    check(pad.following(), "and run again on SYNTH");
    ed.setVisible(false);
}

} // namespace

void padChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    TripPad* pad = theOne<TripPad>(ed, "Time Trip pad", check);
    if (pad == nullptr) return;
    padSends(*pad, p, check);
    padHold(l, *pad, p, check);
    padAssigns(*pad, p, check);
    padFollows(*pad, p, check);
    padFollowsDrawn(*pad, ed, check);
}
