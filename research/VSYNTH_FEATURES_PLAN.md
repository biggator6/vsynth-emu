# The V-Synth's missing features: the plan {#features-plan}

Proposed 2026-12-23, its decisions d-32 to d-38 taken the same day; nothing here has started. The user's order (2026-12-23): "Plan in order: resample/input sample,
sample editing, rhythm mode, patch tools, arpeggio recording, step modulator options. Plan VC-2 changes listed above
separately." The VC-2's are in `research/VC2_FEATURES_PLAN.md`.

Pages are the printed ones of the XT Owner's Manual (`research/V-SYNTH_XT_OM.txt`; the PDF's own page number is one more).
What the manual says is in our words. An address marked *string* is only a screen's title in rom.2, or the word in its code
that points at one: a place to start reading, not a routine read.

## What holds for every step {#feat-rules}

- Each version is as CLAUDE.md's "Each version" says: one part whole, its harness at 0 different, its plants, the
  per-file runs, `verify.sh`, its facts once. Names first, then the code.
- Load-time and edit-time firmware runs in the interpreter; only what runs in the audio thread is ported by hand.
- New host parameters are added after the last, so a session's and a host's automation keep their places.
- `PluginProcessor.h` (300 lines) and `XtSynth.h` (293) are at the limit: the first change to either starts with its split.
- UI work follows `research/UI_DESIGN.md`, which gets each new page's section before the page's code.

## Step 1. Resample, then sampling the input {#feat-sampling}

### What the XT does (pp. 104–112)
- Eight templates, each a set of: Sampling Type (stereo, mono mix, mono L, mono R), Input Source (analog, optical,
  coaxial, RESAMPL, USB), Trigger Mode (MANUAL, MIDI start, LEVEL, NOTE), Trigger Level, Pre Trigger 0–1000 ms, Pre Gain
  −12…+36 dB, a pre-effect (compressor, limiter, each with a noise suppressor, or the suppressor alone), and a
  metronome (when it sounds, level, count-in of 0–2 measures, tempo, time signature).
- RESAMPL records what goes to MAIN OUT, effects included, through the Pre Gain and pre-effect.
- After STOP: preview, then OK (kept at the sample number), RETRY or Cancel. A new sample is encoded LITE.

### What there is
- The parameters by name in rom.2: Sampling Type to Count In at IDs `0x4f8`…`0x50c`, the signature `0x50e`, `0x50f`,
  template names `0x4f0`…`0x4f7`, the template chosen `0x34`. The factory values are in the manual (pp. 104, 105).
- `V-Synth Template.s00` holds the templates in a project (loaded by `0x89477ee0`).
- The audio task's flags beside the preview's (`0x89cf7e78` + 0x10 and + 0x14) add the sampling input's two ways, and
  `0x89cf76f8` is the sampling input: found, not read. "NOW SAMPLING" is pointed at from `0x89448508` (*string*).
- The pre-effects are programs of the effect chip (they write its slots 0x90 and 0x92), so `XtFxChip` can run them once
  the firmware's driver loads them.
- In the plugin: the host's input at 44.1 kHz (`XtHostInput`), the preview player (`XtPreview`), a wave made LITE by
  rom.2's own import and a wave file written by rom.2's writer (`XtFwWaveFile`), the host's transport.
- Nothing recorded before v721; from it, RESAMPL by hand (START and STOP).

### The work
1. **The recorder and RESAMPL.** Done, v721 (HARDWARE_FIRMWARE.md {#sampler}). Read how rom.2 takes the block for RESAMPL (which words, before or after Master Level,
   how 24 bits become 16), and port that. The audio thread writes to memory taken before recording starts; no
   allocation, lock or file there. The tap is in the XT's 44.1 kHz frames, before the conversion to the host's rate, so a
   resample isn't converted twice. Sampling Type, Pre Gain and MANUAL. STOP, preview, OK, RETRY, Cancel.
   Check: the recorder's frames against rom.2's on the same blocks, 0 different; a note resampled and played back at its
   root with everything flat against the first take, its difference stated; no allocation in the audio thread.
   The samples folder with it (d-32): asked for the first time a recording is kept, the picker opening on the plugin's
   own folder; kept in `settings.xml` and changed from the page. A take stays in memory until OK, so RETRY and Cancel
   leave no file. A folder that can't be written says so and keeps the take.
2. **The input.** Done, v722 (HARDWARE_FIRMWARE.md {#sampler-triggers}). Input Source as RESAMPL or INPUT (d-34). The triggers LEVEL, NOTE and MIDI, the Pre Trigger, the level
   meter with the trigger's mark. Check: each trigger's first frame against rom.2's on seeded input, 0 different.
3. **The metronome and count-in.** Done, v723 (HARDWARE_FIRMWARE.md {#sampler-metronome}). The click's sound and timing from rom.2; heard, never recorded. Written as a part of
   its own, as step 5's Real Rec uses it.
4. **The pre-effects.** Done, v724 (HARDWARE_FIRMWARE.md {#sampler-pre-effects}). The driver's loading of the programs, then the chip on them, held to the driver in the harness as the
   other effects are. There is no recording of the XT's pre-effects to hold the chip's result to.
5. **The templates and the page.** Done, v725 (HARDWARE_FIRMWARE.md {#sampler-templates}). Eight templates with rom.2's defaults, read from and saved to a project's
   `V-Synth Template.s00` by rom.2's own routines; the SAMPLING page's General, Pre-Effect and Metronome cards.

Done when the user resamples a patch with its effects in Reaper, plays the result on an OSC, and reopens the session
with it there.

## Step 2. Sample editing {#feat-editing}

### What the XT does (pp. 107–109, 112–118)
- Twelve functions on a region or at Current: Cut, Truncate, Copy, Clear, Paste, Insert, Zero Insert (a length), LR-Mix,
  Trim (a length), Normalize (a percentage), Reverse, Region (to a sample of its own). Undo. Copy and paste work between
  samples. An edit drops the encode.
- Sample tools: Name, Copy, Move, Exchange, Delete; Info with Original Pitch, Fine Tune, Loop Mode.
- Aids: Zero Cross Search, Adjust, Length Lock; Original Tempo worked out from the loop, time signature and length.

### What there is
- Truncate and the loop setters are read and in the plugin ({#wave-truncate-read}). The other eleven share its engine:
  the edit function is `0x13a8`, 0…11 in the manual's order; `0x894a8990` makes the function's object, `0x894a8b80`
  gives its range, `0x894a8c00` and `0x894a8c70` run it; `0x894a9e00` keeps the audio for Undo.
- The WAVE page has the region, both loops, the events, Preview, Revert and Save Wave.
- The LIBRARY page has rename, copy, move and delete for a project's waves; no exchange.
- Original Tempo is a parameter; nothing works it out from the loop.

### The work
1. **The engine in the interpreter.** Done, v726 (HARDWARE_FIRMWARE.md {#sample-edit}). For all twelve functions, with Truncate through it held to what the plugin has now.
   Check: each function on mono and stereo waves at seeded regions against rom.2's whole edit, screen included, 0
   different, refusals too.
2. **The edits that need no clipboard.** Done, v727 (HARDWARE_FIRMWARE.md {#sample-edit-page}). On the WAVE page: Cut, Clear, Zero Insert, LR-Mix, Trim, Normalize, Reverse, with
   Undo. Normalize, Reverse, Trim and Cut are the ones most wanted, so they are the first on the page.
3. **The clipboard.** Done, v728 (HARDWARE_FIRMWARE.md {#sample-edit-clipboard}). Copy, Paste, Insert, Region, between OSCs and zones.
4. **The aids.** Done, v729 (HARDWARE_FIRMWARE.md {#sample-edit-aids}). Zero Cross Search, Adjust, Length Lock, and Original Tempo from the loop, by rom.2's own arithmetic.
5. **Exchange and Info.** Done, v730 (HARDWARE_FIRMWARE.md {#wave-info}); step 2 is whole. Exchange on the LIBRARY page, one edit for Undo, as the others there; and the wave's Info: Original Pitch, Fine
   Tune and Loop Mode.

Done when a resample from step 1 is cut, normalized, encoded and saved, and rom.2's loader takes the file.

## Step 3. Rhythm mode {#feat-rhythm}

### What the XT does (pp. 102, 103)
- Four kits, R01–R04, each five patches: 493–497, 498–502, 503–507, 508–512. Each patch plays an octave from C2, the last
  C6 to C7 with thirteen keys, so 61 sounds, each a zone.
- The arpeggiator and the MFX, chorus and reverb come from the kit's first patch.
- A Setup screen of each key's level, pan and three sends, as knobs and a graph, the key picked from the keyboard.
- Kits are named, copied, initialized, listed, deleted and written.

### What there is
- A patch's sixteen zones, each with its waves, play already (`XtSynth::Zones`). Clean Project keeps 493–512.
- rom.2's Rhythm Map Mode and Number are IDs `0x51b` and `0x51c`. RHYTHM PLAY is pointed at from `0x893eb868`, the level setting's
  screen from `0x89408fe4`, RHYTHM Copy from `0x893c7e44` (*strings*).

### The work
1. **Read how a kit plays.** Done, v731 (HARDWARE_FIRMWARE.md {#rhythm-kit}): which patch and zone a key picks, what is taken from the key's own patch and what from the
   first, how voices are shared, what the octave does to the key's pitch.
2. **The engine.** Done, v731 (`xt_kit`). One `XtSynth` with a kit's five patches behind it, a voice reading the patch of its key; not five synths
   added together, which would have five times the voices and five sets of LFOs. Everything patch-wide a voice reads (key
   assign, portamento, bend, Matrix, Step Modulator, tune) must go by its patch, as a zone's goes by its zone today.
   Check: `xt_tone`'s cases on kits, 0 different; every existing case and A/B render unchanged.
3. **Loading, the switch and the session.** Done, v732 (HARDWARE_FIRMWARE.md {#rhythm-kit-load}). PATCH or RHYTHM and the kit's number; the five patches from the project, their
   waves encoded on the pool.
4. **The kit's page**. Done, v733 (HARDWARE_FIRMWARE.md {#kit-panel}, UI_DESIGN.md {#kit-page}): 61 keys, the selected key's sound edited on the pages as they are, the Setup graph, pick by MIDI.
5. **The kit's tools**: name, copy, initialize, delete, and write as five patches in the project by rom.2's writers.
   Done, v735 (HARDWARE_FIRMWARE.md {#kit-tools}): the kit copied whole. RHYTHM Copy, one key's part to another
   key, goes with step 4's Copy, whose routines it shares.

Done when a kit of the user's project plays over C2–C7, is edited, saved, and loaded by rom.2.

This is the largest step: item 2 changes what every voice reads.

## Step 4. Patch tools {#feat-patch}

### What the XT does (pp. 61, 73–77)
- PATCH Copy: a zone, OSC, COSM, TVA, MFX, chorus, reverb, arpeggio or Step Modulator from any patch, or the current one,
  between zones and between OSC 1 and 2 or COSM 1 and 2.
- A category for each patch, and the patch list searched by it.
- Patch Palette: favourites in banks. Compare: hear the patch a write would replace. Patch Delete.

### What there is
- A patch's store read and set by rom.2's setters (`xtFwPatchSet`), saved by its writer, initialized; browsing by project;
  the LIBRARY page's edits, delete among them. The category is ID `0x10f`, its names in rom.2; the palette is IDs `0x35`,
  `0x36` and a project's `V-Synth Palette.s00`. PATCH Copy is pointed at from `0x893c7528` (*string*).

### The work
1. **PATCH Copy**, rom.2's own copy run in the interpreter on the two stores, applied as a patch is. A dialog from the
   patch box. Check: every part, zone pair and OSC pair against rom.2's, 0 different. DONE v736, with RHYTHM Copy.
   Not one edit for the host's undo: the parameters reach the host one by one, as a patch's load sends them.
2. **Categories**: set beside the name, saved; a filter in the patch box's Browse and on the LIBRARY page.
   DONE v738 (d-68 to d-70).
3. **Patch Palette**, from and to the project's `.s00` by rom.2's routines; a strip opened from the patch box.
   PUT OFF (the user, 2026-12-25: "patch palette can wait - it makes little sense in a plugin vs a performance
   instrument"). Next after item 2 is item 4.
4. **Compare**: the patch at the save's number played in place of the edited one, then the edit back exactly.
   DONE v739 (d-71 to d-73).

5. **Sound Shaper** (pp. 40, 41, 77, 78), in the plan from the user's 2026-12-23: "when you get to the 'sound shaper'
   templates - look into adding randomization and patch morphing capability". The XT's templates and their controls first.
   DONE v743 (HARDWARE_FIRMWARE.md {#sound-shaper}). Taken while it was built, for the user to overturn:
   - **d-92, the templates are read from the user's `V-SynthXT.rom`**, the update rom.2 was unpacked from: sought beside
     each rom.2, in the folder above it and in the plugin's own folder, or chosen on the page and remembered.
   - **d-93, it is a page of its own, SHAPER**, between WAVE and SAMPLING; refused in Rhythm mode.
   - **d-94, a template's waves come from the factory project**, whatever project is browsed.
   - **d-95, a template loads as it is chosen**, and its controls stay with the session until another patch loads; the
     pads' XY1 and XY2 go back to the template's own when the editor is opened again.
6. **Randomization and patch morphing** (Randomize DONE v740, Morph on hold), looked into with it (the same ask). Neither is known to be the XT's, so they'd be
   the plugin's own and are designed and put to the user before any code. The design, with its decisions:
   [RANDOM_MORPH_PLAN.md](RANDOM_MORPH_PLAN.md) (2026-12-26). What it answers:
   - Randomize: which parts (an OSC, a COSM, the envelopes, the effects), how far from the patch as it stands, what is
     never touched (levels, the waves, the zones), whether Sound Shaper's own controls and ranges make good bounds, and
     one undo for a press.
   - Morph: between which patches (two, or the pad's four corners), what continuous values do, what a switch, a Type or
     a wave does part way (it can't be mixed, so it changes at a point), whether the amount is a host parameter, and what
     moving some 700 parameters costs a held note.

## Step 5. Arpeggio recording {#feat-arp}

DONE, v741 (HARDWARE_FIRMWARE.md {#arp-record}). Taken while it was built, for the user to overturn:
- **d-86, Step Rec's count of held keys starts at 0.** rom.2 leaves it standing if a recording ends with a key held,
  and then the next one's cursor doesn't move on.
- **d-87, not recorded**: Bank Select, as on the XT, and the MIDI mode messages (120 to 127) too, which hosts send as
  they stop.
- **d-88, the pattern can be edited while it records**, and a patch loaded meanwhile is recorded into.

### What the XT does (pp. 66, 67)
- Real Rec: with Grid and End Point set, a metronome sounds and playing is recorded over the pattern's length, pass after
  pass, each adding notes and controllers.
- Step Rec: keys played and a cursor press enter a step; a key held over a cursor press ties.
- At most 16 pitches and controllers in all; another isn't recorded.

### What there is
- The pattern's grid, its values, clears and INIT ({#arp-pattern-edit}). The recorder is the Pattern Edit object
  `0x8987f7b8` (constructor `0x89304bb0`), its pattern writes `0x89304e2e`…`0x89305fc8`: found, not read. The user's d-10
  left both recordings for later as an item of their own; this is it.

### The work
1. **Step Rec**, its keys, ties, controllers, advance and the 16-line limit, against that object in `xt_arp`, 0 different.
2. **Real Rec**, on the arpeggio's own clock, how it rounds a note to a step and measures its length, the count of passes;
   step 1's metronome. Same check, on seeded playing.
3. **The card**: Real Rec, Step Rec and Stop, the cursor's advance on screen and by a key.

## Step 6. Step Modulator options {#feat-msm}

DONE, v742 (HARDWARE_FIRMWARE.md {#msm-graph}). Taken while it was built, for the user to overturn:
- **d-89, Hand Draw is on as the editor opens**, as on the XT, for the four tracks together, and isn't kept in the
  session.
- **d-90, a preset is set at one click**, where the XT's window sets it as it is chosen and has a Cancel. The edit
  reaches the host as one gesture; whether its undo takes all sixteen steps back at once isn't tried in a host yet.
- **d-91, Copy Graph's patches are those of the project the patch box browses**, as they were saved.

### What the XT does (pp. 68, 83, 84)
- A menu on a track's sixteen steps: Reset, Invert, Reverse, Shift Right, Shift Left, a preset graph, Copy Graph between
  tracks and between patches, and Hand Draw.

### What there is
- The four tracks, their settings and their steps as bars, each dragged by itself. In rom.2 the menu's names are at
  `0x8978723c`…`0x8978729c`, "Preset Graph Pattern" at `0x89777f44` with sixteen presets named before it, and Copy Graph
  Pattern is pointed at from `0x893f4650` (*strings*).

### The work
1. **The menu's operations**, each rom.2's: how Invert treats the centre and whether Shift and Reverse go by End Point or by
   all sixteen are read, not guessed. Check: each against rom.2 on seeded tracks, 0 different.
2. **The preset graphs**, their values read from the user's rom.2 at run time, never copied into the repository, and
   **Copy Graph**.
3. **Hand Draw**: one stroke across the bars sets each one it passes. One edit for the host's undo.

## Order and size {#feat-order}

| Step | Versions, about | Needs |
|---|---|---|
| 1. Resample and sampling | 5 | nothing |
| 2. Sample editing | 4–5 | step 1's d-32 |
| 3. Rhythm mode | 5–6 | nothing; the engine change |
| 4. Patch tools | 3–4, and Sound Shaper, randomize and morph (not sized) | nothing |
| 5. Arpeggio recording | 2–3 | step 1's metronome |
| 6. Step Modulator options | 1–2 | nothing |

Merged into vc2-mode 2026-12-26: v721 to v743 (notes.txt). Patch Palette is put off and Morph on hold.

About 20 to 25 versions. Each step is merged and can be released on its own. The counts are estimates: steps 1, 3 and 5
rest on firmware not read yet.

## Decisions {#feat-decisions}

All decided by the user, 2026-12-23. Each says what was taken, then what wasn't.

- **d-32, where a recorded or edited wave is kept.** Decided: in a folder the user chooses, not the recommendation: a file
  written by rom.2's writer, which the session points to as it does to any wave; Save Wave and Save Project As copy it
  into a project. The wave loaded from disk is never written over. Not taken: the plugin's own folder alone; inside the
  session.
- **d-33, how long a recording can be.** Decided: 5 minutes in stereo, about 53 MB, taken only while recording is armed,
  the time left shown. Not taken: 10 minutes; a setting.
- **d-34, Input Source.** Decided: RESAMPL and INPUT, the plugin's one input standing for the XT's jacks and USB; a
  template that names another keeps its value when saved. Not taken: RESAMPL alone; all five names.
- **d-35, the MIDI trigger.** Decided: the host's transport starting, or a MIDI start message if one comes. Not taken: the
  message alone; the host's next bar.
- **d-36, the metronome's way out.** Decided: the main output, never the recording, silent when the host is rendering. Not
  taken: an output of its own; no metronome.
- **d-37, Rhythm mode's place.** Decided: a PATCH / RHYTHM switch in the instrument's patch box. Not taken: a page of its
  own; a plugin of its own.
- **d-38, numbers and branches.** Decided: v721 to v799 here and v800 to v849 for the VC-2's plan, one branch a step
  (`claude/sampling` first), each merged into vc2-mode when done, so both plans can run at once. Not taken: one running
  sequence; one branch a plan.

- **d-43, what is heard while RESAMPL is armed.** Taken while v721 was built, not asked: the plugin's sound stays as it is.
  The XT turns MAIN out and plays the recorded signal 24 dB lower in its place, which in a host is a drop in the mix for as
  long as the page is armed. What is recorded is the XT's either way. Not taken: the XT's drop.
- **d-44, the metronome's settings.** Taken while v723 was built, not asked. No Tempo of its own: the XT's sets the machine's
  one tempo, so the click goes by the header's Tempo or the host's. Metro Type is OFF until chosen, where the XT's
  templates have REC, so nobody hears a click they didn't ask for; Count In begins at 1 measure, Beat at 4/4, Level at
  100. ALWAYS's clicks end when the take is made, so Preview is heard alone.
- **d-45, the limiter's Ratio.** Taken while v724 was built, not asked. The XT forgets to send Ratio as LMT+NS is chosen,
  so its limiter is at the last ratio sent (100:1 from power on) whatever the screen shows, until Ratio is moved. The
  plugin sends the one it shows. Not taken: the XT's fault.
- **d-46, the pre-effects with Effects off.** Taken while v724 was built, not asked. The sampler runs a chip of its own for
  them, about an eighth of a core while the sampler is armed or records. Not taken: the card at rest with Effects off.
- **d-47, the factory templates' metronome.** Taken while v725 was built, not asked. OFF in the plugin's eight, by d-44; the
  XT's have REC. A project's file is taken as it is. Not taken: the XT's, a click with the first take.
- **d-48, the template chosen at first.** Taken while v725 was built, not asked. Resampl, as an instrument seldom has an
  input; the XT's is the first, Mic. Not taken: the XT's.

- **d-49, each edit a file of its own.** Taken while v727 was built, not asked. By d-32 a loaded or kept wave is never
  written over, so an edit's wave goes to the samples folder at the next slot, and the folder grows by one an edit. Not
  taken: one file written over by each edit, which would leave Undo and other sessions on the wrong wave.
- **d-50, an edited wave plays as LITE.** Taken while v727 was built, not asked, as the XT drops the encode with an edit. An
  Encode Type chosen on the OSC encodes it again. Not taken: the encode made again by itself.
- **d-51, Undo.** Taken while v727 was built, not asked. An edit at a time back to the wave loaded, where the XT goes back
  one; not kept in the session, and it deletes no file. Not taken: the XT's one step.

- **d-52, Copy leaves the loops.** Taken while v728 was built, not asked. The XT's Copy sets the backward loop to the whole
  wave. Not taken: the XT's, a copy that changes what is played.
- **d-53, where Region goes.** Taken while v728 was built, not asked: a file no OSC plays, or the other OSC, in place of the
  XT's sample number. Not taken: a file picker for any wave to add to, which the clipboard's Insert does already.

The next four were taken while v729 was built, not asked:
- **d-54, the point the aids move** is the last one pressed, on one page, in place of the XT's three screens and its cursor.
- **d-55, Length Lock is a switch for each OSC's wave**, off at first, not kept in the session, and a drag obeys it.
- **d-56, Meas and Beat set by hand stay** as the loop is changed, until another wave is loaded. The XT counts them again
  each time its screen opens. Not taken: that, since the page is always open and a drag would undo what was typed.
- **d-57, a plain drag leaves Current where it is**, as before. The XT's takes Current with a region's start as it passes.

The next two were taken while v730 was built, not asked:
- **d-58, Exchange carries the patches.** A patch goes on playing the wave it played, at its new number, as after the
  page's moves. Not taken: the XT's, which leaves the patches' numbers and so changes what they play.
- **d-59, a saved wave holds what is played.** Original Key, Original Tempo and the Loop Modes go into the file, as the loops
  already did. Not taken: the values the wave was loaded with, which lost a change made on the page.

Taken while v732 was built, not asked:
- **d-60, PATCH / RHYTHM loads from the files.** Unsaved edits are lost on the switch, as on the XT and as ◀ ▶ do. Not
  taken: asking first, or keeping both sides' edits.

Taken while v733 was built, not asked:
- **d-61, the ZONES page is the kit's page.** In Rhythm mode the 61 keys take the zones' place. Not taken: a tenth page.
- **d-62, the arpeggio, tempo, Step Modulator and effects are the kit's, from any key.** They are its first patch's, as on
  the XT, so they stay on the panel as the key changes. Not taken: greying them away from the first octave.
- **d-63, Save… writes the kit's first patch alone**, until item 5 writes all five (v735 does). Edits of the other four are in the
  session. Not taken: greying Save….
- **d-64, Select Note by KBD** works while the kit's page shows, and is on at first. Not taken: selecting from every page, which
  would move the panel while a part is played.

Taken while v735 was built, not asked:
- **d-65, Delete puts the kit's files in the Trash**, asked first, and is grey in the factory project (d-25). The kit
  playing goes on, so a save brings it back. Not taken: writing initialized patches with empty names, as the XT does.
- **d-66, a name or an Init is the session's until Save…**, as an edit is. Not taken: writing the file at once.

Taken while v736 was built, not asked:
- **d-67, two of the XT's RHYTHM Copy faults aren't copied.** From the kit playing the XT finds the source key's zone
  but reads it from the patch of the key it goes to, and it takes a key over all fifteen splits for zone 1's: either way the wrong
  sound is copied. The plugin copies the key that was chosen. The arpeggio's copy bringing the Step Modulator's
  settings is kept, and said in the window. Not taken: all three as on the XT.

- **d-68, Category is in the menu under the patch's name**, not a control of its own in the header, which has no room
  left beside the name. Not taken: a second line in the patch box.
- **d-69, the category browsed by holds for the arrows too**, stays when another project is browsed, and is kept in the
  session. The line under the name says it, so an arrow that passes patches over isn't a surprise. Not taken: the menu
  alone, or All again at each project.
- **d-70, several patches given one at once on the LIBRARY page.** The XT gives one patch at a time. Not taken: a row's
  menu for one patch alone.

- **d-71, Compare is a button in the patch box**, not a switch in a save window as on the XT: the plugin's Save opens
  the system's own file window, which can't have one. It plays the patch browsed, which Save offers to replace.
- **d-72, the panel keeps showing the edit** while the saved patch is heard, and an edit made then ends Compare, so
  no control is ever turned unheard. Not taken: the panel showing the saved patch, which would move every parameter in
  the host and write itself into its automation.
- **d-73, closing the editor ends Compare**, as nothing would then show it is on.

## Risks {#feat-risks}

- **RESAMPL's exact point.** If rom.2 takes the chip's 24 bits to 16 in the hardware, the last bit's rule can't be seen in
  the firmware; a resample recorded on the user's XT would settle it.
- **The pre-effects' sound** has no reference until the XT is recorded through them.
- **Rhythm mode touches every voice's reads.** A read left on the first patch sounds right on most kits and wrong on a
  few, so the harness's kits must differ in every patch-wide value.
- **Host undo.** An edit of many parameters at once must reach the host as one gesture; hosts differ, so Reaper is tried.
- **Wave files left behind** by Undo or a deleted session. The folder is the user's (d-32), so the plugin never deletes a
  kept wave there by itself.
- **The samples folder moved or missing** (another computer, a drive not mounted): the session's wave isn't found, and is
  said missing as any wave's file is.
