# The VC-2's missing features: the plan {#vc2-features-plan}

Proposed 2026-12-23, its decisions d-39 to d-42 taken the same day; steps 1 to 7 and step 9's Breath and Patch Palette are done (v800 to v814), in vc2-mode and on GitHub from v815; step 8, Talk Switch and DIRECT OUT are skipped (d-43, d-44). The user's words (2026-12-23): "Plan VC-2 changes listed above separately."
It takes the list given that day in its order. The V-Synth's plan is `research/VSYNTH_FEATURES_PLAN.md`; the rules there
({#feat-rules}) hold here too, with rom.4 for rom.2.

Pages are those of the V-Card Owner's Manual's VC-2 part (`research/VC-2_XT_OM.pdf`, gitignored), whose printed and PDF
numbers agree. An address marked *string* is only a screen's title in rom.4, or the word in its code that points at one.

"By the code" below means read in the source. Nothing in the list was run in the plugin.

## Step 1. The carrier input for Processor patches: done in v800 {#vc2-feat-carrier}

**The XT** (pp. 17, 19, 29, 37). Processor Type 1 and 2 take an outside sound on INPUT L as the carrier, the mic as the
modulator, and don't follow the keyboard.

**What there is.** rom.4 posts a held C4 for these patches (Category 10 and 11), its EXTIN converter then picks voice
kind 7, and kind 7 plays the input frame's word 4 on both sides. All of that is ported. (Withdrawn, v800: the C4's way was
ported, but nothing asked for it after a patch, so these patches were silent; HARDWARE_FIRMWARE.md {#vc2-sidechain}.) `Vc2PartPlayer::inputOf` fills
words 1 and 5 with the mean of left and right and leaves word 4 at 0, so by the code these patches have no carrier.

**Which side is which.** By v204's mapping word 4 is the chip's slot 0x98 and word 5 its slot 0x9a. On rom.4's program the left
input reaches the first and the right the second, whatever External In Type says: the manual's own arrangement, carrier
left and mic right. The mapping itself hasn't been held to an XT, and word 1's slot is still open
(HARDWARE_FIRMWARE.md, "rom.4's outside input"). So the carrier needn't wait for the XT's recordings; the mic's word 1 stays
the stand-in it is.

**The work.** One version.
- A second input for the carrier in the effect build, and word 4 filled from it (d-39). With nothing connected there,
  every word is as today.
- The MIC IN card shows the carrier's level, and says so when a Processor patch has no carrier.
- Check: a Processor patch through the plugin against the part driven directly with the same frames, 0 different; a
  silent carrier; the V-Synth's build with its buses unchanged; auval; Reaper, and a second host.

## Step 2. The effect types' own parameters: done in v801 {#vc2-feat-fx}

**The XT** (pp. 33, 43–67). Each of the 41 MFX, 8 choruses and 14 reverbs has its own settings.

**What there is.** The effects run and take a patch's values. The FX page has the types and levels, and a card that says
the rest waits. The V-Synth's `FxPanel` already edits such parameters by ID, reading either image's descriptions.

**The work.** One or two versions.
- The list on the VC-2's FX page through the same panel, the types named from rom.4.
- An edit written to the patch's store as rom.4's setter does (v801: in native code, `vc2StorePut`, held to rom.4's front;
  a Type's change of its slots with it, {#vc2-fx-types}) and kept in the session, so a save carries it. Held
  notes keep sounding, as v713 has it.
- Check: every type's every ID moved, the driver given it as rom.4 gives it, 0 different; the session saved and reopened.

Not host parameters, as the V-Synth's aren't (the user's scope, 2026-11-21).

## Step 3. Saving, naming and managing patches {#vc2-feat-patches}

**The XT** (pp. 20–24, 40). Name, write with Compare, copy the controller settings to a range of patches, delete; save and
load a project.

**What there is.** rom.4's own writer and setters already run and are checked (`vc2PatchWrite`, `vc2PatchSet`, v505 and
v506), used until now only for the capture tools. The V-Synth's patch box has Save and Save Project As. A `.vc2` project's
patches browse and load. The LIBRARY page is the V-Synth's alone (d-26).

**The work.** Three versions.
1. **Done in v802** (HARDWARE_FIRMWARE.md {#vc2-patch-save}). **Save and name** a `.p02`: the loaded store with every host parameter written in, file by rom.4. Check: saved unchanged,
   its file byte for byte; each parameter moved, saved, loaded, the same; the VOCODER OSC's own IDs too.
2. **Done in v803** (HARDWARE_FIRMWARE.md {#vc2-project-save}). **Save into a project, Save Project As**: the project's folder, its links to preset waves and three `.s00` files.
3. **Done in v804** (HARDWARE_FIRMWARE.md {#vc2-patch-manage}). **Compare, delete and Copy Controller Settings**. The last is rom.4's own copy in the interpreter (its menu name is
   pointed at from `0x89920480`, *string*), refusing "INITPATCH" as the manual says.

This comes before the mic settings and chord memory, as those are kept in a project's files too.

## Step 4. Mic settings {#vc2-feat-mic}

**The XT** (pp. 24–26). Before the vocoder: a three-band EQ, then nothing, a compressor or a limiter each with a noise
suppressor, or the suppressor alone, and the mic's level. Eight named settings, saved as they are changed, apart from the
patch.

**What there is.** The values are IDs `0x4f7`…`0x51f`, eight blocks of 29 bytes at `0x89addb10` in rom.4's memory (`0x8992fc90`, said here before v806, is the SysEx map's table for them); the screen is
pointed at from `0x89469ee8` (*string*). What sets the chip for them is `0x8935a450` (v805). The pre-effects are the chip's programs.

**The work.** Three versions.
1. **Done in v805** (HARDWARE_FIRMWARE.md {#vc2-mic-driver}). **The driver's part**: read what rom.4 sends the chip for each type; check it against rom.4 as the other effects are.
2. **Done in v806** (HARDWARE_FIRMWARE.md {#vc2-mic-path}). **The mic through the chip.** Before it the mic reaches the part without it, by the stand-in rule. This changes the mic's path,
   so with the EQ flat and the type OFF it must be the same words as before (v805 measured it: the same level, not the
   same words, as the chip computes the EQ whatever its gains). With Effects off, the mic goes round it as now.
3. **Done in v807** (HARDWARE_FIRMWARE.md {#vc2-mic-settings}; UI_DESIGN_VC2.md, "MIC SETTING"). **The card**: the eight settings, their names, the type's own parameters; kept in the session, read from and written to a
   project's file.

The step goes ahead on the firmware alone (d-42). The mic's path and its sound stay marked as not held to an XT until
recordings through its mic input are made; this is the step they would help most.

## Step 5. Multi Chord Memory {#vc2-feat-chord}

**The XT** (pp. 18, 38). One key plays a chord of up to four notes, a chord for each of the twelve keys, spread in time by the
Grid Resolution on the clock; a hold switch; chords entered from the keyboard with KEEP and STORE.

**What there is.** The Switch and Hold are IDs `0x37` and `0x38`, the grid `0xbd`, the notes `0xc0`…`0x11e`, every
other ID. The switch is read by the part's reset. The page is pointed at from `0x894a3680` (*string*). What turns a key into its chord isn't found.

**The work.** Two versions.
1. **Done in v808** (HARDWARE_FIRMWARE.md {#vc2-chord-memory}). **The player**: read and ported, on the part's clock, which follows the host's transport since v714. Check: seeded
   keys, holds and tempos against rom.4's notes and their times, 0 different.
2. **Done in v809** (HARDWARE_FIRMWARE.md {#vc2-chord-file}; UI_DESIGN_VC2.md, "PLAY"). **The PLAY page's card**: Switch and Hold as host parameters, the grid, twelve chords, and entry from the keyboard.

## Step 6. Your own waves {#vc2-feat-waves}

**The XT** (pp. 34, 35). WAV and AIFF imported into numbers not used, for the Keyboard patches; a browser with preview; copy,
move, exchange, delete. Up to 127 a project.

**What there is.** The VC-2's library is loaded by rom.4's loaders in the interpreter, and a PCM OSC plays it by number. In rom.4 the
names WAVE Copy, Move, Exchange and Delete are at `0x8956f7ec`…`0x8956f814` (*strings*).

**The work.** Two versions: v810 the library, the session and a project; v811 the browser.
1. **Done in v810** (HARDWARE_FIRMWARE.md {#vc2-own-waves}): the library as files, loaded by rom.4, and the four tools; a
   Keyboard patch plays one. **Import** by rom.4's own loader into the part's store, on a control thread, the part made again as it is for another wave set.
   Check: the store after an import against rom.4's, 0 different; a Keyboard patch playing the wave.
2. **Done in v810** ({#vc2-session-waves}). **The session and a project**: which waves a session has; the wave files in a saved project.
3. **Done in v811** ({#vc2-waves-page}). **The browser**: a VC-2 page like the LIBRARY's wave column, with preview and the four tools (d-40).

## Step 7. System settings {#vc2-feat-system}

**The XT** (pp. 37, 38). Master Tune, Master Key Shift, the two-band output EQ with its total gain.

**What there is.** Master Level and Output Gain are parameters. rom.4's effect driver already takes the EQ (IDs `0x67`,
`0x68`, `0x6f`…`0x72`).

**Done in v812** (HARDWARE_FIRMWARE.md {#vc2-system-settings}). **The work.** One version: these eight as host parameters after the last, on the FX page's SYSTEM card and a
SYSTEM EQ card beside it. Check: each against rom.4's
tone generator or driver, 0 different; every session saved before it unchanged. The V-Synth lacks Master Tune and Key Shift
too; the same version can add them there if the user wants.

## Step 8. Program Change, Bank Select and SysEx {#vc2-feat-midi}

**Skipped for now** (the user, 2026-12-24: "for now skip program change and sysex.  Not sure these make sense on a plugin."; d-43).
What follows is kept for if it's taken up again.

**The XT** (pp. 21, 38, 69). A Program Change with its bank picks a patch; SysEx edits it, and Data Transfer sends it.

**What there is.** Program changes reach rom.4's MIDI part, where nothing takes them up. rom.4's address map and its receive are read
and checked (v505), in the tools and not the plugin. System messages are dropped before the part.

**The work.** Two versions.
1. **Program Change and Bank Select** pick a patch of the project browsed, by rom.4's own rule for bank and number; the load on a
   control thread. A receive switch, on as the XT's.
2. **SysEx received**: rom.4's DT1 onto the parameters. Sending patches out is left out (d-41).

Hosts differ: some keep Program Change and SysEx to themselves and never give them to an effect. Reaper is tried first.

## Step 9. The smaller items {#vc2-feat-small}

One version for each kept:
- **Skipped** (d-44): **Talk Switch** (p. 11): the dry mic straight through and the effect silent, one switch in the header.
- **Done in v814** ({#vc2-patch-palette}). **Patch Palette** (pp. 11, 17): favourites, a patch and a mic setting each.
- **Done in v813** ({#vc2-breath}). **Breath** (p. 39): the mic's volume as a controller for the Matrix. As MIDI sent out it needs a MIDI output, which the
  effect doesn't have; inside the plugin it doesn't.
- **Skipped** (d-44): **DIRECT OUT**, the raw mic (p. 13): the host has the dry track already, so not recommended.

## Order and size {#vc2-feat-order}

| Step | Versions, about | Needs |
|---|---|---|
| 1. Carrier input | 1 | d-39 |
| 2. Effect parameters | 1–2 | nothing |
| 3. Saving and managing | 3 | nothing |
| 4. Mic settings | 3 | step 3 for its file |
| 5. Chord memory | 2 | step 3 for its file |
| 6. Your own waves | 2–3 | step 3 |
| 7. System settings | 1 | nothing |
| 8. Program Change, SysEx | skipped for now (d-43) | step 3's project |
| 9. Smaller items | 1 each | the V-Synth's palette |

About 16 to 20 versions. Steps 1 to 3 are the useful first release: Processor patches work, effects can be edited, and the
result can be saved. The counts are estimates: steps 4 and 5 rest on firmware not read yet.

## Decisions {#vc2-feat-decisions}

All decided by the user, 2026-12-23 but where one says otherwise. Each says what was taken, then what wasn't.

- **d-39, where the carrier comes in.** Decided: a sidechain input of its own, the main input staying the mic as now, so no
  session changes. Not taken: the XT's way, left the carrier and right the mic of one stereo input; both, by a switch.
- **d-40, the VC-2's library.** Decided: waves alone, in step 6. Not taken: a whole LIBRARY page.
- **d-41, SysEx.** Decided: receive only; a saved `.p02` carries a patch to the XT. Not taken: sending too; neither.
- **d-42, the XT's recordings.** Decided: no step waits for them, not the recommendation, which was to record before step 4.
  VC2_MODE_PLAN.md's step 5 keeps its runs for whenever the user makes them; until then what they would settle stays
  marked open. Not taken: before step 4; before any of it.
- **d-43, step 8** (2026-12-24). Decided: skipped for now, Program Change, Bank Select and SysEx all; d-41 stands if it's taken
  up again.
- **d-44, step 9** (2026-12-24, the user's "Build breath and patch pallete, skip talk and direct out"). Decided: Breath and the
  Patch Palette; the palette on its own, not waiting for the V-Synth's. Not taken: Talk Switch, DIRECT OUT.

The numbers and branches are the V-Synth plan's d-38: v800 to v849 here, one branch a step.

## Risks {#vc2-feat-risks}

- **A second input bus** can change how a host lists or restores the effect. Its codes stay; saved sessions in Reaper are
  tried before it lands.
- **Step 4 changes the mic's path**, which every VC-2 sound goes through: it is held to today's words with the settings flat.
- **Word 1 of the input frame** is still a stand-in, and stays marked so. If a later recording shows it wrong, step 4's
  mic path changes with it, and VC-2 patches would then sound different.
