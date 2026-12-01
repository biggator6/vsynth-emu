# Building V-Synth Emu on Windows (VST3)

V-Synth Emu is developed and tested on macOS. v493 made the code and the build portable to Windows: the integer
widths that differ there, the build's copy into the system's VST3 folder, the compiler, and the tests' use of the
environment. GitHub's Windows machines build it (below), and its VST3 has been played on a PC beside the real XT
(2026-12-01: "indistinguishable"). The test programs haven't run on a PC yet, and a build on your own PC is the
first by these steps: if it fails, keep the first error and the line before it.

This builds the two VST3s, the instrument "V-Synth Emu" and the effect "V-Synth Emu VC-2" ("V-Synth Emu FX" before v650), and the test programs, which
you can run against your images and compare with the Mac's results at the end of this page. From v499 the instrument
plays the V-Synth and the effect the VC-2, one mode each; the VC-2 needs rom.4 and the disk image beside rom.2.

## Built on GitHub

GitHub can build the same, with no Visual Studio on your PC (v494). The workflow
`.github/workflows/windows-vst3.yml` runs this page's steps 1, 2, 3, 5 and 6 and 8's build on one of GitHub's Windows
machines, with Visual Studio 2022. It runs on each push to `master` that changes `plugin/`, JUCE or the workflow, and by hand from the
repository's Actions tab ("Windows VST3", then "Run workflow"). A run takes about 18 minutes; the first to build was
46293509627 (v497, 2026-11-29). Its last step lists each file it kept with its size. A release
(`.github/workflows/release.yml`, v651) runs the same build and puts its VST3s in the release's Windows zip.

Each run's page keeps two artifacts for 14 days, each a zip:

- `V-Synth-Emu-VST3-Windows`: the folders `V-Synth Emu.vst3` and `V-Synth Emu VC-2.vst3`, and `BUILT_FROM.txt`, the
  commit they were built from.
- `V-Synth-Emu-tests-Windows`: the test programs of step 8.

Before unzipping, right-click the zip, choose Properties and tick Unblock, or Windows marks every file inside as
downloaded. Then copy the two `.vst3` folders as step 6 says, and choose the images as step 7 says. If the host
reports a missing `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll` or `MSVCP140.dll`, install Microsoft's Visual C++
Redistributable (x64).

The test programs run as step 8 says, from a clone of the repository, as they read `analysis\test_files\raw\` by its
relative path. Unzip them into the clone's `build\plugin\Release\`, and step 8's commands run as written.

What GitHub doesn't do:

- It runs no test. The tests need rom.2, rom.4 and the disk image, which are Roland's and never go on GitHub, not even
  as a secret. The build reads none of them, and the plugin holds none: it reads the images at run time.
- It doesn't sign the plugins, which are as unsigned as your own build's (`PLUGIN_TRUST.md`).
- The repository is public, so anyone signed in to GitHub can download a run's artifacts until they expire.

## What you need

- Windows 10 or 11, 64-bit.
- Visual Studio 2022 (Community is enough) with the "Desktop development with C++" workload and, under its optional
  components, both:
  - C++ Clang Compiler for Windows
  - MSBuild support for LLVM (clang-cl) toolset
  Not Visual Studio 2026: its clang-cl (22) refuses a constructor in JUCE 8.0.7's own headers (v495). The two install
  side by side, so a PC that has 2026 can add 2022.
- CMake 3.22 or later. Visual Studio installs one; the "Developer PowerShell for VS 2022" has it on the path.
- Git for Windows.
- Your own V-Synth XT images, the same three files the Mac uses: `V-SynthXT.rom.2.bin`, `V-SynthXT.rom.4.bin` and
  `V-SynthXTDiskImage.bin.0.bin`. They're Roland's: never commit them.

Why clang-cl and not Visual Studio's own compiler: six of the ports (`Sh4Interp.cpp`, `XtLitePlayer.cpp`,
`XtLinearPlayer.cpp`, `XtMultiBandPlayer.cpp`, `XtSoloVoice.cpp`, `XtSoloEncoder.cpp`) keep the firmware's arithmetic
bit for bit with `#pragma clang fp contract(off)` and `#pragma STDC FENV_ACCESS ON`. clang-cl honours both; MSVC
doesn't read the first. CMake refuses MSVC with a message saying so.

## 1. Git's settings, before cloning

In PowerShell:

```powershell
git config --global core.autocrlf false
```

```powershell
git config --global core.longpaths true
```

`core.autocrlf false` keeps every file byte for byte as it is on the Mac. With it on, Git checks every text file out
with CRLF line ends: a string the sources hold across lines, and the text files the tests and tools read, would then
not be the Mac's.
`core.longpaths true` lets Git write paths past Windows' 260 characters. Clone into a short folder such as
`C:\src\vsynth-emu` all the same: Visual Studio's builds keep their own limits.

## 2. Get the code

Clone the repository from GitHub, in PowerShell:

```powershell
git clone -b master https://github.com/biggator6/vsynth-emu.git C:\src\vsynth-emu
```

```powershell
cd C:\src\vsynth-emu
```

The code needs this page's own version (v493) or a later one, which GitHub's master has had since 2026-11-28:
`git log --oneline -1` there shows the newest version. The clone is all this step needs.

**Optional, only to try a version the Mac has and GitHub doesn't:** pushing it to GitHub and pulling it in the
clone is simplest. Without a push, a Git bundle (one file holding a branch and its history) carries it over. On
the Mac, in Terminal:

```bash
git -C ~/Documents/vsynth-emu bundle create ~/Desktop/vsynth-emu.bundle vc2-mode
```

Copy `vsynth-emu.bundle` to the PC (a USB stick, a shared folder), then in PowerShell, in the clone:

```powershell
git pull C:\path\to\vsynth-emu.bundle vc2-mode
```

That brings the Mac's `vc2-mode` onto the clone's `master`, as a fast-forward when GitHub's master is part of it.

## 3. JUCE

JUCE 8.0.7 is a submodule, fetched from GitHub:

```powershell
git submodule update --init JUCE
```

## 4. The images

Put the three images in one folder. The commands below use the same place as the Mac, which Git ignores:
`C:\src\vsynth-emu\firmware\unpacked\`. The plugin finds rom.4 and the disk image beside rom.2.

The folder's full path must be plain ASCII: letters, digits, spaces and punctuation, no accented letters. The plugin
opens the images with the C library's `fopen` and `ifstream`, which on Windows read a path in the system's ANSI code
page, not as the UTF-8 JUCE gives them, so a path such as `C:\Users\José\...` isn't found.

## 5. Configure

In the "Developer PowerShell for VS 2022", from `C:\src\vsynth-emu`:

```powershell
cmake -S plugin -B build\plugin -G "Visual Studio 17 2022" -A x64 -T ClangCL
```

`-T ClangCL` picks clang-cl. Without it CMake stops with the message above.

On Windows the build doesn't copy the plugins into `C:\Program Files\Common Files\VST3`, which needs an
administrator. To have it copy them after each build, configure from a PowerShell run as administrator, with
`-DVSE_COPY_PLUGIN=ON` added to the line above.

## 6. Build the VST3s

```powershell
cmake --build build\plugin --config Release --target VSynthEmu_VST3 VSynthEmuFx_VST3
```

They come out as folders (bundles):

- `build\plugin\VSynthEmu_artefacts\Release\VST3\V-Synth Emu.vst3`
- `build\plugin\VSynthEmuFx_artefacts\Release\VST3\V-Synth Emu VC-2.vst3`

Copy each whole folder into `C:\Program Files\Common Files\VST3\` (Windows asks for an administrator), or add the
`VST3` folder above to your host's plug-in paths (REAPER: Options, Preferences, Plug-ins, VST), then rescan.
`PLUGIN_TRUST.md` has the rest, if Windows or an antivirus blocks the plugin.

The Windows build leaves out JUCE's link-time optimisation (`plugin/Platform.cmake`): for clang-cl JUCE compiles for
it in a way only LLVM's linker can link. The sound is the same; the firmware's loads and encodes run a little slower.

## 7. First run: the ROM... button

Open V-Synth Emu in the host, click ROM... in the editor's header and choose `V-SynthXT.rom.2.bin`. The VC-2's rom.4
and the disk image are taken from the same folder. The choice is kept in the plugin's own folder:

`%APPDATA%\Application Support\V-Synth Emu\` (that is, `C:\Users\<you>\AppData\Roaming\Application Support\V-Synth Emu\`)

That's the Mac's folder name (`~/Library/Application Support/V-Synth Emu`) under Windows' roaming application data,
so it reads "Application Support" there too. A `V-SynthXT.rom.2.bin` put in that folder is found at each start
without the button.

## 8. The tests

Build every test, with both plugins:

```powershell
cmake --build build\plugin --config Release --target VSynthEmuVerify
```

The programs land in `build\plugin\Release\`. Run them from `C:\src\vsynth-emu`, the checkout, as they read
`analysis\test_files\raw\` by its relative path. Each takes rom.2 as its first argument and leaves your own settings
alone: it works in a temporary folder of its own.

```powershell
$rom = "C:\src\vsynth-emu\firmware\unpacked\V-SynthXT.rom.2.bin"
```

```powershell
foreach ($t in "Teardown","Restore","WaveFile","Rom","Switch","Step","DiskImage","Arp","ArpPlugin","Editor","ExtIn","Output","Project","Vc2Play","Midi") { "VSynthEmu${t}Test: " + (& "build\plugin\Release\VSynthEmu${t}Test.exe" $rom 2>&1 | Select-Object -Last 1); "  exit $LASTEXITCODE" }
```

PluginTest plays the processor against XtSynth, the port the Mac checks against the firmware, on each input:

```powershell
foreach ($a in @("chord_Cmaj_original.wav","ensemble"),@("drum_hit_original.wav","backing"),@("solo_male_aah_raw.wav","solo")) { & "build\plugin\Release\VSynthEmuTest.exe" $rom "analysis\test_files\raw\$($a[0])" 60 $a[1] 2>&1 | Select-String "plugin - XtSynth|repeatable" }
```

Each should say `|plugin - XtSynth| = 0 (first at frame -1)` and `repeatable: yes`. The Mac's `verify.sh` runs more
of PluginTest on the projects' waves in `analysis\projects\`, which are yours and not in the repository: copy
`analysis/projects` over from the Mac to run those too.

### The Mac's results, to compare

These are the last lines on the Mac at v493 (verify.sh). The same counts on Windows mean the plugin plays there as it
does on the Mac; the times in some lines are the machine's own.

| Program | The Mac's last line |
|---|---|
| VSynthEmuTeardownTest | `teardown: 5/5 checks hold; closed mid-encode in 5 ms, in Auto's classifier in 6 ms` |
| VSynthEmuRestoreTest | `restore: 5/5 checks hold` |
| VSynthEmuWaveFileTest | `wave file: 6/6 checks hold` |
| VSynthEmuRomTest | `rom: 29/29 checks hold` |
| VSynthEmuSwitchTest | `switches: 3/3 checks hold` |
| VSynthEmuStepTest | `steps: 10/10 checks hold; a looping patch gave up in 0.12 s, a .vpw in 0.28 s, encodes in 4.33 s and 4.35 s` |
| VSynthEmuDiskImageTest | `disk image: 14/14 checks hold` |
| VSynthEmuArpTest | `arp: 24/24 checks hold` |
| VSynthEmuArpPluginTest | `startoffset: 128/128 checks hold` |
| VSynthEmuEditorTest | `editor: 5492/5492 checks hold; 413 states, 78331 placements, 2078 of 2095 parameters have a control, the VC-2's 1332 among them` |
| VSynthEmuExtInTest | `extin: 54/54 checks hold` |
| VSynthEmuOutputTest | `output: 5/5 checks hold; 441 of the wave's samples not numbers` |
| VSynthEmuProjectTest | `VSynthEmuProjectTest: 53/53 checks hold; patch Da 'V' Code, slot 117 linked to preset 224` |
| VSynthEmuVc2PlayTest | `vc2play: 137/137 checks hold; loudest peak 0.165604` |
| VSynthEmuMidiTest | `midi: 39/39 checks hold` |

Each exits 0 when its checks hold. PluginTest gives `|plugin - XtSynth| = 0 (first at frame -1)` and
`repeatable: yes` on each of its three inputs above. With `$env:TEST_PATCH_APPLY = 1` and `x` in the wave's place,
`build\plugin\Release\VSynthEmuTest.exe $rom x` plays every patch of the image through the parameters; the Mac's last
line is `patch apply: 512 patches, 1558 zones (37 PCM OSCs on STEP or EVENT), 448000 effect values, Turntablez's 4
zones, 4 of them played, 450125 checks, 0 failed` (set `$env:TEST_PATCH_APPLY = ""` after it).

### What can still differ

- The firmware checks (`fcheck.sh`, the `xt_*` harnesses), `verify.sh` and the planted-error runs are bash scripts for
  the Mac, and stay there. On Windows the tests above are the check.
- Arithmetic. Both machines are IEEE: add, subtract, multiply, divide, square root and the conversions round alike, and
  `fesetround` sets the SSE rounding mode the SH-4 interpreter's FPSCR asks for. x86-64's baseline has no fused
  multiply-add, so clang-cl fuses nothing even in a file without the pragma. A float cast to an int out of the int's
  range differs: Apple's arm64 saturates, x86-64 gives the lowest int. The firmware's own FTRC is ported to saturate
  by itself (`XtFloat.h`, `Sh4Interp.cpp`); any other such cast is undefined on both.
- The C library's `sin`, `exp` and `pow` can differ by a last bit between macOS and Windows. They're used for the
  resampling kernel (`XtSinc`, the output at a host rate other than 44.1 kHz, and a wave at another rate brought to
  44.1 kHz) and in a few tables' fallbacks. A test compares two renders on the same machine, so its result holds; a
  Windows render at 48 kHz may differ from a Mac one in the last bits.
- The SH-4 interpreter asks for its hot paths to be inlined only under `__GNUC__`, which clang-cl doesn't define. The
  loads and encodes run slower on Windows than they could, with the same results.
- `long` is 32 bits on Windows. v493 read every `long` the plugin and the tests compile and widened those that can
  pass 2^31 (research/HARDWARE_FIRMWARE.md, "The plugin on Windows"). The harnesses' own code is the Mac's only.
