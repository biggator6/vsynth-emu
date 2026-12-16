# The librarian: the V-Synth Librarian's function in the plugin {#librarian-plan}

Proposed 2026-12-13; its decisions d-16 … d-26 all taken as recommended the same day (the user: "Yes, take them
all"). The user's question (2026-12-13): the Librarian "works as a
librarian, allowing multiple project files to be opened and patches/waves copied between them to make custom projects
from existing patches and waves. What would it take to add this functionality?", then "Yes, write the plan".

The Librarian is Roland's V-Synth Librarian 1.00 (2004, 32-bit Windows), its installer in `Vsynth_Software/Librarian/`
(gitignored) and its manual `V_SynthLibrarianManual.htm` inside `Data1.cab` (read with `7z x` into a scratch folder).
Both are Roland's: read, never committed, their text never copied. What follows is in our words.

## What the Librarian does {#lib-what}

- **A window per project**, any number of them open. A project is the XT's `NAME.prj` folder: up to 512 patches
  (`Patch/NNN name.p00`) and 999 waves (`Wave/NNN name.*`: an XT `.wav`, a `.w00` link to a preset wave, a `.vpw`, an
  `.aif`), and the three `.s00` system files (V-Synth Palette, System, Template), which it keeps as they are.
- **Every slot listed by number**: the patches in one column, the waves in another, an empty number greyed. A wave that
  some patch plays is marked, and so is a preset wave's link. Select a patch and its waves are lit; select a wave and
  the patches that play it are lit. The project's wave size is shown.
- **Edits by drag and drop**, of one file or a selection. Within a project a drag moves and a modified drag copies;
  between projects the reverse. A drop on a number overwrites it; a modified drop inserts there, the numbers after it
  shifting up. A patch dropped on another project takes the waves it plays with it.
- **Rename** a patch or a wave (not a preset wave's link), **Delete** (the number greys), **Select All**, **Undo**.
- **Clean Project**, as the XT's own command, with its two options.
- **Import Wave**: a `.wav`, `.aif`/`.aiff` or `.vpw` into the project.
- **New**, **Open**, **Save** and **Save As** (a new `NAME.prj`). The files are moved to and from the XT over its USB
  storage mode by hand; the Librarian never talks to the XT.

It handles V-Synth projects only, not a V-Card's (VC-1, VC-2).

## What the plugin has already {#lib-have}

- **A project read** (v600, v601; `PluginProject.h`, `PluginPatchFiles.h`): a folder's patches by slot (`projectAt`,
  `slotOfFile`), a wave by its number (`findWave`), a `.w00` followed to its preset wave in the disk image
  (`readVSynthWave`).
- **A patch read** (`XtFiles.h`): its name alone without the firmware, fast enough for 512 (`xtPatchName`); its whole
  store by the firmware's defaults and upgrade (`xtPatchRead`); a zone's OSC's Wave Number (`xtPatchWaveNumber`,
  IDs `0x2be` and `0x2f2`) and the zones it has (`xtPatchZones`).
- **A patch written by rom.2** (v602; `XtFwPatchFile.h`): values set by the firmware's own setters (`xtFwPatchSet`)
  and the file by its own writer (`xtFwPatchFile`), checked to give the disk image's patches back byte for byte. A
  patch's Wave Numbers renumbered, or its name changed (IDs `0x103` … `0x10e`), is this, with no processor needed.
- **Waves copied into a project** (v603, v677; `PluginProjectSave.cpp`): to the slot that already holds the same
  file (`slotHeld`) or the next free one (`nextSlotFile`), the patch's Wave Number following. **Save Project As**
  (v603): a new `NAME.prj` with the `.s00` files, patches and waves.
- **Waves written and imported by rom.2** (v482, v488, v490; `XtFwWaveFile.h`): the store's writer, and a plain
  `.wav` made a LITE wave by the XT's own import loader.
- **A list that scrolls** in D's palette: `FxPanel`'s `Viewport`.

## What the XT has, in rom.2 {#lib-xt}

The names first (`research/V-SYNTH_XT_OM.txt`'s DISK UTILITY pages; their strings found in rom.2 on 2026-12-13):

- **Import Files** (the manual: patches or waves, from preset, internal or card, into unused numbers; a patch whose OSC
  is PCM brings its wave). Its task is `0x8948dff0` (HARDWARE_FIRMWARE.md's `{#wave-import-read}`): the next free
  number, then the loader by the file's extension (wav `0x894939d0`, aif `0x89495580`, vpw `0x89494620`, w00
  `0x89494e00`). Its wave branch is read; its patch branch, how the patch's waves are found, numbered and the patch's
  Wave Numbers set, is not. The screen's title "DISK Import Files" is loaded at `0x89396488`, `0x893964f8` and
  `0x89397586`.
- **Clean Project** (the manual: deletes files the XT can't use and waves no patch plays, and closes up the
  numbering; its options "keep unused user waves" and "keep patch numbering"; patches 493–512, Rhythm mode's, never
  renumbered). Its title "DISK Clean Project" is loaded at `0x89392d46` and `0x89393004`, the two options' names at
  `0x89392e5e` and `0x89392e74`. Its EXECUTE's task is not read yet.
- **A project's load** (`0x89496e30`) calls the same four loaders by extension, so a `.vpw` or a plain `.aif` or `.wav`
  in a project's Wave folder may load as it is. PluginProjectSave's report says the XT must import a plain WAV
  itself (v603); one of them is wrong, and step 4 settles which.

PATCH Copy (the manual's) copies parts of one patch into another; it isn't a librarian's operation and isn't part.

## The model {#lib-model}

A project as the plugin holds it to edit, no UI. Its row in `design/shape.json` before its first code (a project is
one of a kind, its slots many: their count, a patch slot's and a wave slot's members).

- **Its slots**: each patch number, empty or its file, name and (read when first needed) its store; each wave number,
  empty or its file, name, kind (an XT wave, a link, a `.vpw`, plain audio) and size; the `.s00` files.
- **Its references**: for each patch, every zone it has and each OSC there whose type is PCM, the wave number it plays;
  and the other way, each wave's patches. What counts as played is Clean Project's own rule once step 3 reads it.
- **Its edits**, each an operation on the model: move, copy, insert (shifting the numbers after it), overwrite,
  delete, rename, import a wave; within a project or from another. A wave renumbered rewrites every patch that plays
  it (`xtFwPatchSet`, then `xtFwPatchFile`). A patch from another project brings its waves by the rule d-17 chooses.
  Each edit keeps the state before it, for Undo.
- **Its save**: a file no edit touched copied as it is; a patch an edit touched written by rom.2's writer; Save As a
  new folder. A save writes the whole project beside the old one and swaps them only once all of it is written, so a
  failed save leaves the old one whole.

## The steps {#lib-steps}

Numbered in the V-Synth files' block, v604 … v649 (d-20), each a version as CLAUDE.md's "Each version" says: one part
whole, its harness at 0 different, its plants, the per-file runs, verify.sh, its facts once. The check projects are
the ones beside the ROM (`analysis/projects/Emu_test.prj`, 263 patches, 88 waves) and, where present, the user's
(`Internal.prj`: 512 and 224 links; `Altered StatesXT.prj`: 50 and 45; `Vsynth_Software/1stchoice`: 502 and 250
`.vpw`), and the factory project the plugin writes from the disk image.

1. **The model, read only** (v604). **Done in v604** (2026-12-13; HARDWARE_FIRMWARE.md `{#project-model}`): 0
   patches different on the image's Internal.prj and Emu_test.prj, and on the user's own three; 512 patches'
   references in 1.83 s, their files and names in 0.09 s. Its record types are in `design/shape.json`'s values,
   the project being one of a kind. A project read into slots and references, with its size. Check: each patch's
   references against rom.2's own read of the patch (the store `xtFwPatchStore` gives) on every patch of the check
   projects, 0 different; the time to read 512 patches measured (the store read once, then kept).
2. **A patch brought in from another project, by rom.2's Import Files** (v605, v606). **Done in v605** (2026-12-14;
   HARDWARE_FIRMWARE.md `{#import-files}`), in one version: the patch import is a task of its own (`0x8948e330`,
   not a branch of `0x8948dff0`), its routines run in the interpreter (`XtFwImport`) and the plan made from them
   (`XtProjectImport`); every import line 0, the refusals as the task's. It marks all 16 zones, so the model's
   references do too. The patch branch of `0x8948dff0`
   read (Ghidra in the main checkout), then run in the interpreter with its file calls hooked, as the wave import's
   harness does. Check: for patches of each check project brought into each other, rom.2's result (the patch's new
   number, its waves' numbers, a wave already there reused or not, its Wave Numbers set) against the model's, 0
   different. The model's cross-project copy then follows rom.2's rule (d-17).
3. **Clean Project, by rom.2** (v606, v607: the numbers one earlier than first planned, as step 2 took one). **Its rule done in v606** (2026-12-14; HARDWARE_FIRMWARE.md `{#clean-project}`): the task (`0x8948de90`, found from the screen's EXECUTE at `0x89392fb0`) runs its clean `0x89480a20` whole in the interpreter (`XtFwClean`) on the project's bank, the plan made from it (`XtProjectClean`); every clean line 0 on both check projects, with gaps and without, at all four settings. **Its files done in v607** (2026-12-14; HARDWARE_FIRMWARE.md `{#clean-files}`): the folder emptied and saved again by rom.2's save, each part run in the interpreter (`XtFwSave`): the plan's patch files (names and bytes), wave files' names and the three `.s00` files 0 different on both check projects, and 12 names at the rules' edges; a file's number with a ' ' or a '_' after it, as rom.2's load reads it; a link's record named by its link, not its file; a wave's bytes copied, as "Its save" says. Its EXECUTE's task found from the screen's code at `0x89392d46` and read,
   then run in the interpreter on each check project with each of the four settings of its two options. Check: the
   files left, their numbers and each renumbered patch's bytes against the model's clean, 0 different; Rhythm mode's
   493–512 kept.
4. **The Librarian's own edits, Import Wave, Undo and Save** (v608 … v610: v608 the load, v609 the edits, their undo and the
   save, v610 Import Wave and d-24). **Its load done in v608** (2026-12-14; HARDWARE_FIRMWARE.md `{#project-load}`):
   rom.2's project load (its three folder walks, its sorted folder list) run in the interpreter (`XtFwLoad`), what
   the XT then holds read back by rom.2's save, every count 0 against the model on both check projects as they are
   and renamed at the load's rules' edges; the model's order at a number, a loaded name and a short `.w00` made the
   load's. Emu_test.prj as it is in the folder is refused by the XT's load, at its first empty iCloud copy, as the
   model now says (`xtProjectLoadRefused`): the harness below loads each saved project with this. **The edits and the
   save done in v609** (2026-12-15; HARDWARE_FIRMWARE.md `{#project-edits}`), after the user deleted Emu_test.prj's
   nine empty copies (it now loads: 263 patch files, 79 waves): `XtProjectEdit` (put over or before, move or copy;
   bring from another project; remove; rename; undo of each edit) and `XtProjectSave` (Save As, Save), judged as below
   by an oracle kept apart, at seeds 609 and 1215 on both check projects as they are and renamed, every count 0, each
   saved project loaded by rom.2 0 unlike; d-27 and d-28 proposed. **Import Wave and d-24 done in v610** (2026-12-15;
   HARDWARE_FIRMWARE.md `{#import-wave}`): a `.wav`, `.aif`/`.aiff` or `.vpw` put as it is where its loader takes it,
   each test file's verdict and wave rom.2's own, and an import row among the edits. Move, copy, insert,
   overwrite, delete and rename, within a project and between two, that no XT routine does. Their check (d-18): a harness of seeded random
   edit sequences on the check projects, after each one every patch still there playing, OSC for OSC, the same wave
   bytes it played before, every number in range and no two files at one, the files no edit touched byte for byte as
   they were, and each saved project loaded by rom.2's project load in the interpreter, every loader answering 1. The
   same harness settles whether the XT loads a plain `.wav` or `.aif` in a Wave folder as it is (d-24). Then the
   user loads a saved project on the XT.
5. **The LIBRARY page** (v611 … v613): its section in `research/UI_DESIGN.md` written from d-16, d-19, d-21 … d-23 and
   d-25 first, then built by its rules, in D's palette. Check: `VSynthEmuEditorTest` on the page (each drag, drop,
   modifier, highlight and menu reaching the model's operation; a patch played on a double-click; an empty slot
   greyed), its `editor-lib-` plants, and `editor-frame-bench` on two 512-row lists.
   **Its first part done in v611** (2026-12-15; research/UI_DESIGN.md `{#library-page}`, HARDWARE_FIRMWARE.md
   `{#library-page}`): the page in the instrument, two panes by index, each a project opened off the message thread
   and listed as every number of its two columns with the Librarian's marks, selection with its partners lit, a
   double-click playing a patch, each pane's folder in the session.
   **Its second part done in v612** (2026-12-15; HARDWARE_FIRMWARE.md `{#library-edits}`): drag and drop by d-22
   within a pane and between them, asking before a file is replaced, inserting between rows; Rename by Return or the
   row's menu, Delete, Undo (its button and Cmd-Z), Select All; the model's edits of several files at once, each one
   edit for Undo, checked against the oracle in xt_files; a patch edited since its project was read said, not played.
   **Its last part done in v613** (2026-12-16; HARDWARE_FIRMWARE.md `{#library-file}`): the tool line's New, Open…,
   Save, Save As…, Clean… and Import Wave… (several at once, one edit), the unsaved mark, a question before edits are
   dropped, the patch played followed by its file's identity through a Save, the projects kept by the processor;
   Clean Project as one edit of the model, against rom.2's save after its own clean in xt_files, which also found
   that rom.2's load sets a patch's state to 0. Step 5 is done but its frame bench.
   [deferred] `editor-frame-bench` on two 512-row lists. The project has no frame bench yet; one for every page gets
   its own version.
6. **The merge into vc2-mode**: the whole tone list, the VC-2 lists the changes reach, `verify.sh --full`; landed and
   pushed on the user's word.
   **Merged 2026-12-16** (the user's "Yes, run and merge"; notes.txt, v613's entry): a fast-forward of vc2-mode from
   d2ab721, after the whole tone list (1200 caught) and the VC-2 lists the changes reach, whole (`--patch` 59,
   `--waves` 198, `--sets` 1052 caught), none missed. `verify.sh --full` is left for the push (the user's "Yes,
   both"), which waits for the user's word.

About 7 to 10 versions in all. Steps 2 and 3 depend on how much of the firmware's work area a harness has to load
before the routines run; if a whole project's load can't run, the routine's rule is ported and checked case by case
against it instead.

## The page {#lib-page}

Its outline decided with d-16, d-19, d-21 … d-23 and d-25; step 5 writes its section in `research/UI_DESIGN.md` from
this. A seventh page after WAVE, in the instrument only: the drawing under the page bar (1200 × 628).

- **Panes**: the page split into equal panes (d-21), each a project and each the same: a title line (the project's
  name, a mark while it has unsaved edits, its wave size) with New, Open…, Save, Save As…, Clean…, Import Wave… and
  Undo; under it the patch column and the wave column, each row its number and name, an empty number muted.
- **Marks**: a wave some patch plays marked in the accent, a preset link marked as the XT marks one; the selection's
  partners lit in the other column, as the Librarian lights them.
- **Selecting**: a click, Shift for a run, Cmd for one more.
- **Drag and drop** (d-22): within a pane a drag moves and Option copies; between panes a drag copies and Option
  moves. A drop on a row overwrites it (asking first when the row holds a file); a drop between rows inserts.
- **Playing** (d-23): a double-click on a patch plays it, and the patch box then browses that project, so ◀ and ▶
  walk it. Rename is by Return or the row's menu.
- **Scrolling** (d-19): each column scrolls, as the FX page's list does; nothing else on the page moves.
- **The patch played**: an edit that moves or deletes its file moves the patch box with it, or leaves it a patch with
  no file, as a patch from outside a project is.

## Decisions {#lib-decisions}

All eleven decided as recommended (the user's answer, 2026-12-13: "Yes, take them all"). Each says what was taken,
then what wasn't, so either can be told apart later.

- **d-16, where it lives.** Decided: a LIBRARY page in the instrument's editor, so a patch plays as it is arranged.
  Not taken: its own app, built beside the plugin from the same files.
- **d-17, the waves of a patch brought in.** Decided: as rom.2's Import Files numbers them, what the XT does itself.
  Not taken: as the Librarian does, learnt from captures of it run on Windows.
- **d-18, the check of the Librarian's own edits.** Decided: the same-waves harness, rom.2's project load of each saved
  project, and one project loaded on the XT. Not taken: captures of the Librarian's saved folders, byte for byte.
- **d-19, the scrolling.** Decided: the page's columns scroll, a second exception to "pages don't scroll" (512 and 999
  rows can't fit). Not taken: pages of 32 rows with arrows.
- **d-20, the numbers and the branch.** Decided: v604 … v649, the V-Synth files' block, on a branch `claude/librarian`
  cut from vc2-mode, merged when done. Not taken: the plugin side's next, v701 on, on vc2-mode itself.
- **d-21, how many projects at once.** Decided: two panes (a copy needs two, and the page has room for two columns
  each). Not taken: any number, in tabs over one pane.
- **d-22, the keys.** Decided: the Mac's way, Option to copy and a drop between rows to insert. Not taken: the
  Librarian's, Ctrl and Alt as its manual gives them.
- **d-23, a double-click.** Decided: it plays the patch. Not taken: it renames it, as in the Librarian.
- **d-24, a plain `.wav` or `.aif` imported.** Decided: copied in as it is if rom.2's project load takes it, as the
  Librarian does, which step 4 settles; otherwise made a LITE wave by the XT's import loader first.
  Settled in v610 (`{#import-wave}`): rom.2's project load takes a plain `.wav`, `.aif` or a `.vpw` by the same
  loader its Import Files uses, and holds the wave Import Files makes of it byte for byte, so each is copied in as
  it is; a file the loader refuses is refused, as one would end the XT's load of the project.
- **d-25, the factory project.** Decided: opened read only, saved with Save As alone (the plugin writes it from the
  disk image and would write it again). Not taken: saved over like any other.
- **d-26, the VC-2.** Decided: none for now, as the Librarian has none. Not taken: a VC-2 librarian in the effect build
  afterwards, for `.vc2` projects.

Open, proposed in v609 (2026-12-15), each built as recommended until the user's word, so the check has something to
hold:

- **d-27, a file the XT never loads.** Of two files at one number the XT's load takes the first in its list's order
  and never the other (v608). Once an edit changes what that number holds, the other could load in its place. Proposed:
  that edit puts a `_` before the other's name, so it has no number and the XT never loads it, and Clean Project would
  delete it; a project no edit touched there keeps it as it was. Not taken: the other file deleted by that edit; or
  shown in the page as a file of its own to move, which no XT screen offers.
- **d-28, the project as it was before a Save.** Save writes the whole project beside the folder and swaps it in
  (Risks). Proposed: the folder as it was is kept beside it as `<name>.before`, an earlier one replaced, so one Save can
  be taken back by hand. A Save or Save As writes into `<name>.saving` first, and clears one a stopped save left there
  (v609 does so; a folder the user named so would go too). Not taken: the old folder deleted once the new one is in its place; or moved to the Trash,
  which a JUCE-free model can't reach (the page could, in step 5).
- **d-29, a wave the XT's loader refuses, in a saved project** (taken, the user, 2026-12-15: "Convert it"). A float,
  12-bit or 3-channel WAV the plugin plays (v610: its loader refuses it, and a refusal ends the XT's load of the
  project) is written from what the plugin plays: its first two channels as the plugin imports them, 16-bit 44.1 kHz
  PCM, then as d-30 says; the save's report names it as converted. Not taken: refuse the save; or copy it and warn.
- **d-30, what a saved project's wave from outside is** (taken, the user, 2026-12-15: "As Save Wave… does"). The XT's
  own file of it, written by `xtFwWaveFile` with the session's encode, cut, loops and events, so the XT plays what the
  plugin plays (a plain file Auto plays SOLO, BACKING or ENSEMBLE, which the XT's import would make LITE). A link, or a
  V-Synth wave played as its file holds it, is copied byte for byte. Not taken: copy the file as it is, which the XT
  loads as its own Import makes it (v610's d-24).

## Risks {#lib-risks}

- Import Files' patch branch and Clean Project's task are unread; either may need more of the work area than a
  harness has loaded so far.
- d-24's answer may change what PluginProjectSave's report says about plain WAVs (v603). (v610: it does. The XT loads a plain file
  as its Import makes it, so nothing is left to import; and a file its loader refuses, which the save copies as it
  is, ends the XT's load of the saved project [gap], proposed as v703.) **Done in v703** (2026-12-15, d-29 and d-30;
  HARDWARE_FIRMWARE.md `{#project-save-played}`): a wave from outside a saved project is written by the XT's own
  routines as the plugin plays it, converted first where its loader refuses the file; a link or a V-Synth wave played
  as its file is copied as it is.
- Reading 512 stores through the interpreter may be slow; step 1 measures it before the page depends on it.
- A save writes over the user's project folder: written beside it and swapped whole, never edited in place.
