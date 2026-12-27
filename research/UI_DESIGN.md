# The editor's design

## The editor, D (the plugin's from v196) {#redesign-d}

The user's decision (2026-11-13): a new UI and workflow with Arturia Pigments and Xfer Serum as ideas, a fresh palette, room
for a V-Synth / VC-2 mode switch, on the branch `ui-redesign` cut from master. Of the four mock-ups on the canvas
https://claude.ai/artifact/RQFA4HhEHdfSYsMYUdYQvP, the user chose D ("Yes, build D"), the mix of A (the module rack) and C
(the signal path, a block's own envelopes and LFO beside it). The mock-up's source, `Mix.dc.html` on that canvas, is the
reference: the numbers below are read from it. The ideas come from Pigments and Serum, their look does not. Nothing here
changes a parameter or the sound: every control sets a parameter, as the tabbed editor's did (v144–v195), and
`VSynthEmuEditorTest` holds D to that. From v196 D is the plugin's editor (`SynthEditor`, `UiEditor.h`), and this is the
only description of it; the tabbed editor's files went (UI step 5).

### The window

Drawn at 1200 × 750 and scaled whole, from 0.75 (900 × 563) to 2 (2400 × 1500; v719, the user's "Resize, then skins",
2026-12-22; 0.8 to 1.2 before), the aspect kept. The size is kept for every project and both plugin formats, in the
plugin's settings, as an editor resized is closed; the next opens at it, or at the largest that fits the screen the
mouse is on. The page bar's View button opens a menu of 75, 100, 125, 150, 175 and 200%, the window's own ticked, those
larger than the screen greyed; the window's corner still drags to any size between. Top to bottom, in the drawing's own units:

| Region | y | Height | Holds |
|---|---|---|---|
| Header | 0 | 48 | the wordmark and the build under it; the mode's name, V-SYNTH or VC-2, the build's (v499: the instrument the V-Synth, the effect build the VC-2; from v453 to v498 a switch of the two); the patch box (the patch's name, under it in the warning colour what the patch asks for that isn't here, else its project and where in it; ◀ ▶ and a menu of the project's patches; Browse… to load a patch or a project, v601; Save…, v602: "The patch box"); the tempo played (the Patch Tempo, or with Clock on HOST the host's, v712); the Effects switch; the ROM's state and the ROM… button |
| Page bar | 48 | 34 | SYNTH, MODULATION, FX, PLAY, ZONES; a line saying what a click on a block does; the Keyboard switch at its right end (v201); the View button left of what follows (v719); left of the switch, the V-Synth mode's, the panel's zone (v684, `UiZoneSelector`): ‹ ZONE 03 › (120 wide) in the zone's colour, as the XT shows its zone at its screen's top right and SHIFT + cursor moves it; an arrow asks for the zone before or after (none past zone 1 or zone 16), and while a switch would be refused (a wave encoding) both arrows are off, the zone greyed and the reason their tooltip |
| Signal path | 82 | 52 | OSC 1, OSC 2, MOD, COSM 1, COSM 2, AMP as blocks to click, the selected one filled with the accent; MFX, CHORUS, REVERB with ON or OFF (a click opens its FX page); the Structure box, and left of its label the Structure's flow (v695: the Type's routing as the XT's own screen draws it, OSC 1's line above OSC 2's joined into MOD, a box a block in its colour; the V-Synth's alone) |
| Rack | 134 | 304 | 12 in from each side, 8 between: the Time Trip column (184 wide), OSC 1 and OSC 2 (310 each), and a column of COSM 1 (116 high), COSM 2 (116) and AMP (the rest) |
| Lower panel | 438 | 272 | the list (148 wide): SELECTED, DETAILS, ENVELOPES, LFOs; then the chosen view |
| Footer | 710 | 40 | Keys MONO or POLY and the number of zones (184 wide), the keyboard: 42 white keys from C1 with each zone's range in its colour above them. The keys play (v201): a press sends its note to the synth (the processor's editor queue, taken at each block's start before the host's MIDI), its velocity by where on the key, soft at the top and full at the bottom; a drag across keys lets each go for the next; the held key is lit. The Keyboard switch folds the footer away, the window shorter by its 40 at the scale it is drawn, and the session keeps it (the user's choice, 2026-11-14) |

The SYNTH page is the path, the rack and the lower panel. The other pages take everything under the page bar.

### A Rhythm Kit's page {#kit-page}

v733 (`KitZonesPage`, `KitPage`, `UiKitPage.cpp`; d-61): the ZONES page while the patch box is on RHYTHM, after the XT's
Setup screen [MAN p. 103]. Two cards. SETUP, the rest of the page: the 61 keys C2 to C7 as bars over a keyboard, in their
patch's colour (the zones' first five), one amount at a time by the tabs Level, Pan, MFX, Cho and Rev; Pan's bars from the
middle; a key whose OSCs are both off faint; the key selected on a lighter column with its value over it, its key in the
accent. A press anywhere on a key's column selects it. KEY C#4, below: the five amounts as knobs, a line of the kit, patch
and zone and what each OSC plays, ‹ › to the keys beside (grey at the ends), and Select Note by KBD (d-64), which selects the
key played, on a MIDI keyboard or the footer's, while the page shows.

The key selected is the panel's, so SYNTH, MODULATION, WAVE and the rest edit it. The page bar says ‹ KEY C#4 › in its
patch's colour in place of the zone. The footer has the five octaves' bands and marks the key, its status "Kit R01".

### The patch box {#patch-box}

Its own component from v601 (`PatchBox`, `UiPatchBox.cpp`), the header laying it out where it was, 400 wide (less the
MIC chip's in VC-2 mode). The user's choice (2026-11-24, of a page of its own or both): browsing a project lives here,
nothing under the header moves. Left to right: PATCH; the patch's name, with a mark that a click on it opens the
project's patches as a menu (the project's name over them, the patch ticked; one column, scrolling); under the name what
the patch misses (the warning colour) or, missing nothing, the project's name and where the patch is in it ("Altered
StatesXT.prj, 2 of 50", muted); ◀ and ▶, loading the previous and next patch, grey at the project's ends or with no
project, their tooltip where the patch is; Browse…, which takes a patch or a project's folder (its first patch then);
and (v602, the user's choice: Save and Save As) Save…, a menu of Save over the patch's own file, asking first, and Save
As…, a file to choose with the project's next free slot offered and the patch named after it (`UiPatchSave`); the
file saved becomes the patch browsed; and (v603) Save Project As…, a new project's folder to name, the project
copied with the patch in its slot and its outside waves added, what it wrote said after, with the plain WAVs the XT
must import. The VC-2's has Save and Save As from v802 and Save Project As from v803, and under a line in that menu (v804) Compare
with, a list of the project's patches with the one heard ticked, Copy Controller Settings... and Delete; while it compares the
line under the name says so and the menu's first row goes back to the edit. And (v473, the user's
"need a patch init") INIT, left of Browse…, 44 wide: a menu under the XT's own words, INITIALIZE PATCH, whose one
item, Execute, runs the V-Synth's PATCH Init (rom.2's init, "INIT PATCH"); the patch played changes, the patch
browsed and its project stay, as on the XT. The VC-2 mode has none (v474, the user's "vc-2 mode doesn't need an
init"). The name squeezes to half its width before it is cut, as the lines under it do.
A project is the XT's folder (`NAME.prj`, a VC-2's `NAME.vc2`) and its `Patch` folder's patches by slot
(`PluginProject`); a patch outside a Patch folder is browsed with its own folder's. A mode's patches are a row of one
table (`kPatchKinds`: the V-Synth's `.p00`, the VC-2's `.p02`, each load, name, note, save and init), so the VC-2's projects browse
the same way. The session keeps the patch browsed (`patchFile`, `vc2PatchFile`), so a reopened session browses on.
From v659 (the user's "the plugin should load the factory patches (both v-synth and vc2) when the ROM is initially
loaded", 2026-12-04) the mode's factory bank, the XT's Internal project the plugin writes from the disk image, is listed
with no patch browsed: "Internal.prj, 512 patches" under the name, ◀ grey, ▶ and the menu loading from its 001; and
ROM…'s file chosen with no patch loaded plays its 001, the box then at "Internal.prj, 1 of 512" (the user's "List and
play 001"). A mode's extension and session key are `PluginProject`'s `modePatches`, its load `browsePatch`, from then.
`VSynthEmuEditorTest`'s `patchBoxChecks` (`EditorPatchBoxTest.cpp`) and the `editor-d-box-` plants.
From v732 (the user's d-37) the V-Synth's box has PATCH and RHYTHM, one over the other, where it said PATCH: two
buttons, the mode played lit (`UiRhythmSwitch`; the VC-2's keeps the word). In RHYTHM ◀, ▶ and the menu are the
project's four kits (`UiPatchList`'s table, a row for patches and one for kits): "R01  BreakWild", the first patch's
name, over "Internal.prj, kit 1 of 4"; a kit with none of its patches there is grey in the menu and passed over by the
arrows. RHYTHM is grey, its tooltip saying why, where the project has no kit. From v735 the buttons and the menu
are the kit's: Save… offers "Save over R01" and "Save as R02, in place of R02  Name" (a kit with nothing there has no
"in place of"), asking before it replaces any, and Save Project As…; INIT is headed INITIALIZE RHYTHM KIT; under the
four kits the name's menu has Name…, typed over the box's name (Return keeps it, Escape doesn't), and Delete with the
kits again, the ones that aren't there and the factory project's grey (`UiPatchBoxKit.cpp`). Browse… goes to a new project's first kit, if it has one; and a patch loaded from anywhere is PATCH again.
`kitBoxChecks` (`EditorKitBoxTest.cpp`) and the `editor-rhythm-` and `editor-kit-` plants.

### The SHAPER page {#shaper-page}

From v743, the instrument's page between WAVE and SAMPLING. Along the top SOUND SHAPER: the group's box, the
template's, `<` and `>` through them all, and a line saying what is playing or what is wrong. A template loads as it is
chosen, as a patch does, so SAVE keeps it. Under it at the left (664 wide) SWITCHES, KNOBS and
EFFECTS, at the right VIRTUAL PAD.

The switches and knobs are the ordinary controls of the patch's parameters (`ControlGrid`), under the XT's own short
names; a place with nothing on it says "not assigned". A Wave Number is a box of the factory project's waves. EFFECTS
has a row for each of MFX, Chorus and Reverb: its switch, its Type and its main two or three knobs. On the pad XY1 is
in `accent` and XY2 in `mod`; each rim says its knob and value, a finger on it moves that one alone, and a point past
the pad's limits is hollow at the edge. XY1 and XY2 at the right of the title turn each off.

With no update found the page says what file it needs and shows "Choose V-SynthXT.rom...". In Rhythm mode a template is
refused, and the line says to press PATCH.

### The Multi Step Modulator's menu {#msm-menu}

From v742, a MENU button between the MSM card's track tabs and its MSM switch, for the track shown. It lists Reset
Value; Invert, Reverse and the two Shifts; Preset, sixteen in two columns, each drawn beside its name in `mod`; Copy
Graph, from another track (its own grey) or from a track of a patch of the project the patch box browses, as saved;
and Hand Draw, ticked while on. The presets are grey with no firmware. A patch that can't be read is said in a box,
and changes nothing.

With Hand Draw on, as the card opens, a stroke across the bars sets each one it passes, those a fast stroke jumps
over along its line. Off, a drag moves the one bar it began on. Either way the wheel, a double-click (back to 0) and
the right-click's MIDI learn are the bar's under the mouse. The switch is the four tracks' together, and isn't kept
in the session.

### The arpeggio's recorder {#arp-record}

From v741, a row between the PLAY page's arpeggio pattern and its Value row: REAL REC, STEP REC, STOP, < and >, then a
line of text. The button that records is lit; the other is grey till STOP; STOP is grey when nothing records; < and >
are lit in Step Rec alone, whose cursor the left and right arrow keys move too. The text says what is wanted next, or
that the host's audio isn't running yet. While it records, the pattern is drawn as it is written and the cursor's
column follows the step; the pattern can still be edited. Leaving the page ends the recording and keeps it.

### Randomize {#patch-random}

From v740, "Randomize..." after "Copy..." in the menu under the patch's name, in the V-Synth alone: a call-out of the
copy window's size and look. The nine parts are buttons each lit by itself, the OSCs, MOD and the COSMs over the TVA,
the LFOs, the effects and the arpeggio; under them Amount, 0 to 100 and 25 at first, and Change types, off at first.
Then what came of a press, and Back and Randomize. Randomize is grey with no part chosen or an Amount of 0, the line
saying so; Back with nothing to go back to. A part that is off, or has no factory patch of its Type, is left and named.
What is chosen is kept while the window is closed, not in the session.

### Compare {#patch-compare}

From v739, in the V-Synth's patch box alone, between the arrows and INIT; the box is 62 wider to the left for it.
It is a switch, lit from the press while the saved patch loads and while it is heard, the line under the name saying
which ("Compare: loading the saved patch", "Compare: the saved patch is heard"). The panel goes on showing the edit.
It goes off at the next press, or by itself at an edit, a load or a save. It is grey with no saved patch to hear,
its tip saying so. `Ui::showSwitch` shows it as it is, and the RHYTHM switch.

### Categories {#patch-category}

From v738, in the V-Synth's Patch mode alone. The menu under the patch's name has, after "Copy...", two submenus:
Category, the XT's sixteen with the patch's ticked, a click giving it another (kept by Save); and Browse category, All
and the sixteen, the one browsed by ticked. Browsed by one, the menu and the arrows have its patches alone, and the line
under the name says it and the place among them ("Internal.prj, Pad/Strings, 2 of 41"); a patch of another category
playing, the line has the count alone. It is kept in the session, whatever project is browsed. "Copy..." still offers
every patch. A Rhythm Kit has no category, so neither is there in Rhythm mode.

On the LIBRARY page, the PATCH column's head has a box, "All categories" and the sixteen. It shows that one's patches
alone, by their own numbers: a click, a drop, a double-click and a rename go by the number shown. A change of it clears
what was chosen. A row says its category at its right, muted. A row's menu has Category, ticked where the rows chosen
have the same, and gives it to all of them as one edit.

### PATCH Copy and RHYTHM Copy {#patch-copy}

From v736, "Copy..." heads the menu under the patch's or the kit's name, in the V-Synth alone. It opens a callout,
420 by 206 (`PatchCopyView`, `UiPatchCopy.cpp`): the XT's nine parts as two rows of buttons (ZONE, OSC, COSM, TVA, those
of a zone; MFX, CHORUS, REVERB, ARP, STEP MOD, those of the patch); From, a box of what plays and the browsed project's
patches or kits, then the zone or the key, then which OSC or COSM; To, the same without the first; Execute, and beside
it what was said last. A box the part doesn't use is grey. With what plays as the source, a part there is one of greys
Execute and says to choose another patch. ARP says it brings the Step Modulator's settings, as on the XT. After a copy
it says "Completed!", the pages show the zone or the key copied to, and the window stays for the next one.
`patchCopyViewChecks` (`EditorPatchCopyTest.cpp`) and the `copywin-` plants.

### The blocks and the lower panel

A click on a block on the path, or on a rack panel's name, selects it: the path fills it, its rack panel's border turns the
accent, and the lower panel follows it. The lower panel (built in step 3) is the selected block's name in the accent over
its list (148 wide: SELECTED, DETAILS, ENVELOPES, LFOs, the chosen one filled), a divider, and the chosen view. What each
kind of block has is one table (`UiBlockKinds.cpp`): its envelopes, its LFO, the Matrix destinations that land on it, the
depths its LFO reaches it by, and its DETAILS' faces; each OSC and each COSM is made from its kind's row and its index.
SELECTED is the block's shape, three columns:

- **Envelope** (392 wide): a tab for each envelope the block has (OSC: Pitch, Time, Formant, Amp; COSM: Env A, Env B; AMP:
  TVA; MOD: none), the curve, and a bar for every parameter the envelope has, in rows of six: Attack, Decay, Sustain,
  Release, Depth, Time KF, then Velo, V-Curve and the A-, D- and R-Velo sensitivities. Bars, not knobs, as an envelope
  has up to eleven and a knob's name would not fit in a sixth of 392; a bar is filled from its range's zero, its value on
  it. The curve takes the height the bars leave (about 392 × 146): the attack up to the top, the decay down to the
  sustain's level, a hold to three quarters, the release to the floor, each time across up to a quarter of the width by
  its share of its range. Its three points drag: the attack's sets Attack, the decay's Decay across and Sustain up, the
  release's Release. Of points on one another (Decay 0 and Sustain full put the decay's on the attack's), a press takes
  the later, which can be drawn off; the earlier would carry it along.
- **LFO** (214 wide): the block's own LFO (OSC n: LFO n; COSM n: LFO 2+n; AMP: LFO 5), its name and Key Sync, its shape (the
  height left, about 214 × 90) drawn from its waveform, rate (one to four cycles), delay, fade (in for ON <<, out for ON >>;
  the fades after a release aren't drawn) and offset, the Wave, Fade Mode and Offset boxes, and the Rate, Delay and Fade
  knobs. The shape of RND, S&H and CHAOS is drawn through fixed levels: a drawing, not the LFO's values.
- **What reaches the block** (the rest): a row for each depth its LFO reaches it by (an accent dot: an OSC's pitch, time or
  PW, formant or Fat and level; AMP's level and pan) and for each Matrix route whose destination lands on it (a `mod` dot:
  its source → its destination), each amount a bar to drag in place. The Matrix's rows are made again when a source or a
  destination moves. A COSM's depths are its type's own, on its panel and in DETAILS. A line says when no route lands on
  the block, or how many more there are than the rows hold, and that the MODULATION page makes them. Dropping a source
  here to make a route comes later (below).

MOD has none of the three, so its SELECTED is its DETAILS. DETAILS holds the selected block's settings that are neither on
its rack panel nor in SELECTED, from a table of faces by its Type (`UiDetailTables.cpp`), each control as its parameter
is (a choice a box, a switch a switch, any other a knob), laid across in rows: for an OSC on ANALOG, Fat and its KF, LFO
and Env, Detune, the sub oscillator, Pitch KF; on PCM, Key, Time Offset, the Time and Formant KFs, Start, Loop and its
mode and points, Original Tempo and Robot (Beat Keep went under the pad in v202); on both, Random pitch, Level KF, Wave gain and the velocity curve. For a
COSM, what its type's five knobs and box on its panel leave (the Compressor, the Limiter and the Speaker Simulator have
nothing more, which a line says); for MOD its switch, type, level and times; for AMP the TVA's KFs and its output. The
patch TVA's velocity is on its envelope's tab. ENVELOPES shows every envelope at once (13 tiles, seven a row) and LFOs
every LFO (5), each its name over its curve or shape; a click on one opens its block in SELECTED, at that envelope.

### The rack

- **Time Trip column** (v202, the user's choice; CONTROLLERS.md, "Time Trip Pad"): the XT's pad (`UiTripPad`, 164 × 160),
  which sends the XT's pad controllers into the synth through the editor's queue as the XT's own pad and the iOS app
  do: Time Trip Assign X then Y (CC82 and CC83 by default), 1…127 across and up. A press is a finger on the pad, which
  freezes the wave; a drag round its circle scrubs it, clockwise forward, at the same pitch (`XtTripPad` counts the
  angle, 48 steps a turn); a release sends 0 and 0, lifting the finger, unless Pad Hold keeps it where it is. The
  finger, a line to it from the centre and its values are drawn; with none, a hint; with an assign OFF, why the pad
  does nothing. Under it Pad Hold (the editor's, kept in the session; the XT keeps it in the patch, which the plugin
  doesn't read), then the Time Trip switch and Beat Keep of the OSC it follows (1 or 2), a row each. The pad was at
  first a slider on the Time Trip circle parameter drawn as a pad; that parameter is a host's to automate now.
- **An OSC panel** (one panel, made for each OSC): On, its name, Type (PCM or ANALOG), the encoding (SOLO, BACKING, ENSEMBLE,
  LITE) or the analog waveform, the wave's name, Load…; a display (286 × 72) of what it plays (v200): on PCM the loaded
  wave, each of 512 columns its lowest and highest sample (the processor's view, made once as the wave goes to its
  encode, `PluginWaveView.cpp`), the loop's span shaded in `mod` when Loop is on; on ANALOG three cycles of the plugin's
  own analog oscillator (`XtAnalogOsc` at A1, its start settled) at the panel's settings, made again when any of them
  moves, so each waveform, its Pulse Width, Impact, Super-Saw's spread and the rest show as they play (on OSC 2 X-MOD
  has no depth and draws as SAW, as it plays) (`UiWaveDisplay`); four big knobs (44): Pitch, Time, Formant, Level for PCM, Pitch, Pulse Width, Impact,
  Level for ANALOG; six small (30): Coarse, Fine, Depth, Energy, Velocity Sens, Pitch KF for PCM, Coarse, Fine, PW KF, PW
  LFO, PW Env, Velocity Sens for ANALOG; a line of Vari, Playback Mode and Tempo Sync.
- **A COSM panel** (one panel, made for each COSM): On, its name, Type, its filter type where it has one; a display (96 × 62)
  of the response or the curve; up to five knobs (30), the type's first ones, the rest in DETAILS. v692 (the user: the Q
  "seems to do the opposite"): a response is a picture by the knobs its face's row names, its corner (Cutoff, Freq, LPF)
  and its peak, a resonance (Reso, Q) that raises a peak at the corner from none at 0 to twice the pass band at its top;
  a face with no resonance knob (Comb, 1st Side Band, Resonator, Lo-Fi) draws no peak.
- **AMP:** Level, Pan, Chorus and Reverb sends (24, the name and value beside each knob).

An OSC's and a COSM's panel show their Type's face (`FacedPanel`): its knobs, and the OSC's PCM line, as the panel is
made and then as the Type moves, on the editor's timer. Until v196 the face was chosen while the panel's base was made,
before its knobs were, so a freshly opened editor showed none of them until a Type moved; `VSynthEmuEditorTest`'s first
check is a fresh editor's panels.

### The pages

Built in step 4. Each page but SYNTH takes the drawing under the page bar (1200 × 628) and is made by its row of one table
(`UiPages.cpp`, in the page bar's order); a hidden page draws nothing. Its cards are rack panels' frames with the name at
the top left and what the card holds besides on its title line (`Card`). Most hold a grid of controls made from a table
of parameter IDs, each control as its parameter is: a choice a box under its name, a switch a switch, any other a knob,
a knob a cell (64) and a box or a switch two, a row as high as its tallest (`ControlGrid`, which DETAILS uses too).

- **MODULATION:** the Multi Step Modulator's card down the left (640 wide): its switch, Key Sync and a tab for each track,
  then the chosen track, made for each track by index (`msmTrackFwId`): its eight settings as a grid, and its 16 steps as
  upright bars to drag, in `mod`, filled from 0, the steps past its End Point faint. v691 (the user's UI list: "add MIDI
  CC as destination so it can be mapped to any parameter with midi learn"): after the eight settings a ninth, MIDI CC
  (OFF, CC 1…127, the plugin's own parameter, not the patch's); while a controller takes the track its Destination box
  is faint, as the steps past the End Point are, its tooltip "MIDI CC n takes this track from it". Down the right, the
  Matrix's card:
  its eight Controls as rows under the columns' names (Source; Destination 1 and Sens 1; Destination 2 and Sens 2), a row
  made for each Control by index; and the controller assigns' card, the twelve boxes by the processor's names.
- **PLAY:** the arpeggio's card and its pattern's down the left; portamento, keys (Voices, Legato, Octave), tune (Coarse,
  Fine, Bend Up and Down) and tempo (Clock, Tempo) down the right, each a grid from a table. The pattern is a patch's
  data, no parameter: its 16 lines down, each its State (NOTE, CTRL in `mod`) and Note/CC at the left, its 32 steps
  across in beats of four, each cell as the XT's screen marks it (a note in the accent by its velocity, a tie a thin bar
  carrying the line on, a controller a ring in `mod`), the steps past the End Point faint; a line says so when no step
  plays. From v468 it is edited by the XT's Pattern Edit (`UiArpPatternEdit`; HARDWARE_FIRMWARE.md, "The arpeggio's
  Pattern Edit"): a click on a cell is the cursor (ringed in `text`), a drag up or down on it or the wheel its value; a
  click on a State turns it, a drag or the wheel moves a Note/CC; under the pattern Value and the six buttons (0, 32,
  64, 96, 127, Tie or Clr by the cursor's line), then LINE CLEAR, ALL CLEAR and INIT (the initialized patch's pattern,
  the user's d-6), each into the session. The VC-2's is drawn only.
- **ZONES:** the keys' card: the 128 keys with each zone's range in its colour (the footer's), as a note picks its zone,
  its number on it, the C keys named every other octave (`UiZoneStrip`); and the
  zones' card, a cell for each of the sixteen made by index: its colour and name, its Range Upper as a bar in its colour,
  its keys, and what it plays (the panel for the panel's zone, the patch's as the processor says, or no patch, silent).
  A press on a cell, off its bar, switches the panel to its zone (v684), and the panel's cell is ringed in its colour.
  A double-click on a Range Upper bar opens a field over it with its key number to type (v686, `UiTypedValue`): Return
  sets it, Escape or a click away leaves it; a number past 0…127 or text is refused, never clamped, the field kept
  with its text in the warning colour. Bar's typing is asked for per bar (`Bar::allowTyping`), for a bar whose text is
  its number; only these have it.
  The footer outlines the panel's zone's band over its keys.
  In Rhythm mode the page is the kit's ({#kit-page}).
- **FX:** the Effects panel (`FxPanel`), in D's palette (`Look::cards`, which `FxPanel`, its `Ui::Page` of cards and its
  `Ui::Segmented` page buttons are given), so its cards, boxes, buttons, switches and sliders are drawn in D's look. A
  click on MFX, CHORUS or REVERB on the path opens the FX page at that effect's own page.
- **WAVE** (v479 on; research/NEXT_ISSUES.md items 5 and 6, the user's choice of 2026-11-27: a page of its own, as the
  XT's SAMPLE mode is apart from its patch): the sixth page, after ZONES. Across the top the wave's card: OSC 1 and OSC 2
  (`Ui::Segmented`), its name, encode type, channels and length (time and samples), and what isn't the file's own (an
  edit the session keeps, d-8). Under it the wave large, the page's width by about 300, in XT samples (44.1 kHz, as
  every position the firmware takes): each column its lowest and highest sample, a time ruler under it in Start
  Offset's text (d-7). On it, each to drag (a press takes the nearest in reach): the Start Offset, a line in the accent
  the wave's height with a flag (the OSC's parameter, d-8a); the forward loop's span in `mod` with Loop On, its Start and
  End handles above the wave (the OSC's Loop Start and End, set to the sample); the backward loop's span, fainter, its
  handles below (the wave's own, kept in the session); and later the Edit region and the events. The mouse wheel zooms
  about the pointer, to a sample a column at most; a drag on the wave away from the handles scrolls it. Under the wave
  the chosen OSC's points' card from its IDs (`Pages::gridCard`): Start Offset (its time), Loop, Loop Mode, Loop Start,
  Loop End and Playback Mode. The rack's OSC display draws the Start Offset line too, while that parameter's gesture
  runs (its DETAILS knob held, or a drag here). Built in v479 (`UiWavePage`, `UiWaveEdit`). v480: the Edit region's two
  ends in the ruler, its span pale over the wave, Truncate and Revert on the wave card's title line (d-8a); the line of
  what the wave is says what the session keeps besides the file. v481, the events (d-9), as the XT's Encode screen has
  them: each a ▼ at the wave's top in `text`, Current a thin `label` line the wave's height (a click on the wave puts it
  there); Delete, Add, Next Event and Prev Event on the title line beside Revert and Truncate, Add and Delete at
  Current, Next and Prev moving it; the points' card gains Encode (the type) and Depth, the events' own. A refusal is
  said on the status line in the XT's words ("Event Interval Too Narrow!"). v484 (the user's word, 2026-11-28: the
  handles' colours weren't plain, nor that the wheel zooms): at the right of the wave's line -, + and Fit (- and + by
  two about the window's middle, through the wheel's own zoom) and the window shown, as the ruler counts it ("0.00 ms
  to 2.000 s of 2.000 s"); under the wave a key, each mark as the view draws it, in its colour, then its name: Loop
  Start, End (`mod`), Backward loop (`mod`, faint), Edit region: Truncate keeps it (`text`), Start Offset (`accent`),
  Event (`text`, ▼), Current (`label`). The colours come from one table the view and the key both read
  (`WaveEditView::colourOf`); the line is 22 high for its buttons, the key 16, both out of the wave's 340. v485 (the
  user's word, 2026-11-28: a cursor following the time while a key is held, to hear the edits): the playhead, a line
  the wave's height in `ready` (green, nothing else on the wave is), where the newest sounding note plays in the shown
  OSC's wave, as its player has it after each block; none when that OSC is off or plays no wave, or no note sounds.
  One note's, the newest, as the knobs' rings follow it. The key names it Playing. The editor's timer reads it and
  draws a few columns about its old and new places again, not the wave. v489 (d-8's file): Save Wave... at the title
  line's right, 100 wide: a save dialog beside the loaded file (its name with " edit"), and the wave written there as
  the XT writes one, with the session's Truncate and loops, the status line saying what came of it ("OSC 1: Saved …",
  or why not). v491: what it writes is what the synth plays, the encode the session made (its type, depth and event
  edits) made again by the XT's own Encode on the stored wave where the file's own isn't it.
  v492: a wave cut is saved encoded again as it plays, its own encode not kept; a wave played as its own says
  "Encoded as X (its own)", short enough for the header's status line with ENSEMBLE, the longest.
  v688 (the user's UI list for the next release, 2026-12-08: "start point - needs coarse/fine control, currently too
  coarse for sample editing"): the points' card's Start Offset is two knobs at its front, Start and Fine
  (`StartKnobs`, two cells of the grid), both on the one parameter. Start's whole turn is the shown wave (its frames;
  its events where Playback Mode is STEP or EVENT, which count Start Offset in events), in Start Offset's time; Fine
  moves a frame (an event) a pixel of drag, its text the count ("12345 smp", "event 3"). A double-click on either opens
  a field across the knob to type in: Start in Start Offset's own law (a time, ms if bare, or "smp"), Fine a count;
  past the wave, refused in the warning colour. A value past the wave (a patch's, a host's) is shown as it is.
  v689 (the user's word, 2026-12-08: the handles "disappear when zoomed into the wave"): the wheel on a handle (within
  its reach, in its row) zooms about the handle, so it stays where it is; elsewhere about the pointer, as before. A
  point the window leaves (Start Offset, the loops' and the Edit region's ends) is marked at the wave's edge on its
  side, an arrow 7 by 11 pointing out, in its handle's row and its mark's colour; a press on it moves the window, as
  wide as it is, to put the point in its middle (the nearest the window, where two share an arrow).
  v690 (the user's UI list: "return to zero or event forward/back when editing events in step or event mode"): NEXT
  NOTE in the points' card after Playback Mode (`NextEvent`, three cells, a knob's height): four buttons, |< (the first
  step), < and > (the step before and after, wrapping), Current (the step Current is in), over its name "Next note" and
  a line. In STEP the line says which step the next note plays ("Plays step 4 of 12"), each button asking the synth for
  that count. In EVENT the buttons are grey and the line names the key that plays Current's step ("Current's step on
  E4": C4 the first, a step a key up). In RETRIGGER and LEGATO grey with "STEP and EVENT play its steps"; on a wave with
  no steps (LITE) "No steps: plays as RETRIGGER". Not the XT's: it has no such control.
  v696 (the user's "Yes, add PREVIEW"): Preview on the wave card's title line, left of Prev Event, 76 wide as they
  are: the XT's SAMPLE Encode screen's <PREVIEW>, the wave played from Current to the event after it (Next Event's
  rule), lit while it plays, a second press a stop; greyed with the event buttons (on LITE, the line saying why). While
  it plays the Playing line is at its place, as the XT draws its one line there; Current stays where Delete and Add act.
  HARDWARE_FIRMWARE.md {#wave-preview}.
  v727 {#sample-edit-row}: the XT's SAMPLE edits on a row of their own between the wave's line and the wave, 24 high out
  of the wave's (now 280): Cut, Normalize, Reverse, Trim, LR-Mix, Clear, Zero Insert, each 80 wide, the most wanted
  first; beside Normalize its percent, beside Trim and Zero Insert their samples, each a bar 84 wide dragged, or typed on
  a double-click; Undo at the right end, grey with nothing to go back to. With no samples folder chosen the first press
  asks for one, as SAMPLING's OK does, then makes the edit. While one is made the row, Truncate, Revert, Add, Delete and
  Save Wave are grey; the zoom, the event steps and Preview aren't. HARDWARE_FIRMWARE.md {#sample-edit-page}.
  v728: the row is Cut, Copy, Paste, Insert, Clear, then Normalize, Reverse, Trim, LR-Mix, Zero Insert and Region, each as
  wide as its name needs (42 to 82), the numbers 72; Paste and Insert grey while the clipboard is empty; beside Region where
  it goes, a pair 104 wide: File, or the other OSC by its name. {#sample-edit-clipboard} there.
  v729: the aids' row under it, 24 high, out of the wave's (now 248): the name of the point they move, whose handle has a ring in
  `accent`; Adjust and Zero Cross, a button each way; Length Lock, lit while on; then Sign (beats and unit), Meas and Beat, a
  bar each, Set with the tempo they make on it, and the OSC's Original Tempo. {#sample-edit-aids} there.
  v730: the last card has a second row: Original Key (the OSC's), Fine Tune (the wave's, a knob in cents) and Backward Loop
  Mode (One Shot, One Way, Alternate), the wave 8 less high for it. {#wave-info} there.
- **SAMPLING** {#sampling-page} (v721 on; research/VSYNTH_FEATURES_PLAN.md step 1, decisions d-32 … d-36, d-43 … d-48): the
  XT's SAMPLING screen, after WAVE, the instrument's alone. Four cards. TAKE (RESAMPLE until v722): on its title line the buttons, from the
  right OK, Cancel, Preview, Stop, Start, Arm, each grey unless the take can do it; under it the line that says what it
  is doing or waits for, in `label` (`warning` where it can't record), the time recorded of the time there is
  ("0:07.4 of 5:00"), and the sound's two levels as bars in `accent` over `field`, `warning` at full scale, their peaks
  in dB beside them. Arm makes the take's memory and routes MAIN to it, Start records, Stop ends it, Preview plays the
  take and again stops it, OK keeps it, Cancel lets it go; Arm once a take is made is the XT's RETRY and says "Retry".
  With Trigger Mode on LEVEL a line in `text` over both bars marks its level (v722). TEMPLATE (SETTINGS until v725), its title line the
  eight templates by name, one chosen, whose settings the cards below show and change; Name… opens an editor over the
  chosen name (eight characters; a template with none shows its number), Load… and Save… read and write a V-Synth
  project's eight, Factory puts the XT's back; a question first wherever eight would be replaced, and what came of it on
  TAKE's line, a refusal in `warning`. Under it, a row each: Input Source
  (RESAMPL, INPUT; v722), Sampling Type (STEREO, MIX, L, R), Trigger Mode (MANUAL, MIDI, LEVEL, NOTE; v722), the OSC the
  kept wave loads on and on the same row the folder it is kept in with Folder…; at the right the knobs Pre Gain (−12 … +36 dB, a
  double-click 0 dB), Trigger Level (in dB, LEVEL's alone) and Pre Trigger (0 … 1000 ms). With a trigger Start waits
  and the line says for what; Start again records. PRE-EFFECT (v724): PreEffect Type (OFF, COMP+NS, LMT+NS, NS), Limiter Ratio (1.5:1 … 100:1, LMT+NS's
  alone), and at the right the type's own knobs, the others' not shown: Sustain, Attack, Tone, Level, or Threshold,
  Release, Tone, Level, then NS Thresh and NS Release. METRONOME (v723): Metro Type (OFF, REC, ALWAYS), Count In (OFF, 1 MEASURE, 2 MEASURES; MANUAL's alone),
  and the knobs Beat ("3/4"), Beat Unit (/2 … /32; a switch until v724) and Level; all but Metro Type rest while it is OFF, and
  the line says "Counting in". The settings rest from Start until the take is stopped. The first OK with
  no folder chosen opens the picker, on the plugin's own folder. None of it is a parameter: the templates and the
  folder are kept in settings.xml for every project.
- **LIBRARY** {#library-page} (v611 on; research/LIBRARIAN_PLAN.md step 5, its outline `{#lib-page}`, decisions d-16,
  d-19, d-21 … d-23 and d-25): the last page, after WAVE and (v721) SAMPLING, the instrument's alone (d-26: none in the VC-2's). The
  V-Synth Librarian's project windows (its manual, 3-1), in D's palette: the page split into two equal panes (d-21,
  `kLibraryPanes`), each made by one class from its index and each the same. A pane is a card: on its title line
  the project's name, "read only" for the factory project (d-25), and at its right the project's waves' size, as the
  Librarian shows it at its window's top right; under it the tool line (v613, below), whose Open… opens a project's
  folder, a `NAME.prj` (on the title line until v613); under that the patch column
  (001 … 512) and the wave column (001 … 999) side by side, each with its name and how many numbers hold a file over
  it ("PATCH 263 of 512"). Every number is a row, in order, its three digits then its name: a patch's its own (the
  store's, as the XT lists it), a wave's its record's (the name the XT's loader gives it, a link's its preset wave's).
  An empty number is drawn in `dim` with no name, as the Librarian greys one. The marks are the Librarian's, drawn our
  way: a wave some patch plays has a small ▶ in `accent` before its number (the Librarian's arrow), a wave no patch
  plays none; a link to a preset wave a `*` before its name. Each column scrolls by itself (d-19, the page's second
  exception to "pages don't scroll", after the FX page's list); nothing else on the page moves. Only the rows in sight
  are drawn.
  Selecting (v611): a click selects a row, Shift a run to it, Cmd one more or one less, in one column of one pane at a
  time; a selected row is filled in `divider` with a bar in `accent` at its left. Its partners are lit in the other
  column, filled in `raised`, as the Librarian greys them: a patch's the waves it plays (every zone, each PCM OSC's Wave
  Number: the model's references), a wave's the patches that play it; for several rows, every partner of any. A
  double-click on a patch plays it (d-23): it loads as Browse… loads it and the patch box then browses that project, so
  ◀ and ▶ walk it. A pane opens its project off the message thread (512 patches' references read by the firmware take
  about 1.4 s) and says "Reading…" meanwhile; a project the XT's load refuses, or a folder that isn't one, is said on
  its title line in `warning` with why, and nothing is listed. With no ROM a pane says so, as the patches' references
  need the firmware. The editor opens with the first pane on the project of the patch browsed (the factory project
  when none), the second empty; the session keeps each pane's folder, so the page opens as it was left.
  Editing (v612; d-22): a column's selection is dragged by its rows. Within a pane a drag moves and Option copies;
  between panes a drag copies and Option moves, a patch bringing the waves it plays into the other project, as the
  model's bring does. A drag over a column draws where it would drop: a row's outline in `accent` over it, a line in
  `accent` at a row's top when it goes before it (5 px from a row's top or bottom); a drop over rows that hold files
  asks first ("Replace the file at 004?", the files the selection itself leaves not asked about), a drop between rows
  inserts, the files from there up to the first empty number moving up one. Several rows land at the next numbers in
  order, and a drop that would put one over a file still to put is refused. A column takes only its own kind's drag.
  Delete (or Backspace) takes the selection away; Return, or Rename in a row's menu (a right-click: Rename, Delete),
  renames a row in a field over its name; Exchange in the menu (v730) swaps two
  numbers' files, lit with exactly two chosen and a file at one of them, the patches following their waves (d-58); Cmd-A selects every number of the column (the list's own). Undo (on the
  title line after Open… until v613, the tool line's last from it) and Cmd-Z take back the pane's last edit, a whole
  drop or Delete one edit; it is lit while
  there is one. A refused edit (a name the XT's files can't hold, a drop that can't land) is said on the title line in
  `warning`, nothing changed. The edits are the project's model's, not yet the folder's (v613 saves them), so a
  double-click on a patch that was edited, or whose waves were, says "patch 009 edited: plays once saved" and plays
  nothing.
  The project's actions (v613): seven buttons don't fit beside the name in a pane, so they have a line of their own
  under the title line, one table (`LibraryTool`): New, Open…, Save, Save As…, Clean…, Import Wave…, Undo (Open… and
  Undo moved down to it). Each is lit by its rule: Save while the project has edits its folder doesn't and is in a
  folder of its own (not the factory project, d-25, nor a new one, whose Save is Save As…); Save As…, Clean… and Import
  Wave… while a project is open; Undo while there is an edit; none while a project is read. The title line says
  "(edited)" after the name while the model holds an edit its folder doesn't ("(read only, edited)" on the factory
  project), and loses it on a Save, or on Undo back to the folder's state. New and Open… ask first where they would drop
  edits ("Drop the unsaved edits to NAME.prj?", Drop or Cancel); New makes "New project", of no files. Save writes the
  project over its folder, the folder as it was kept beside it as `NAME.prj.before` (d-28's proposal, which the model's
  Save already kept); Save As… asks for a name and writes a new `NAME.prj` there (refused, said, where one is), the pane
  then on it. Clean… asks the XT's two options ("Keep unused user waves", "Keep patch numbering", both off as the XT
  starts) and cleans the model as the XT does, one edit. Import Wave… takes `.wav`, `.aif`, `.aiff` and `.vpw` files,
  several at once, each at the next empty wave number from the wave column's selection (from 001 with none), one edit; a
  file the XT's loader refuses is said by name and none are taken. After a Save the patch played follows its file: moved,
  the patch box browses it at its new number; deleted, the box keeps its file, gone, and lists the project with no
  position; the box lists the project again either way. The other pane, on the same folder, reads it again, or, with
  edits of its own, says the folder was saved from the other pane. The projects are the processor's, so a pane's edits
  outlive the editor's window; the session keeps their folders, not their edits [gap: unsaved edits go with the
  plugin's instance, as no host asks a plugin before it closes]. A double-click on a wave does nothing [deferred: a
  preview].

The footer's keyboard and its zones' ranges are step 1's.

### The look

| Token | Colour | Used for |
|---|---|---|
| `ground` | `141518` | window, page bar |
| `header` | `0F1012` | header, footer |
| `panel` | `1C1E22` | rack panels, path blocks, boxes in the header |
| `raised` | `24272D` | buttons and boxes on a panel |
| `lower` | `1A1C20` | the lower panel |
| `field` | `0F1012` | displays: the wave, curves, the pad, routes |
| `edge` | `2C2F36` | a panel's border |
| `divider` | `2A2D33` | lines between regions; the selected list entry |
| `track` | `33363D` | a knob's track, an outlined button |
| `text` | `ECEDEF` | values, names on panels |
| `label` | `A3A8B2` | a control's name |
| `muted` | `8E949F` | hints, secondary text (5.2:1 on `panel`) |
| `dim` | `6B717C` | arrows and marks only, never text (3.3:1) |
| `accent` | `F5A524` | value arcs, the selected block, what is on, where no block's own colour is (v658: below) |
| `mod` | `46C2E0` | modulation: rings on knobs, LFO curves, Matrix routes, the Time Trip |
| `ready` | `5FD28B` | the ROM's state when it is loaded |

Zones take the accent, `mod` and `B9A3FF`, then lighter and darker steps of them for zones 4–16.

**Each block's own colour** (v658; the user's palette A, always on, 2026-12-04, chosen from the mock-up's three palettes
and two ways on the canvas https://claude.ai/artifact/WNgzWcd7GgxmzWvByywkab): each block on a mode's path draws in
its own colour where D drew the accent, so whatever belongs to OSC 1 is in one colour, OSC 2's in another.

| Block | Colour | |
|---|---|---|
| OSC 1 | `F5A524` | amber, the accent |
| OSC 2 | `FF6B8A` | rose |
| MOD | `B9A3FF` | lavender (zone 3's too) |
| COSM 1 | `5B8CFF` | blue |
| COSM 2 | `A8D34B` | lime |
| AMP | `C9CCD2` | silver |

Each is 3:1 or more on `panel`; none is `mod`, `ready` or `warning`. One table by the path's order
(`UiBlockColours.cpp`, `Blocks::colourOf`), given to the component that holds a block's controls as its colour
`Look::blockColourId` (`Blocks::tint`): each rack panel, each block's views in the lower panel (SELECTED's envelope, LFO
and routes, DETAILS), its envelopes' tiles on ENVELOPES, and on the Time Trip column each OSC's follow button, Trip and
Beat Keep. What draws reads it from the nearest holder (`Look::blockColour`), the accent where there is none: a knob's
arc, a switch on and its power dot, a button on, a bar given no colour of its own, a panel's border when selected and
its name, the envelope's curve, its chosen tab and its points, the LFO depth's dots, a COSM's curve and an OSC's wave
and cycles. On the path a block's chip is filled with its colour when selected, else has a stripe of it at its left;
the lower panel's name and its top line take the selected block's. Modulation stays `mod` (rings, LFO shapes, Matrix
routes and their bars, loops); the header, page bar, effects, the other pages and the WAVE page keep the accent. The
VC-2's blocks take the same colours (v661, the user's "Yes, do v659", 2026-12-04: a block's colour is its kind's and
index's in either mode): its rack, lower panel, tiles, chips and Time Trip column as the V-Synth's, the rack's tinted
in one place for both (`Rack::add`), and its VOCODER OSC's saw band in the OSC's colour, the noise band still `mod`.
`VSynthEmuEditorTest`'s `colourChecks` and `vc2ColourChecks` (`EditorColourTest.cpp`, `EditorColourPanelsTest.cpp`).

Type: a sans for names (Inter in the mock-up), a monospaced face for values (JetBrains Mono). Until they are built in,
the system's sans and its monospaced face stand in. Sizes: the wordmark 15 bold, spaced 0.12; page names 12 bold, spaced
0.1; a panel's name 12 bold, spaced 0.1; a knob's name 10 or 11 semibold in `label`; its value 10 or 11 in the monospaced
face; a path block's name 11 bold over its setting 10.

A knob sweeps 270°, from 135° (lower left) to 405° (lower right). Its track is the whole sweep in `track`, 3 to 4 wide with
round ends; its value arc is `accent` from the bottom of the sweep, or from the top for a bipolar knob; a modulated knob
has a `mod` ring 3.2 outside the track over the modulation's reach; a big knob has a cap (`2A2D33`); a pointer in `text`
runs from the centre to 6 inside the track. Its name is under it, its value under that.

The ring (v464; research/NEXT_ISSUES.md item 2, d-5) is live: from the knob's stored value to that plus what the
newest note's Matrix routes and Multi Step Modulator add to it, on the editor's timer, so a controller moving a Matrix
source sweeps it while the knob stays on what's stored. Only the knobs whose converter adds those straight in their own
units are rung (`ModRings`' table: each OSC's Level, LFO Rate and depths, PW and Fat LFO; each COSM's LFO Rate; the
TVA's Level, Pan, their LFO depths, LFO Rate and sends; Portamento Time). No note sounding, or nothing added, no ring.
HARDWARE_FIRMWARE.md, "A modulator as the knob's ring".

### The skins {#skins}

v720 (the user's "Resize, then skins", 2026-12-22). A skin is a whole palette, one row of `UiSkin.cpp`'s table: the tokens above, the blocks' six
colours, what is written on a lit part (`onLit`, `onChosen`), the keyboard's keys and the zones' steps. Three: Dark, the
palette above and the one worn until another is chosen; Light; High contrast. The View menu's Skin section chooses one
for every open editor and every project (`skin` in the plugin's settings); nothing of it is in a session or a patch.

- A colour is always a token (`Look::panel` …), never a number: a token is read from the skin worn as it is used. A
  control given its colour as it is made is made again: choosing a skin rebuilds the drawing, keeping the page, the
  block, the lower panel's view, the keyboard's fold and the size. A page's own place (the FX page's effect, the
  LIBRARY's selections, the MODULATION page's track) goes back to its first.
- On a lit part write in `onLit`, never in `ground`: on Light they differ in kind.
- A new skin is one row. It must hold text at 4.5:1 on every surface, `text` on `divider` too; the colours that mean
  something, the blocks and `dim` at 3:1 on a panel; `onLit` at 4.5:1 on the accent, `mod` and every block; each zone's
  colour at 3:1 on `ground` and under `onLit`. `VSynthEmuEditorTest`'s `skinChecks` (`EditorSkinTest.cpp`) says which
  doesn't; with a folder it draws every page in every skin.

Not made: skins of the user's own from a file, artwork, and layouts that reflow.

### MIDI learn {#midi-learn}

v463 (research/NEXT_ISSUES.md item 1; the user's d-3 and d-4, 2026-11-27). Every control made from a parameter's ID can
learn a MIDI controller, from the shared makers, not one by one: the knob's dial and a bar are `LearnSlider`s, and the
knob, the bars, `Controls::box` and `Controls::toggle`, the path's Structure, the header's Effects and the FX page's
controls mark theirs (`MidiLearn::attach`). A right-click on any of them (or a control-click) opens its menu, in D's
look as every popup is:

- **Learn MIDI CC**: the next controller the plugin is sent is the parameter's. While it waits the item reads **Cancel
  learning**, and the page bar's line, on every page, reads "MIDI learn: move a controller for <name>" in the accent.
- **Forget CC n**, when the parameter has one.
- **MIDI map...**: the map (`MidiMapView`) in a call-out at the control, 340 wide: MIDI MAP, then a row for each
  controller learnt by number (its CC in the accent's mono, its parameter's name, Forget), past twelve rows a scrolling
  list; under them the learning line or how to learn, and Forget all.

A right-click doesn't move the control: a slider takes no drag from it and a switch doesn't toggle. A learnt
controller moves its parameter over its whole range (0…127 across), the control and the host following as for any
MIDI edit (`PluginMidiEdits`), and it no longer reaches the firmware (d-3). One controller a parameter: learning a
second lets the first go. The map is the session's (d-4), by parameter ID. `VSynthEmuEditorTest` holds every control
it moves to its own parameter's learning, and a right-click to moving nothing.

Every control follows its parameter as it moves, whoever moves it: a host's automation, a learnt controller, or the
XT's own MIDI edits of the patch (CC 5, 65, 126, 127, RPN 0…2; HARDWARE_FIRMWARE.md, "rom.2's MIDI paths"), through
its attachment (research/NEXT_ISSUES.md item 2, d-5: what's stored moves the control). `VSynthEmuEditorTest` holds every
control to it on every page and block (v463).

### Where the tabbed editor's controls went

| The tabbed editor (v144–v195) | In D |
|---|---|
| Header, source bar | the header (Load Patch is the patch box's Browse…, the patch's name and what it misses are the patch box's); Load WAV is each OSC panel's Load…; OSC 1/2 goes, both OSCs show; On and Type are the OSC panel's |
| Perform column | each OSC panel's big knobs and its line; Robot in a PCM OSC's DETAILS (under the pad until v202) |
| Oscillator tab | the OSC panels and their DETAILS |
| Envelopes, LFOs tabs | SELECTED for each block, and ENVELOPES and LFOs |
| COSM tab | the COSM panels and their DETAILS; LFO 3 and 4 in SELECTED; MOD is a block of its own; Structure is on the path |
| Amp & Pan tab | AMP and its DETAILS |
| Play tab | the PLAY page |
| MSM, Matrix tabs | the MODULATION page; a block's Matrix routes in SELECTED too |
| Zones tab | the ZONES page; the zones' ranges on the footer's keyboard |
| Effects tab | the FX page; ON or OFF of each block on the path |

### The steps

D was new code in files of its own (`Ui*`), beside the tabbed editor, which stayed as it stood until D took its place: the
plugin kept it until the last step, and a test program of its own drew and checked D as it grew. Each step is a commit
`UI step n: …` on `ui-redesign`, with D's snapshots and its layout check.

The first plan split `PluginEditor.cpp` (1,483 lines) by job and changed it a step at a time. Moved as it stood, its parts
were refused by the kit's guards (2026-11-13: loops repeated with other names, the constructor's parts past 50 statements),
so splitting it meant rewriting code D replaces whole: the commit and its revert are on the branch.

0. This design and the plan.
1. D's look and frame: the palette, type and LookAndFeel (knobs, switches, boxes, buttons), a knob made from a parameter's
   ID, the scaled window, the header, the page bar, the signal path and its selection, the footer; `VSynthEmuEditorTest`
   draws and checks it.
2. The rack: the Time Trip column, the OSC panels, the COSM panels, AMP, from tables of which parameter goes where.
3. The lower panel: SELECTED (the envelope editor, the LFO, what reaches the block), DETAILS, ENVELOPES, LFOs. Done
   2026-11-13: `VSynthEmuEditorTest` holds each block's views to its kind's tables, each instance's controls to its own
   parameters, a curve's points to theirs, a route to its block, and the list's and overviews' presses.
4. The MODULATION, PLAY, ZONES and FX pages; the footer's keyboard with the zones. Done 2026-11-13:
   `VSynthEmuEditorTest` holds each MSM track, Matrix Control and zone to its own parameters, the FX page's four pages,
   each effect on the path to its page, and D to every parameter but the engine's three and Scale Tune (745 of 761).
5. Landing: the plugin's editor is D, the tabbed editor's files go, `VSynthEmuEditorTest` takes `TEST_UI_LAYOUT`'s place
   and the plants hold D, these sections the only description, v196. Done 2026-11-13: the tabbed editor's twelve files
   and its layout test went; `VSynthEmuEditorTest` took the checks of it D's lacked (every effect type, the FX page's
   buttons and cards, the header's build and buttons) and a fresh editor's faces, which found D's panels showing no
   knobs until a Type moved (fixed); D's patch box says what a patch misses; D has 29 planted errors of its own.

### Adding a control

Every control is made from its parameter's ID, so a new parameter needs a row in a table, not code of its own:

1. Its place: a rack panel's face (`kFaces` in `UiOscPanel.cpp` or `UiCosmPanel.cpp`) for what a block is played by; its
   kind's DETAILS face (`UiDetailTables.cpp`) for the rest of a block's settings; its kind's row (`UiBlockKinds.cpp`) for
   an envelope, an LFO, a depth or a Matrix destination; a page's card (`Pages::CardRows`, as `UiPlayPage.cpp`'s) for
   what is the patch's; the FX page (`FxPanel::buildCards`) for the effects'.
2. Its parameter's ID and its name: the control is made as its parameter is (`Controls`, `ControlGrid`: a choice a box, a
   switch a switch, any other a knob, or on an envelope a bar) and attached to it. An OSC's or a COSM's is made for each
   instance by its index (`Params::oscId`, `Params::cosmId`), never named for one.
3. `VSynthEmuEditorTest`: it moves every control and says a parameter no control reaches (`list` prints them all), a
   control over another or outside its parent, and text cut short. Pages don't scroll: a card must fit its page's
   1200 × 628, and only the FX page's list scrolls.

### Checks

- `VSynthEmuEditorTest <rom> [folder | list]` (in `verify.sh`; from v196 in `TEST_UI_LAYOUT`'s place): a fresh editor's
  panels showing their faces; at the smallest, default and largest sizes the drawing filling the window, scaled whole; on
  each page, and on SYNTH with each block selected, no control outside its parent, over another, without a size or with
  its text cut short; every control moved, each instance's (each OSC, COSM, MSM track, Matrix Control and zone) moving its
  own parameters alone, and every parameter with a control but the 17 below (the VC-2 mode's held apart from v451 to
  v453, on its pages since: "The VC-2 mode's pages");
  each page's name, block and effect pressed;
  the header's build, Browse…, ROM… and each PCM OSC's Load…, and a patch's note; a curve's points dragged, a route on its
  block, the list's and the overviews' presses; the FX page on every effect type, its list's text whole with room for 15
  rows, its left cards level with its list, and its page buttons both ways; an OSC's display (v200, `EditorWaveTest.cpp`):
  each analog waveform drawn as the oscillator plays it at the settings as they stand, no two alike but X-MOD and SAW on
  OSC 2, a square's picture moved by its Pulse Width, and a loaded wave's view holding the file's own lowest and highest
  samples, replaced by a newer wave's; the panel's zone (v684, `EditorZoneTest.cpp`, on the image's first kit that opens
  off zone 1): the selector greyed while its waves encode, then on its Current Zone, each arrow and a ZONES cell hit at
  their painted points through the drawing's own hit test and switching the panel, the panel's cell drawn ringed in its
  colour and another not, the footer drawn anew; the footer's keyboard (v201, `EditorKeysTest.cpp`): a white key's and a black
  key's click as their notes, a press lower on a key louder, a drag across keys letting each go, a press sounding
  through processBlock, and the fold: the window shorter by the footer, the layout holding, an editor on the folded
  session opening folded, and back; the Time Trip pad (v202, `EditorPadTest.cpp`): a click at the centre, the top right
  and the bottom left and a drag as their controllers (X then Y, up being up, 0 and 0 to lift), Pad Hold keeping the
  finger and the session keeping Pad Hold, Trip X on another controller and OFF, and the column's switches each on the
  followed OSC's own parameters; a switch's name measured as D draws it (v202: the check had measured JUCE's tick box,
  and passed "Beat K…"). With a folder it draws each page, each block and each lower view into it; with
  `list` it prints the parameters no control reaches.
- `mutate_panel.py --editor`: the editor's planted errors, D's (`panel_muts.txt`'s `editor-d-` lines) and the FX page's
  (`editor-fx-`, `editor-row-gap`), each built into `VSynthEmuEditorTest`, to show the check catches it.
- `TEST_SNAPSHOT=file.png` (PluginTest): D drawn offscreen as it opens, with `TEST_SNAPSHOT_PAGE=n`, `TEST_SNAPSHOT_BLOCK=n`,
  `TEST_SNAPSHOT_SIZE=WxH`, `TEST_SNAPSHOT_ANALOG=1`, `TEST_SNAPSHOT_TYPE=n` (COSM 1's type, it selected),
  `TEST_SNAPSHOT_FX=page` (with `TEST_SNAPSHOT_FXTYPE=n`) and `TEST_SNAPSHOT_PATCH=file.p00`. `TEST_FX_PANEL=1`: the FX
  page's lists and values against the firmware's text.

### Not shown anywhere

17 of the V-Synth's 763 parameters have no control; only a host reaches them:

- Scale Tune (13).
- The engine's Pitch, Time and Formant (3): unread since v191, kept for old sessions.
- The Time Trip circle (`timeTrip`, 1): a finger going round the rim, for a host's automation; the pad sends the XT's
  controllers instead (v202, the user's choice).

The VC-2 mode's 1,344 (v451, with v809's three, v812's eight and v813's one; `vc2…`, after the 763) each have a control on the VC-2's pages from v453, where
`VSynthEmuEditorTest` held them apart until then.

### The VC-2 mode's pages {#vc2-pages-pointer}

Built in v453 (2026-11-22): `UI_DESIGN_VC2.md` beside this file, with its mock-up `UI_DESIGN_VC2.html`. The header's
V-SYNTH/VC-2 switch is the session's mode (d-15); in VC-2 mode six pages, each of the 1,344 on one of them, made from
the VC-2's tables (`UiVc2*.cpp`) by D's parts, which take a mode's tables where they took the V-Synth's (a Block's
`Model`, a panel's or a page's `Mode`). A VC-2 control's kind and text come from rom.4's value strings (d-8, d-9).
`VSynthEmuEditorTest` checks them as D's (`EditorVc2Test.cpp`, `EditorVc2TextTest.cpp`). What waits for `Vc2Synth`
says so on its page. That file comes here once those come, and goes.

### Still to do

The user's testing notes (2026-11-14): the OSC display drawing the loaded wave and the chosen analog waveform (done in
v200); the Time Trip column made the XT's pad (the user's choice: a press freezes the wave, circling scrubs it, release
lets go, sending Time Trip Assign X and Y into the synth as the XT's pad and the iOS app do; Hold; each OSC's Time Trip
switch and Beat Keep; the circle parameter kept for host automation alone; done in v202); the footer's keyboard
playable, and folding away with the window shorter by its height (the user's choice; done in v201).

Each with the user's yes where it needs one: Inter and JetBrains Mono built in (a folder for font files); the Time Trip
position on the wave; dragging a source onto a knob to make a Matrix route; the VC-2 mode's pages; the page and the block
kept when the editor's window closes (it opens on SYNTH, with COSM 1 selected).
