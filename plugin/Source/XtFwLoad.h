#pragma once
// A project loaded by rom.2's own project load, in the interpreter (v608; research/LIBRARIAN_PLAN.md {#lib-steps}, step
// 4: the check its edits need; HARDWARE_FIRMWARE.md {#project-load}).  The load's task (0x8948d310) reads the .s00
// files, then walks the project's folders, each walk answering 1:
// - the Wave folder's links (0x89496c40, its list of kind 4: .w00), each by the link loader (0x89494e00);
// - its other waves (0x89496e30, kind 3: .wav, .aif, .vpw), each by its extension's loader;
// - the Patch folder (0x894906f0, kind 1: .p00), each read (0x89490430) into the bank's number, named by its file
//   (0x8948f820).
// Each walk lists its folder by rom.2's own list (0x8949b990): its filter by kind, its records, its sort (0x8949cd50),
// on the kernel's folder and file calls, which are answered from the project as rom.4's boot load answers them
// (Vc2WaveBoot::Kernel).  A number is taken only while the bank or the store holds nothing there, so of two files at
// one number the first in the list's order loads.  What the XT then holds is read back by rom.2's save (XtFwSave.h):
// the files it would write.  Not run: the .s00 files (v607 checks their round trip) and, between the walks,
// 0x8949a200's read of B:\V-Synth Wave.bin, the XT's own copy of its .vpw waves' data.  Not for the audio thread.
// Needs xtFwOpen.
#include "XtFwSave.h"
#include "XtProject.h"
#include <map>
#include <optional>
#include <string>
#include <vector>

// What the XT holds after a project's load, as its save writes it; or where the load stopped
struct XtFwLoaded {
    std::vector<XtFwSavedFile> patches;   // each patch file, by number, with its bytes
    std::vector<std::string> waves;       // each wave file's name, by number
    // A walk that answered other than 1 (a loader's refusal ends its walk, and the load): its answer, and the file it
    // was on, as the project's folder holds it ("Wave\391 erase_crashe 2.wav"); then nothing is read back
    int refusal = 0;
    std::string refusedAt;
    // The wave at each number asked for that the save names a file for, as rom.2's writer (0x89496590) writes it after
    // the load (v610: an imported file's wave against the XT's Import Files of it, d-24)
    std::map<int, std::vector<uint8_t>> written;
};

// `source`'s project loaded on a bank whose 512 numbers each hold `empty` (xtEmptyBankStore), then the waves it holds
// at the numbers in `write` written: none (and why) if a walk faults or runs past its steps, or a writer fails
std::optional<XtFwLoaded> xtFwLoadProject(const XtProjectSource& source, const std::vector<uint8_t>& empty,
                                          std::string* why, const std::vector<int>& write = {});

#ifdef XT_FILES_MAIN
class XtDiskImage;
// xt_files' project load lines (XtProjectLoadCheck.cpp): the disk image's Internal.prj and each project beside the ROM
// loaded by rom.2, against the model; prints a line each, gives how many came out wrong
int xtProjectLoadCheck(const std::string& rom, const XtDiskImage& disk);
#endif
