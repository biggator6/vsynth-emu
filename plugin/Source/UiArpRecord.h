#pragma once
// The arpeggio pattern card's recorder (v741; research/UI_DESIGN.md {#arp-record}): the XT's Real Rec, Step Rec and Stop
// [MAN pp. 66-67], Step Rec's cursor back and forward (its CURSOR keys; the arrow keys too, ArpPatternEditor's), and a
// line that says what it waits for.  While it records, a timer of its own hands what the audio thread has written
// (XtArpRecording) to the session as an edit does, moves the pattern's cursor to the recorder's step, and gives the
// recorder an edit, or a patch's pattern, made meanwhile.  A recording ends with its page [FW 0x893f8610].
#include "UiArpPattern.h"

class ArpRecordBar : public juce::Component, private juce::Timer {
public:
    ArpRecordBar(VSynthEmuProcessor& p, ArpPatternView& view);
    ~ArpRecordBar() override;
    ArpRecordBar(const ArpRecordBar&) = delete;
    ArpRecordBar& operator=(const ArpRecordBar&) = delete;
    void resized() override;

    void end();                              // a recording stopped
    bool cursorKey(const juce::KeyPress& k); // left or right moved Step Rec's cursor; false: not this bar's
    void follow();                           // the timer's, and the editor's test's
    bool following() const { return isTimerRunning(); }

    juce::TextButton& realRec() { return real_; }
    juce::TextButton& stepRec() { return step_; }
    juce::TextButton& stop() { return stop_; }
    juce::TextButton& back() { return back_; }
    juce::TextButton& forward() { return forward_; }
    const juce::Label& says() const { return says_; }

private:
    VSynthEmuProcessor& p_;
    ArpPatternView& view_;
    juce::TextButton real_ { "REAL REC" }, step_ { "STEP REC" }, stop_ { "STOP" }, back_ { "<" }, forward_ { ">" };
    juce::Label says_;
    XtArpPattern handed_;     // the session's pattern as this last saw or set it
    uint32_t seen_ = 0;       // the recording's changes handed over
    void timerCallback() override { follow(); }
    void own(juce::TextButton& b, const juce::String& tip, std::function<void()> press);
    void record(XtArpRecording::Mode m);
    void exchange();
    void show();
};
