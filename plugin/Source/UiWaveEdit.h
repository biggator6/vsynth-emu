#pragma once
// The WAVE page's wave (v479; research/UI_DESIGN.md, "The pages", WAVE; the user's choice of 2026-11-27): an OSC's
// loaded wave in XT samples (44.1 kHz, the frames every point is counted in), each column its lowest and highest
// sample, a time ruler under it in Start Offset's text; on it its points, each dragged: the Start Offset's line (the
// OSC's parameter, d-8a), the forward loop's ends above the wave (the OSC's Loop Start and End, set to the sample by
// waveLoopPercentFor) and the backward loop's below it (the session's edit, PluginWaveEdits, given to the synth when the
// drag ends), and (v480) the Edit region's ends in the ruler, which Truncate keeps.  A loop is at least
// kWaveLoopShortest long, its start never past its end, as on the XT.  The wheel zooms about the pointer, to a frame a
// column at most; a drag away from the points scrolls the wave.  Its drawing is UiWaveEditPaint.cpp's.
#include "PluginProcessor.h"
#include "PluginWaveEdit.h"
#include "UiWatch.h"
#include "XtFwWaveAids.h"
#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class WaveEditView : public juce::Component {
public:
    WaveEditView(VSynthEmuProcessor& p, int osc);
    enum class Point { none, start, fwdStart, fwdEnd, bwdStart, bwdEnd, editStart, editEnd, current };

    void refresh();                          // the editor's timer: drawn again when the wave, a point or the window moved
    long frames() const { return frames_; }  // the wave's, as the XT holds it; 0 for none
    long first() const { return first_; }    // the window shown: `span` frames from `first`
    long span() const { return span_; }
    long at(Point p) const;                  // where a point is, in frames, as it plays
    juce::Point<float> handle(Point p) const;   // where its handle is drawn: a press there takes it
    float xOf(long frame) const;
    long frameAt(float x) const;
    // v480: Truncate on the Edit region (PluginWaveEdits::truncate, the forward loop's ends by waveLoopAfterCut through
    // the OSC's parameters, as a drag sets them), false where the XT refuses; Revert, the wave as its file has it
    bool truncate();
    void revert();
    // v727 (UiWaveEditSamples.cpp): one of the XT's SAMPLE edits on the Edit region and Current, `value` its number, made
    // by PluginSampleEdit, false where it can't be begun; and its Undo.  The points each leaves are taken by refresh
    int osc() const { return osc_; }
    // (v728: Region's `addTo`, the OSC whose wave it goes to the end of)
    bool editSamples(XtWaveFunction function, int value, std::optional<int> addTo = {});
    bool undoEdit();
    // v729 (UiWaveEditAids.cpp; the XT's SAMPLE screens' aids): the point they move, the last one pressed (a handle, its
    // edge mark, or Current by a click on the wave), and its name; Length Lock, on them and on a drag; Adjust, to the
    // next point, and Zero Cross Search, to where the wave rises through zero, false where nothing moved; whether the
    // wave's samples are there to search; and whether a point is being dragged
    Point chosen() const { return chosen_; }
    void choose(Point p);
    const char* chosenName() const;
    bool locked() const { return locked_; }
    void setLocked(bool on) { locked_ = on; }
    enum class Aid { adjust, zeroCross };
    bool aid(Aid which, bool earlier);
    bool crossable() const;
    bool held() const { return dragging_ != Point::none; }
    // v489 (d-8's file): a file chosen beside the loaded one, the wave written to it as the XT writes one
    // (PluginWaveEdits::save), which says on the status line what came of it
    void saveWave();
    // v481 (UiWaveEditEvents.cpp; the XT's Encode screen, d-9): Current, set by a click on the wave (v657: a click on an
    // event's ▼ puts it on the event's frame, the line at the wave's top giving way to it); the wave's events as
    // it plays them; Current to the event before or after it (the screen's 0x89516a90, 0x89516a00); an event added or
    // deleted there (PluginWaveEdits::editEvent, the XT's own routines then judging it)
    void setCurrent(long frame);
    long current() const { return current_; }
    const std::vector<long>& events() const { return events_; }
    // v690: the steps STEP and EVENT play, each from one bound to the next, in frames (PluginEventsShown::steps)
    const std::vector<long>& steps() const { return steps_; }
    void toEvent(bool after);
    void addEvent();
    void deleteEvent();
    // v696 (the XT's Encode screen's PREVIEW, 0x8943dd5a; XtPreviewAsk.h): the wave played from Current to the event after
    // it, or stopped if it plays; whether this OSC's wave plays; the event after a frame, the last when none is (the
    // screen's 0x89516a00, as Next Event goes); and where the wave plays: the preview's place while it plays, where the
    // XT draws its line (0x8943e2bc), else the newest note's; and whether it can play: a wave with events, no longer
    // than the ask holds (XtPreviewAsk::kMostFrames, 13.5 hours)
    void preview();
    bool previewing() const;
    bool previewable() const;
    long eventAfter(long frame) const;
    long playingAt() const;
    // v655 (the user's word, 2026-12-03): each edit drawn at once, before the encode judges it (PluginEventsShown):
    // the frames added, each a grey ▼ until the wave plays it, and the deleted, whose ▼ isn't drawn; and where an
    // event's ▼ is drawn about, as paintMark takes it
    const std::vector<long>& added() const { return added_; }
    const std::vector<long>& deleted() const { return deleted_; }
    juce::Point<float> eventAt(long frame) const;
    // v657 (the user's word, 2026-12-04): the wave plays as LITE, which has no events, so the page greys its event
    // buttons and says why
    bool lite() const { return lite_; }
    // v484 (the user's word, 2026-11-28): the window `wider` times as wide about its middle, as the wheel zooms about
    // the pointer; the whole wave; and the window shown, as the ruler counts it ("0.00 ms to 2.000 s of 4.000 s")
    void zoomBy(double wider);
    void fit();
    juce::String shown() const;
    // v689 (the user's word, 2026-12-08: the handles "disappear when zoomed into the wave"; UiWaveEditSight.cpp): the
    // wheel on a handle zooms about the handle, kept where it is; a point the window leaves is marked at the wave's edge
    // on its side, in its handle's row and its mark's colour.  Where a point's edge mark is drawn, none while the point
    // is in the window; the window moved, as wide as it is, to put a point in its middle (a press on its edge mark)
    std::optional<juce::Point<float>> edgeMark(Point p) const;
    void showPoint(Point p);
    // Each kind of mark on the wave, in the page's key's order (UiWaveEditPaint.cpp): its colour, the kind a point is,
    // a mark drawn as the view draws it about `centre` (a handle, a line, an event's ▼), and the key's name for it
    // playing: v485; pending (v655): an event added that the wave doesn't play yet
    enum class Mark { loop, backward, edit, start, event, pending, current, playing, kMarks };
    // v485 (the user's word, 2026-11-28): where the newest note plays in this OSC's wave, in frames, as the editor's
    // timer last read it from the synth (XtSynthView::frame); -1 for none
    long playing() const { return playing_; }
    static juce::Colour colourOf(Mark m);
    static Mark markOf(Point p);
    static void paintMark(juce::Graphics& g, Mark m, juce::Point<float> centre);
    static const char* nameOf(Mark m);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum Watched : size_t { kStart, kLoop, kLoopMode, kLoopStart, kLoopEnd, kNone };
    static constexpr float kStrip = 16.0f, kRulerH = 18.0f;   // the handles' strips over and under the wave, the ruler
    static constexpr float kMarkW = 8.0f, kMarkH = 7.0f;      // an event's ▼ (v481; moved here by v484 for paintMark)

    VSynthEmuProcessor& processor_;
    const int osc_;
    Watch watch_;                                 // Start Offset, Loop, Loop Mode, Loop Start, Loop End
    std::shared_ptr<const PluginWaveView> view_;
    int viewGen_ = -1;
    long frames_ = 0, first_ = 0, span_ = 0;
    PluginWaveEdit bwd_;                          // the backward loop as drawn: the synth's, or the one being dragged
    long editFrom_ = 0, editTo_ = 0;              // the Edit region, both ends kept (the XT's Edit Start and End)
    long current_ = 0;                            // the XT's Current (v481)
    long playing_ = -1;                           // the playhead (v485)
    std::unique_ptr<juce::FileChooser> chooser_;  // Save Wave's (v489)
    std::vector<long> events_;                    // the wave's events as it plays them, in frames
    std::vector<long> added_, deleted_;           // the session's edits it doesn't play yet (v655)
    std::vector<long> steps_;                     // v690: STEP's and EVENT's steps' bounds
    bool lite_ = false;                           // v657
    Point dragging_ = Point::none;
    Point chosen_ = Point::editStart;             // v729: the aids'
    bool locked_ = false;
    bool scrolling_ = false;
    long grabbedFirst_ = 0;
    float grabbedX_ = 0.0f;
    std::vector<PluginWaveView::Column> columns_;  // the window's, made again when it moves
    long madeFirst_ = -1, madeSpan_ = -1;

    static size_t watchedOf(Point p);             // the watched parameter a point is, kNone for the page's own
    juce::Rectangle<float> wave() const;          // the wave's area, between the handles' strips, over the ruler
    Point nearest(juce::Point<float> at) const;
    void place(Point p, long frame);
    void dragPoint(Point p, long frame);          // v729: place, with Length Lock's other end
    void placeRegion(const std::array<Point, 2>& ends, std::pair<long, long> to);
    static Point otherEnd(Point p);
    void gestures(Point p, bool begin);
    void ownBackward();
    bool takeAid(const XtWavePoints& was, const std::optional<XtWavePoints>& now);
    void paintChosen(juce::Graphics&) const;
    void setLoopEnd(size_t i, long frame, long frames);
    void zoomAbout(float x, double wider);
    // v689 (UiWaveEditSight.cpp): the x the wheel zooms about, a handle's where the pointer is on one; a point's side of
    // the window (-1 before it, 1 past it, 0 in it); the point off the window whose edge mark a press at `pos` is on,
    // the nearest the window of those there; a press there taken, the point shown (true), or none; the edge marks drawn
    static constexpr float kEdgeW = 7.0f, kEdgeH = 11.0f;   // an edge mark's arrow
    float zoomCentre(juce::Point<float> pos) const;
    int sideOf(Point p) const;
    std::optional<Point> edgeAt(juce::Point<float> pos) const;
    bool pressedEdge(juce::Point<float> pos);
    void paintEdges(juce::Graphics&) const;
    void makeColumns();
    void paintPoints(juce::Graphics&) const;
    void paintRuler(juce::Graphics&) const;
    void paintEvents(juce::Graphics&) const;
    void readEvents();                            // the events and the edits from the processor, drawn again (v655)
    // v657: the ▼s drawn, each its frame and its mark (paintEvents draws them); and the frame of the one a press at
    // `at` is on, in the marks' band at the wave's top and within reach of its middle, the nearest; none for none
    std::vector<std::pair<long, Mark>> marks() const;
    std::optional<long> eventNear(juce::Point<float> at) const;
    void takeEditPoints();                        // v727: the points an edit or its Undo left
    void readPlaying();                           // the playhead from the synth, its old and new columns drawn again
};
