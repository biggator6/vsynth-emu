#pragma once
// VSynthEmuEditorTest's parts (EditorTest.cpp): the rack's checks, EditorRackTest.cpp (UI step 2), the lower panel's,
// EditorLowerTest.cpp (UI step 3), and the pages', EditorPagesTest.cpp (UI step 4), with what they share
#include "LayoutCheck.h"
#include "TestChecks.h"
#include "../Source/UiBlockKinds.h"
#include "../Source/UiEditor.h"
#include <functional>
#include <vector>

// What the editor has queued for the synth, taken (the keys' notes, the pad's controllers; v201, v202)
inline std::vector<juce::MidiMessage> taken(VSynthEmuProcessor& p) {
    std::vector<juce::MidiMessage> got;
    p.takeFromEditor([&got](const juce::MidiMessage& m) { got.push_back(m); });
    return got;
}

// A click on a part drawn (moved here from EditorArpTest.cpp in v809, the chords' card taking it too)
inline void pressLift(juce::Component& c, juce::Point<int> at) {
    LayoutCheck::pressAt(c, at.toFloat());
    c.mouseUp(LayoutCheck::mouseAt(c, at.toFloat(), at.toFloat()));
}

// Whether a snapshot holds a colour at a point inside it (moved here from EditorWaveZoomTest.cpp in v700, the Time
// Trip pad's finger check taking it too)
inline bool drawnIn(const juce::Image& shot, juce::Point<float> at, juce::Colour c) {
    const auto p = at.toInt();
    return shot.getBounds().contains(p) && shot.getPixelAt(p.x, p.y) == c;
}

// Whether two drawings are the same (EditorZoneTest.cpp's; here from v733, the kit's page's check taking it too)
inline bool sameImage(const juce::Image& a, const juce::Image& b) {
    for (int y = 0; y < std::min(a.getHeight(), b.getHeight()); ++y)
        for (int x = 0; x < std::min(a.getWidth(), b.getWidth()); ++x)
            if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false;
    return true;
}

// A page as the kind it should be, shown; none, and said, if it isn't (moved here from EditorPagesTest.cpp in v480,
// the WAVE page's checks taking it too)
template <class T>
T* shownPage(SynthEditor& ed, int page, TestChecks& check) {
    auto* view = dynamic_cast<T*>(ed.pageView(page));
    check(view != nullptr, std::string(Blocks::kPages[(size_t)page]) + " isn't the page it should be");
    if (view != nullptr) ed.showPage(page);
    return view;
}

// Whether a press at c's point `at` reaches c: the hit test of the editor's drawing (which holds every control, and is
// shown where the editor's window isn't in a test) at that point of it (EditorZoneTest.cpp's, v684; shared by v696's
// EditorWavePreviewTest.cpp)
inline bool hits(SynthEditor& ed, juce::Component& c, juce::Point<int> at) {
    juce::Component& drawing = ed.drawing();
    return drawing.getComponentAt(drawing.getLocalPoint(&c, at)) == &c;
}

// The one T in the editor's drawing (its footer, its pad), or none, and said
template <class T>
T* theOne(SynthEditor& ed, const std::string& what, TestChecks& check) {
    const auto all = LayoutCheck::allOf<T>(ed.drawing());
    check(all.size() == 1, "the editor hasn't one " + what);
    return all.size() == 1 ? all.front() : nullptr;
}

// Which instance of its kind a block is, by the prefixes its kind's parameters take (an OSC's, a COSM's); a kind of one
// instance has none to hold its controls to (count 0).  The VC-2's (v453) by `instance`, which says which instance a
// parameter is, or -1 for one of no instance of the kind, or another zone's
struct Owner {
    std::function<juce::String(int)> prefix;
    int count = 0, index = 0;
    std::function<int(const juce::String&)> instance;
};
Owner ownerOf(const Blocks::Block& b);
// How many of a panel's knobs show (its face's)
int visibleKnobs(juce::Component& panel);
// Every control shown under root moved through the real controls; each must move its owner's own parameters alone
void movesOwn(LayoutCheck& l, juce::Component& root, const juce::String& where, const Owner& own, TestChecks& check);
// Each face of a Type in turn: the parameter set, then at(face); the Type left as it was found
void eachFace(VSynthEmuProcessor& p, const juce::String& typeId, int faces, const std::function<void(int)>& at);

// Each OSC's and COSM's panel as the editor opens: its face's knobs shown, as its table gives them
void freshFaces(SynthEditor& ed, TestChecks& check);
// Every instance's panel, on every face of its Type: its table's knobs all there, and its controls moving its own
// instance's parameters alone; a press on each panel's name selecting its block
void rackChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// A COSM panel's display drawn as a response and read back (EditorCosmCurveTest.cpp; v692): its peak by the face's
// resonance knob, at its corner's knob; none on a face with no resonance knob.  The VC-2's on its own faces
void cosmCurveChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
void vc2CosmCurveChecks(SynthEditor& vc2, VSynthEmuProcessor& p, TestChecks& check);
// The Structure's flow beside the path's Structure box (EditorStructureFlowTest.cpp; v695): each Type's boxes where the
// XT Owner's Manual's charts put them, drawn there as the parameter moves, between the chips and the label; none on the
// VC-2's path
void structureFlowChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
void vc2StructureFlowChecks(SynthEditor& vc2, TestChecks& check);
// A block nothing of which is heard drawn faint (EditorUnheardTest.cpp; v715): the VC-2's COSM 2 on the path, in the
// rack, in the lower panel and its overviews, the lower panel's line saying why; every other block, either mode's, whole
void unheardChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The LIBRARY page (EditorLibraryTest.cpp; v611): a pane on a copy of the factory project less a patch, every number's
// row as the model reads the folder, a played wave's mark drawn, a click, Shift and Cmd selecting and each selection's
// partners lit, the panes' selections apart, a double-click playing a patch and browsing it, a refused project and a
// folder that isn't one said, and the session keeping each pane's folder; none in the VC-2's editor
void libraryChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);
void noLibrary(SynthEditor& vc2, TestChecks& check);
// The SAMPLING page (EditorSamplingTest.cpp; v721): its buttons, line and bars in each phase of a take, and the
// folder asked for
void samplingChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);
// With a folder: every page, block and view of both editors drawn into it, in each skin (EditorSnapshots.cpp)
void snapshots(SynthEditor& ed, SynthEditor& vc2, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check);
// With a folder: the editor drawn at each Structure Type into it, synth-structure-1…3.png
void structureFlowSnapshots(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check);
// The lower panel: each block's views laid out, its tables' rows all made, each instance's controls moving its own
// parameters; a curve's point dragged, a Matrix route appearing and its amount moved, the list's and the overviews'
// presses
void lowerChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The other pages (EditorPagesTest.cpp, UI step 4): each MSM track, Matrix Control and zone made whole and moving its own
// parameters alone; the FX page's four pages; each effect on the path opening its own
void pagesChecks(LayoutCheck& l, SynthEditor& ed, TestChecks& check);
// The OSC displays (EditorWaveTest.cpp, v200): the analog oscillator's own cycles at the panel's settings, following them;
// a loaded wave's view, holding the file's own extremes; test waves are written in `folder`
void waveChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// The WAVE page (EditorWavePageTest.cpp, v479): the Start Offset's line and both loops' ends dragged to the frame, as
// XtSynth reads them, the backward loop's edit kept in the session, the wheel's zoom, the rack's line while it's held
void wavePageChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Its Truncate (EditorWaveCutTest.cpp, v480): the Edit region kept, the loops as the XT leaves them, a cut of a cut,
// the session, a 48 kHz file cut on the XT's import, a SOLO wave cut LITE, Revert
void waveCutChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Its events (EditorWaveEventTest.cpp, v481): the XT's own add and delete in the encode, the law at its edges, the
// refusals said, Next and Prev, the session, a depth's change dropping them
void waveEventChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Its zoom and key (EditorWaveZoomTest.cpp, v484): Fit, - and + about the middle and their readout, the key's marks
// in the colours the view draws them
void waveZoomChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Its playhead (EditorWavePlayTest.cpp, v485): a held note's place on the wave, moving on at the wave's rate, on each of
// the four players, none on an OSC that's off or once the note has ended
void wavePlayChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Its NEXT NOTE (EditorWaveStepTest.cpp, v690): in STEP each button then a note in the step it asked for, in EVENT the
// key named for Current's step playing it, in RETRIGGER the buttons greyed
void waveStepChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// v706 (EditorWaveBurstTest.cpp): a burst of event edits encoded in about one encode's time, each edit played and counted
void waveBurstChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// The WAVE page's PREVIEW (EditorWavePreviewTest.cpp; v696)
void wavePreviewChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& folder,
                       TestChecks& check);
// Its Save Wave (EditorWaveSaveTest.cpp, v489): the session's loops and Truncate written as the XT writes a wave, read
// back, and the saved file loaded back
void waveSaveChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// Save Wave in a project (EditorWaveSaveSlotTest.cpp, v678): a project's wave offered its folder's next slot, a wave at
// no slot beside itself; a cut wave saved there, the OSC then on the saved file with the kept frames; a save whose OSC
// has another file since leaves it there
void waveSaveSlotChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check);
// The footer's keyboard (EditorKeysTest.cpp, v201): a key's press, drag and release as their notes, a press sounding
// through processBlock, and the fold
void keyChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The window's size (EditorViewTest.cpp, v719): each of the View menu's sizes, the size kept as an editor closes and
// opened at by the next, none kept by one nobody resized, a screen too small for it, the keyboard folded at a size
void viewChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The skins (EditorSkinTest.cpp, v720), in either mode, on editors of its own: from colourChecks and vc2ColourChecks
void skinChecks(VSynthEmuProcessor& p, TestChecks& check);
// The Time Trip pad (EditorPadTest.cpp, v202): a press's, a drag's and a release's controllers by the assigns as they
// stand, Hold, an assign OFF
void padChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The arpeggio pattern's card (EditorArpTest.cpp, v468): each edit of the XT's Pattern Edit through it into the session,
// Value and the buttons following the cursor, the clears and INIT, the pattern played and back from a saved session
void patternChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// Its recorder (EditorArpRecordTest.cpp, v741): REAL REC, STEP REC, STOP and the arrow keys
void recorderChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The VC-2 mode (EditorVc2Test.cpp, v453; research/UI_DESIGN_VC2.md), on the VC-2's processor and editor: v499 no
// switch and none of the V-Synth's pages; each page and block at three sizes (`sizes`), each zone's, OSC's and COSM's controls on every face moving their own
// parameters alone, after a change of zone too, each Matrix Control's and zone's; and (EditorVc2TextTest.cpp) the
// controls' kinds (d-8), their text (d-9) and the mic's checks, each failing on its own cause
void vc2Checks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check,
               const std::function<void()>& sizes);
void vc2TextChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// Its FX page's card of the effect types' own parameters (EditorVc2TypesTest.cpp, v801)
void vc2TypesChecks(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// Its VOCODER page's card of the eight mic settings (EditorVc2MicCardTest.cpp, v807), a project made in `work`, and a
// picture of the page on each type into `pictures`, none for no folder
void vc2MicCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                      TestChecks& check);
// Its PLAY page's card of the twelve chords (EditorVc2ChordTest.cpp, v809)
void vc2ChordCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                        TestChecks& check);
// v814: the PATCH PALETTE (EditorVc2PaletteTest.cpp)
void vc2PaletteCardChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                          TestChecks& check);
// Its WAVES page (EditorVc2WavesTest.cpp, v811), a wave to import made in `work`
void vc2WavesPageChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, const juce::File& pictures,
                        TestChecks& check);
// The page with each block's type of the most rows, into a folder
void vc2TypesSnapshots(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& dir, TestChecks& check);
// Whether c is drawn: a size, and it and every parent up to root shown (the editor is on no desktop, so not isShowing;
// EditorTest.cpp's, from v474 the VC-2's check that it has no INIT too)
bool seen(juce::Component* c, juce::Component& root);
// The patch box's project (EditorPatchBoxTest.cpp, v601): its arrows grey with no patch browsed and at a project's ends,
// ▶ and ◀ loading the next and the one before, the project's line saying where; a project's patches by slot
// MIDI learn (EditorLearnTest.cpp, v463): a knob's menu, Learn arming it, a controller through processBlock learnt and
// the knob following, Forget, the map's rows
void learnChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// Live values (EditorLiveTest.cpp, v464): the firmware's MIDI edits of the patch moving their controls on the PLAY page
void liveChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// and (v464) a modulator as the knob's ring: a Matrix route on a held note, none with nothing added or no note
void ringChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check);
// The blocks' colours (EditorColourTest.cpp and EditorColourPanelsTest.cpp, v658; the VC-2's v661): each block's held
// by its panel, views and their controls, the six apart; drawn in it with no accent left, on the lower panel, a tile,
// a chip and the Time Trip column, then each mode's panels: the V-Synth's OSC and COSM (a wave is written in `work`),
// the VC-2's OSC on VOCODER
void colourChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);
void vc2ColourChecks(SynthEditor& vc2, VSynthEmuProcessor& p, TestChecks& check);
// The panel's zone (EditorZoneTest.cpp, v684): the page bar's selector and a ZONES page cell hit where they are drawn,
// each switching the panel, the selector greyed while waves encode, the panel's cell ringed, the footer's mark moved
void zoneChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                TestChecks& check);
void patchBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                    TestChecks& check);
// The same box in Rhythm mode (EditorKitBoxTest.cpp, v732), after patchBoxChecks, whose project has no kit
void kitBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                  TestChecks& check);
// PATCH Copy's window (EditorPatchCopyTest.cpp, v736), on the project the patch box's checks browsed
void patchCopyViewChecks(LayoutCheck& l, VSynthEmuProcessor& p, const ProjectPatches& from, TestChecks& check);
// The categories in the box's menu (EditorCategoryTest.cpp, v738), after kitBoxChecks, whose kits it loads one of
void categoryBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                       TestChecks& check);
// The patch box's Compare (EditorCompareTest.cpp, v739), after it, on its project
void compareBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);
// Randomize's window (EditorRandomTest.cpp, v740), after it
void randomViewChecks(LayoutCheck& l, VSynthEmuProcessor& p, TestChecks& check);
// The ZONES page in Rhythm mode (EditorKitPageTest.cpp, v733), with a folder drawn into it, kit-*.png
void kitPageChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work,
                   const juce::String& shots, TestChecks& check);
