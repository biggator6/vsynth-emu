# V-Synth Emu

Two plugins that play sound through ports of the Roland V-Synth XT's own firmware:

- **V-Synth Emu**, an instrument: the V-Synth XT's synth, with its VariPhrase players, oscillators, COSM filters,
  envelopes, LFOs and effects.
- **V-Synth Emu VC-2**, an effect: the VC-2 Vocal Designer card. Put it on a track with a voice and play it with MIDI.

## This release contains no Roland property

There are no ROM files in this release, and no firmware, disk image, waves, patches, manuals or any other Roland
property. The plugins are code I wrote from what the firmware does. They read the firmware from your own copy of it,
at run time, and stay silent until they have it. I can't supply the images.

Roland, V-Synth, VariPhrase, COSM and VC-2 are trademarks of Roland Corporation. This project isn't affiliated with
Roland, and Roland doesn't endorse it.

## What's new in 0.1.9

This release adds much of what the VC-2 was still missing from the card. The instrument is as it was in 0.1.8.

- Processor patches play. These patches take an outside sound in place of the synth, and the plugin was silent on
  them. The VC-2 now has a second input, Carrier: route a track to the plugin's sidechain and the voice shapes that
  sound, with no key held.
- Effect settings. The FX page has the settings of each MFX, chorus and reverb type. Changing a Type now sets that
  type's own values, as the XT does. Before, it kept the last type's numbers, on the effects and on the COSM blocks.
- Saving. Save... in the patch box names and saves a patch, or saves a whole project as a `.vc2` folder. The same menu
  has Compare, Delete, and the XT's copy of the controller settings to a range of patches.
- Mic settings. The MIC SETTING card on the VOCODER page has the XT's eight, each with Pre Gain, Mic Level, a
  three-band EQ and a compressor, limiter or noise suppressor.
- With the Effects on, the voice now goes through the effect chip on its way to the vocoder, as on the XT. It arrives
  3.8 ms later than it did, and sessions you saved with an earlier version have this too. With the Effects off the
  voice goes straight in as before, and the mic settings aren't heard.
- Chord Memory. The card on the PLAY page keeps a chord of up to four notes for each of the twelve keys, and one key
  plays the chord. Drag the notes, or play a chord and press Store.
- Your own waves. The WAVES page lists the session's 127 Wave Numbers. You can import WAV, AIFF and .vpw files, preview,
  copy, move, exchange and delete them, and a project you save takes your waves with it. An imported wave is silent
  while an OSC's Loop and Vari switches are both off. The XT's firmware does the same.
- Master Tune, Master Key Shift and the output EQ are on the FX page and can be automated.
- Breath. The level of your voice can drive any Matrix destination. Choose a controller number for Breath on the
  MODULATION page, then use BREATH as a source.
- Patch Palette. The Palette button holds 64 favourites in eight banks, each calling a patch and a mic setting.

## What's new in 0.1.8

This release adds much of what the instrument was still missing from the XT.

- Sampling. The new SAMPLING page records what the plugin plays, effects included (the XT's RESAMPL), or the plugin's
  audio input, up to five minutes in stereo. A take can start by hand, on the host's transport or a MIDI start, at a
  level or on a note, and keep up to a second from before the trigger. The XT's compressor, limiter and noise
  suppressor, its metronome and count-in, and its eight sampling templates are there too. OK saves the take as a wave
  in a folder you choose and loads it on an OSC.
- Sample editing. The WAVE page has the XT's Cut, Copy, Paste, Insert, Clear, Normalize, Reverse, Trim, LR-Mix, Zero
  Insert and Region, with Undo. Each edit makes a new file, so the wave you started from is never changed. Adjust,
  Zero Cross and Length Lock help place the points, and the wave's tempo can be set from its loop. An edited wave
  plays as LITE, as on the XT.
- Rhythm mode. PATCH and RHYTHM in the patch box switch between patches and a project's four Rhythm Kits, R01 to R04.
  The ZONES page becomes the kit's 61 keys, with a level, pan and three sends for each. Kits can be edited, named,
  copied, initialized, saved and deleted.
- Sound Shaper. The SHAPER page has the XT's 84 templates in 17 groups, each with its own switches, knobs, effects and
  Virtual Pad. The templates are in `V-SynthXT.rom`, the update file you unpacked. The plugin looks for it beside
  `V-SynthXT.rom.2.bin` and in the folder above, and the page lets you choose it if it's somewhere else.
- Copy, Randomize and Compare. Copy... in the menu under the patch's name copies a zone, OSC, COSM, effect or other
  part from another patch or from elsewhere in the same one. Randomize... moves the parts you choose towards a factory
  patch picked at random, by an amount you set, and Back undoes it. The XT has no Randomize. Compare, beside the patch
  arrows, plays the saved patch until you press it again.
- Categories. A patch can be given one of the XT's sixteen categories, and the patch menu, the arrows and the LIBRARY
  page can show one category alone.
- Arpeggio recording. REAL REC and STEP REC on the PLAY page record a pattern from the keys, over a metronome or a step
  at a time.
- The Multi Step Modulator has a MENU: Reset, Invert, Reverse, Shift, the XT's sixteen presets, Copy Graph, and Hand
  Draw, which draws across the bars in one stroke.
- The LIBRARY page has Exchange, which swaps two patches or two waves. The WAVE page has Original Key, Fine Tune and
  Backward Loop Mode, and a wave you save keeps the key, tempo and loop it's played with.
- In both plugins the window goes from 75% to 200% and opens at the size you left it. The View button has the sizes and
  three skins: Dark, Light and High contrast.
- Some patches play a little differently, as they do on the XT. The Multi Step Modulator keeps running through a note's
  release, LEGATO playback picks the note the XT picks, and a key pressed twice needs two releases.
- Fixed: reopening a session gave the waves in the other zones the original key, tempo and loop of the zone on the
  panel. Each zone now keeps its own.

## What's new in 0.1.7

- The instrument's Clock Source starts on HOST, so a new instance plays at the host's tempo. If the host sends no
  tempo, the Patch Tempo sets it, as on INTERNAL. A session saved on INTERNAL still opens on INTERNAL, and loading a
  patch doesn't change the setting.
- On HOST, the Tempo box in the header shows the tempo the host is sending and follows it as it changes. On INTERNAL,
  or when the host sends none, it shows the Patch Tempo as before.
- The VC-2 follows the host's tempo too. Its Clock Source starts on MIDI, which in the plugin is the host's clock, so
  effect and envelope times set to a note value keep time with the session, and its Tempo box shows the host's tempo.
  A session saved on INT opens on INT. It's the one VC-2 setting whose default differs from the card's.
- Moving a VC-2 parameter no longer cuts off the notes you're holding. The plugin used to send the whole patch again
  on every move. Now it sends the one edit, as the XT does, and a held note stops only where it stops on the XT: on an
  OSC's Type, Analog Waveform, Wave Number, Robot Voice Sw or Vari Sw, and on Vocoder Sw or Modulator Key Mode.
- Loading a VC-2 patch now sets the clock to that patch's Patch Tempo. Before, the clock stayed at 120, whatever the
  patch held.
- The VC-2 draws COSM 2 faint wherever it appears. The card's firmware plays COSM 1 alone, so nothing on COSM 2 is
  heard. Its controls still work, and automation and saved sessions keep their values.
- The header shows the release's version, 0.1.7, where it used to show the commit the build came from. A build made
  from the source still shows its commit.

## What's new in 0.1.6

- The instrument has a LIBRARY page, after WAVE, that does what Roland's V-Synth Librarian did on a computer. It has
  two panes, and each opens a project and lists its patches (001 to 512) beside its waves (001 to 999). Select a patch
  and the waves it plays light up in the other column; select a wave and the patches that play it light up.
  Double-click a patch to play it.
- You can rearrange a project on the LIBRARY page. Drag patches or waves to move them, or hold Option to copy. Drag
  them to the other pane to copy them into that project, and a patch takes the waves it plays along with it. Rename
  and Delete are on a row's right-click menu, and Undo (or Cmd-Z) takes back the last edit. Import Wave... adds WAV,
  AIFF and .vpw files at the next free numbers, and Clean... tidies a project with the XT's own two options.
  Nothing reaches the project's folder until you press Save, which keeps the folder as it was beside it as
  NAME.prj.before. Save As... writes a new project, and New starts an empty one. The factory project is read only,
  but Save As... can copy it. Unsaved edits outlast the editor's window but not the plugin, so save before you close
  the session.
- Saving a patch into a project, or a project with Save Project As..., now writes each wave from outside the project
  as the XT's own wave file, as the plugin plays it. Before, a plain WAV was copied in as it was, and a float or
  12-bit file could stop the XT from loading the whole project.
- The VC-2's PCM display shows the wave's name and picture. It used to say they were waiting for the wave library,
  even on the factory patches.
- A MIDI controller learnt to Start Offset now sweeps the wave the OSC plays, from its first frame to its last.
  Before, it swept the parameter's whole range, and on a short wave most of the knob's travel was past the end.
- The Time Trip pad shows where the finger is when MIDI moves it, as it does for the mouse.
- Editing on the WAVE page is faster when you make several edits in a row. Each edit used to wait for the encode of
  the one before it to finish. Now a new edit stops the encode it replaces, so four event edits in a row take about
  as long as one.

## What's new in 0.1.5

- The instrument draws its Structure Type beside the Structure selector on the path strip, as the XT's PATCH Edit
  screen does: OSC 1's line above OSC 2's, joined into MOD and on to AMP, each block in its own colour and in the order
  it runs. Change the Type and the drawing changes with it. The VC-2 has no drawing, as its tone runs in the same order
  whatever the Type.
- The WAVE page has a Preview button, left of Prev Event, like PREVIEW on the XT when you edit a sample's events. It
  plays the wave from the event cursor up to the next event and stops there, so you can hear the step you are about to
  edit. Press it again to stop early. While it plays, the button is lit and the Playing line follows it. It plays the
  recording itself, so the patch's pitch and envelopes don't apply. Like the other event buttons, it's greyed on a
  wave with no events.

## What's new in 0.1.4

- The instrument's zones 2 to 16 can be edited, as well as zone 1. The ZONE selector at the right end of the page bar
  steps through them, and a click on a zone's cell on the ZONES page goes straight to it. As on the XT's panel, the
  knobs then show and change that zone. A patch opens on its own Current Zone, a save keeps what you changed in every
  zone, and a save into a project takes each zone's waves along.
- A zone's Range Upper can be typed. Double-click its bar on the ZONES page, type the key number and press Return.
- Effects are on by default in both plugins. A session saved with them off still opens with them off.
- Start Offset on the WAVE page has a coarse and a fine knob. Coarse covers the part of the wave on screen, fine moves
  one frame per pixel, and a double-click on either lets you type the value.
- Zooming in on the WAVE page keeps its points in view. The wheel zooms around the handle under the mouse, and a point
  that falls outside the view is marked at the edge of its row; click the mark to bring it back.
- NEXT NOTE on the WAVE page says which step the next note plays in STEP mode ("Plays step 4 of 12"). Its buttons go
  to the first step, the one before, the one after, or the step holding the event you are editing, so you no longer
  cycle through every step to hear that one again. In EVENT mode it names the key that plays the step.
- Each Multi Step Modulator track can drive a MIDI CC (CC 1 to 127) in place of its destination. MIDI-learn any
  parameter to that CC and the track moves it, all inside the plugin, with nothing sent out. The XT has no such
  destination, so this setting is kept with the session and not in the patch.
- The COSM display in both plugins draws resonance as a peak at the cutoff, rising as the resonance goes up. It used
  to flatten the curve instead. Filters with no resonance control (Comb Filter, 1st Side Band, Resonator, Lo-Fi) draw
  no peak, and the 2nd Side Band's peak follows its Q. This changes the display only; the sound is as it was.

## What's new in 0.1.3

- A patch saved in a project takes its waves with it. Save and Save As... in a project's Patch folder now put each
  OSC's wave in the project too: a wave from outside is copied in at the next free slot, and the patch names the wave
  it plays now. Before, a patch whose wave you had changed came back with the wave it started with. A plain WAV that a
  save put in a project loads with the patch as well, where it used to come back as "no wave".
- Save Wave... in a project offers the next free slot. It used to offer the original's slot, so a patch could find
  the unedited wave first. After a save the OSC plays the saved file, so a patch saved next names the edited wave.
- The instrument does less on the audio thread. Reading its controls each block no longer allocates memory (about an
  eighth of the time it took), and neither does playing a file before the firmware is loaded. The sound is the same.

## What's new in 0.1.2

- The factory patches are there from the start. When the disk image is beside the firmware, the first time either
  plugin opens the firmware it copies the XT's factory bank out of the image into its settings folder: Internal.prj
  for the instrument (512 patches), Internal.vc2 for the VC-2 (128 patches). Until you open a patch of your own, the
  patch box lists that bank, and its next arrow loads patch 001. Choosing ROM... with no patch loaded plays 001, as the
  XT does after a factory reset.
- Each block has its own colour. OSC 1, OSC 2, MOD, COSM 1, COSM 2 and AMP each have one, and what belongs to a block
  is drawn in it: its rack panel, its lower panel, its envelope tiles and its controls on the Time Trip column. The
  VC-2's blocks have the same colours.
- The instrument's WAVE page says more about event edits. On a wave with no events, such as a LITE wave, the event
  buttons are greyed and the wave's line says so. The status line says what came of each edit ("Event added at
  1.250 s") or why the XT refused it. A click on an event's marker moves the cursor to that event.

## What's new in 0.1.1

- The VC-2 finds its waves beside any copy of the firmware you give it. In 0.1.0 it looked for the disk image only
  beside the first copy of rom.4 it found. If that copy was in the plugin's own settings folder, with no disk image
  there, the VC-2 had no waves, even after you chose a rom.2 that had all three images beside it.
- The instrument's WAVE page shows an event edit as soon as you make it. Add draws a grey marker at the cursor, and
  Delete removes the event's marker. When the encode finishes, an added event the XT accepts turns white. If the XT
  refuses an edit, the marker goes back to how it was and the status line says why.

## What you need

The three images unpacked from the V-Synth XT's system update, version 2.02 (`V-SynthXT.rom` and
`V-SynthXTDiskImage.bin` in its "Update Files" folder). The unpacker is in the source,
`research/ghidra_scripts/unpack_firmware.py`, and needs Python 3:

```
python3 unpack_firmware.py "V-SynthXT.rom" unpacked
python3 unpack_firmware.py "V-SynthXTDiskImage.bin" unpacked
```

It writes `V-SynthXT.rom.0.bin` to `V-SynthXT.rom.4.bin` and `V-SynthXTDiskImage.bin.0.bin` into `unpacked`. The
instrument needs `V-SynthXT.rom.2.bin`. The VC-2 needs that one too, with `V-SynthXT.rom.4.bin` and
`V-SynthXTDiskImage.bin.0.bin` in the same folder. Sound Shaper also reads `V-SynthXT.rom` itself, so keep that file.

## Installing

**macOS** (11 or later, Apple silicon or Intel): copy `V-Synth Emu.component` and `V-Synth Emu VC-2.component` into
`~/Library/Audio/Plug-Ins/Components`, and the two `.vst3` bundles into `~/Library/Audio/Plug-Ins/VST3`.

**Windows** (64-bit): copy the two `.vst3` folders into `C:\Program Files\Common Files\VST3`. A host that reports a
missing `VCRUNTIME140.dll` or `MSVCP140.dll` needs Microsoft's Visual C++ Redistributable (x64). Keep the images in a
folder whose path has no accented letters: the plugin opens them through the C library, which reads such a path wrong
on Windows.

The plugins aren't signed with an Apple or Microsoft certificate, so macOS and Windows treat a downloaded copy as
untrusted. [PLUGIN_TRUST.md](https://github.com/biggator6/vsynth-emu/blob/master/PLUGIN_TRUST.md) has the steps to
clear that, and how to make a host rescan.

Open the plugin in your host, click **ROM...** in the editor's header and choose `V-SynthXT.rom.2.bin`. The plugin
remembers it, and finds rom.4 and the disk image beside it.

## How far it's been tested

I build and test on an Apple silicon Mac. There the ports are checked against the firmware itself, run in an SH-4
interpreter, and the effect chip against recordings from my own XT. The Intel half of the Mac build has run only
under Rosetta. The Windows build is made on GitHub's Windows machines, and I've played it on a PC beside my XT: I
couldn't tell them apart.

## Licence and source

GPL-3.0 ([LICENSE](https://github.com/biggator6/vsynth-emu/blob/master/LICENSE)). The source is at
https://github.com/biggator6/vsynth-emu, with JUCE as a submodule under the AGPLv3. The effect chip's port is checked
against the ESP interpreter of The Usual Suspects' gearmulator (GPL-3.0).
[NOTICE.md](https://github.com/biggator6/vsynth-emu/blob/master/NOTICE.md) has the credits.
