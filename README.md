# V-Synth Emu

Trigger warning:  Agentic coding ahead!

What it is - TL;DR:   Two plugins that play sound through the Roland V-Synth XT's own firmware, ported to C++ and checked against that
firmware one routine at a time. They're for people who know the XT and want it in a DAW. They need your own copy of
the XT's firmware, which this project doesn't include.   The VSTi/AUi is the V-Synth portion.  The VST/AU effect is the VC-2 Vocal Designer function.   Possibly the best vocoder I've ever used.    There's an overview of the capabilities below.

Why it is:  I've always loved my V-Synth, but it's early 2000s tech.  Editing samples is painful, the companion software barely works on Windows (and not at all on a modern Mac), and overall the workflow is just clunky.    But - it does that 'thing' that only a V-Synth does.   If you're unfamiliar, go listen to Skinny Puppy's 'The Greater Wrong of the Right' album and listen to all the vocals.  Once you hear it...

Some brief history:
Phase1:
I had to start using AI tools for work.  I decided to throw it what I thought was a really hard project - and something I actually wanted.  A V-Synth in my DAW.  It lends itself well to being a plugin, and the workflow would be so much better.   I tossed the idea into Claude, told it I had a V-Synth to test against  and it built a really nice test framework to do blackbox testing to try to build a new synth that would match the V.  It was awful.

Phase2:
Months later I took another swing at it, this time having it read through any public documentation about the synth.  Manuals, service docs, patents, reviews - everything.  It went through another batch of tests.  It was slightly less awful.

Phase3:
A few more months later, there was a lot of talk about reverse engineering.  I thought 'I actually have a V-Synth..' and fed Claude the firmware, companion software, etc and said 'rewrite everything to work like this'.  I pointed to the Usual Suspects approach, where they built emulators that read from the real system ROMs as an idea.   Suddenly, it looked like it might work.

The result is better than I ever could have hoped.   I've been A/Bing it against my V-Synth and it's indistinguishable!    I even wrote a little companion iPad app to turn it into an external time-trip pad (will post that separately).

This is still a work in progress.  I'm still making tweaks (mostly UI at this point), but functionally it does what I wanted it to do.  

![V-Synth Emu, the instrument](docs/images/V-SynthEmu1_updated.jpg)

The instrument, V-Synth Emu.

![V-Synth Emu VC-2, the effect](docs/images/V-SynthEmu2_updated.jpg)

The effect, V-Synth Emu VC-2.

## What it does

**V-Synth Emu** is an instrument (AU and VST3). It plays a V-Synth XT patch:

- Two oscillators. On PCM an oscillator plays a wave through the XT's VariPhrase encoders and players (SOLO, BACKING,
  ENSEMBLE and LITE), so Pitch, Time and Formant each move on their own. Load... takes a WAV or AIFF file, or a `.w00`
  from an XT project. On ANALOG it plays the XT's analog waveforms (SAW, SQUARE, JUNO, the LA and HQ shapes, NOISE and
  the rest). On EXT IN it plays the track's audio input.
- Two COSM blocks with all sixteen of the XT's types: TVF, Dynamic TVF, Dual Filter, TB Filter, Comb Filter, the two
  Side Band filters, Resonator, Frequency Shifter, Lo-Fi, Compressor, Limiter, Wave Shape, OD/Dist, Amp Simulator and
  Speaker Simulator.
- The AMP, the envelopes, the LFOs, the Matrix's eight controls and the Multi Step Modulator.
- The MFX, chorus and reverb, run on a port of the XT's effect chip with the XT's own effect programs. The Effects
  switch in the header turns them off.
- The arpeggiator, with the XT's Pattern Edit on the PLAY page.
- The Time Trip pad: press it to freeze the wave, circle it to scrub through the wave at the same pitch.
- The WAVE page: the loaded wave drawn large, with its Start Offset, loops and VariPhrase events to drag, Truncate, and
  Save Wave..., which writes the wave as the XT writes one.
- Patches. Browse... opens a `.p00` from a project your XT saved, and the arrows beside it step through that project.
  Save... writes the patch back, or copies the project with it into a new one. INIT is the XT's Initialize Patch.
- MIDI learn on every control: right-click it and choose Learn MIDI CC.
- The keyboard along the bottom plays the synth.

**V-Synth Emu VC-2** is an effect (AU and VST3) that takes MIDI: the VC-2 Vocal Designer card. The voice on the track
shapes the sound and the notes you play set its pitches.

- The VC-2's two zones, each with its oscillators and COSM blocks as above. A PCM oscillator here plays the VC-2's own
  waves, read from the disk image.
- The vocoder, with both of its engines (LEGACY and HIRESO), its formant shift and the consonant detector, on the
  VOCODER page. The page also shows what the plugin hears: the input's level, whether it's voiced, the tracked pitch and
  Auto Note's note.
- The Matrix, the arpeggiator and the effects.
- Browse... opens a `.p02` from a VC-2 project (`.vc2`) your XT saved or a .prj folder (v-synth) or .vc2 (vc-2 mode).

## Improvements

- Wave editor includes functionality from companion v-producer software. Ability to edit event points as well as start/end/loop.  Navigation among events makes editing faster.
- Multi Step Modulator can send MIDI CC as well as the defined list of parameters.  Any learned CC can be controlled here
- Zone editing by simply dragging the colored bar in each zone to set min/max values.
## Install

Download the zip for your platform from the
[releases page](https://github.com/biggator6/vsynth-emu/releases).

**macOS** (11 or later, Apple silicon or Intel): copy `V-Synth Emu.component` and `V-Synth Emu VC-2.component` into
`~/Library/Audio/Plug-Ins/Components`, and the two `.vst3` bundles into `~/Library/Audio/Plug-Ins/VST3`.

**Windows** (64-bit): copy the two `.vst3` folders into `C:\Program Files\Common Files\VST3`. If a host reports a
missing `VCRUNTIME140.dll` or `MSVCP140.dll`, install Microsoft's Visual C++ Redistributable (x64).

The plugins aren't signed with an Apple or Microsoft certificate, so both systems treat a downloaded copy as
untrusted. [PLUGIN_TRUST.md](PLUGIN_TRUST.md) has the steps to clear that, and how to make a host rescan.

### The firmware images

The plugins read three images unpacked from the V-Synth XT's system update, version 2.02 (`V-SynthXT.rom` and
`V-SynthXTDiskImage.bin` in its "Update Files" folder). The unpacker,
[unpack_firmware.py](research/ghidra_scripts/unpack_firmware.py), needs Python 3. Put it in that folder and run:

```
python3 unpack_firmware.py "V-SynthXT.rom" unpacked
python3 unpack_firmware.py "V-SynthXTDiskImage.bin" unpacked
```

That writes `V-SynthXT.rom.0.bin` to `V-SynthXT.rom.4.bin` and `V-SynthXTDiskImage.bin.0.bin` into `unpacked`. The
instrument needs `V-SynthXT.rom.2.bin`. The VC-2 needs that one too, with `V-SynthXT.rom.4.bin` and
`V-SynthXTDiskImage.bin.0.bin` in the same folder. On Windows, keep them in a folder whose path has no accented
letters.

Sound Shaper's templates (the instrument's SHAPER page) are read from `V-SynthXT.rom` itself. Run as above, it is in the
folder over `unpacked`, where the plugin looks; if you move the unpacked files, put it beside them or choose it on the
page.

## First use

Open either plugin in your host, click **ROM...** at the right of the header and choose `V-SynthXT.rom.2.bin`. The
plugin remembers it, and finds rom.4 and the disk image beside it. Until it has the firmware it stays silent.  The factory presets in ROM will load by default.

In the instrument, click **Load...** on OSC 1 and choose a WAV file, then play a key. Turn Time and Formant on OSC 1 and
the pitch stays where it is.  

Put the VC-2 on a track with a voice on it, route MIDI to it, and play notes while the voice sounds.

## Build from source

macOS, with Xcode and CMake 3.22 or later:

```
git clone https://github.com/biggator6/vsynth-emu.git
cd vsynth-emu
git submodule update --init JUCE
cmake -S plugin -B build/plugin -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin -j 8
```

The build copies the AU and VST3 bundles into `~/Library/Audio/Plug-Ins`. On Windows the build uses Visual Studio 2022
with clang-cl; [BUILD_WINDOWS.md](BUILD_WINDOWS.md) has the steps. The tests and the firmware checks that compare each
port with the firmware are described in [ARCHITECTURE.md](ARCHITECTURE.md) and `research/TOOLS.md`.

## Requirements

- Your own V-Synth XT system update 2.02, unpacked as above.
- macOS 11 or later, or 64-bit Windows.
- A host that loads AU or VST3 plugins. For the VC-2, a host that can send MIDI to an effect.

## Not done yet

- The Intel half of the Mac build has only run under Rosetta, not on an Intel Mac.
- The Windows build has been played beside a real XT, but its test programs haven't run on a PC yet.

## License

GPL-3.0, in [LICENSE](LICENSE). JUCE is a submodule under the AGPLv3. The effect chip's port is checked against the ESP
interpreter of The Usual Suspects' gearmulator (GPL-3.0). [NOTICE.md](NOTICE.md) has the credits.

This repository contains no ROM files, firmware, disk image, waves, patches, manuals or any other Roland property. The
plugins are code I wrote from what the firmware does, and they read the firmware from your own copy at run time.
Roland, V-Synth, VariPhrase, COSM and VC-2 are trademarks of Roland Corporation. This project isn't affiliated with
Roland, and Roland doesn't endorse it.
