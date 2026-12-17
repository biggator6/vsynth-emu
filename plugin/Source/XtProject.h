#pragma once
// A V-Synth project as the librarian holds it (v604; research/LIBRARIAN_PLAN.md {#lib-model}, step 1: read only): the
// XT's NAME.prj folder, its patches (Patch/NNN name.p00) and waves (Wave/NNN name.*: an XT .wav, a .w00 link to a
// preset wave, a .vpw, plain audio) by number, its .s00 system files beside them, and which waves each patch plays.  No
// JUCE, so xt_files reads projects with it as the plugin will.  A patch's references need xtFwOpen (its store is the
// firmware's read, xtPatchRead).  Not for the audio thread.  HARDWARE_FIRMWARE.md {#project-model}.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// [MAN] The Librarian's project window: patches 001…512 and waves 001…999 (its manual, 3-1); the XT names each file by
// its number, three digits and a space ("002 HouseOfWax.p00")
constexpr int kXtProjectPatches = 512, kXtProjectWaves = 999, kXtSlotDigits = 3;
// [FW] A wave record's or a patch's name: 12 characters at most (0x89497670 copies no more, 0x8948ff90 into 13 bytes)
constexpr size_t kXtRecordChars = 12;

// A file's number from its name, none for a name without one ([FW] three digits, then a ' ' or a '_', as the project
// load reads it: v607); and the name past its number ("HouseOfWax"; a name with none is its own).  PluginProject's
// slotOfFile and patchNameOfFile are these (v604).
std::optional<int> xtSlotOfName(const std::string& fileName);
std::string xtNameOfFile(const std::string& fileName);
// And the other way (v605): number `slot`'s file of `name` and `extension` (with its dot), "002 HouseOfWax.p00";
// PluginProject's nextSlotFile names its file by it
std::string xtSlotFileName(int slot, const std::string& name, const std::string& extension);
// [FW] Whether file `a` comes before file `b` in rom.2's folder list (0x8949cd50, v608): by the part of the name before
// its last '.' as the list keeps it, then the part after, each without case; files whose kept names are alike keep
// their folder's order.  So of two files at one number the load takes the first in this order.
bool xtListsBefore(const std::string& a, const std::string& b);
// Whether `a` comes before `b` compared without case, as the kernel's compares answer (Vc2WaveBootKernel.h: their case
// isn't known [gap]); the save's names (two in one folder alike but for case) by it too (v609)
bool xtCaselessBefore(const std::string& a, const std::string& b);
// Whether `a` and `b` are the same but for case (v610, for its second user: an extension's, a link's and an import's)
bool xtCaselessSame(const std::string& a, const std::string& b);
// [FW] The name rom.2's project load gives what it reads from file `fileName`, a patch whatever name its store holds
// (0x8948f820) and a .wav's record (0x89493840, the .wav loader's): the 12 characters past its number and the ' ' or
// '_' after it (the name's own first 12 where it has none), cut at the last '.' among them (v608; so a long name's
// extension goes, and with it any dot past it: "002 dots.in.name.wav" is "dots.in", which v607's rule, the name less
// its extension then 12 characters, gave as "dots.in.name")
std::string xtLoadedName(const std::string& fileName);
// What a Mac leaves on the XT's drive: ".DS_Store", and a "._" file beside each file it copied (v604; the edits' open
// passes them over too, v609)
bool xtHiddenName(const std::string& fileName);
// [FW] The file rom.2's project save names for number `slot` (0x89497670 a wave's, 0x8948ff90 a patch's): "%03d %s.%s"
// with the name, a record's (XtProjectWave::record) or a patch's (xtPatchName), 12 characters at most as the save
// copies it,
// its trailing spaces off ([COR]: the kernel's trim, 0x88008a10, isn't in rom.2; the factory projects' files against
// their stores), and "%03d_.%s" for none.  `extension` without its dot.
std::string xtSavedFileName(int slot, const std::string& name, const std::string& extension);

// One OSC's wave in a patch: its zone (0…15), its OSC (0…1) and the Wave Number it plays
struct XtWaveRef {
    int zone = 0, osc = 0, wave = 0;
    bool operator==(const XtWaveRef&) const = default;
};
// A store's references, as rom.2's Import Files marks a patch's waves (0x89481360, v605): each of its 16 zones, used or
// not, each OSC there whose OSC Type is PCM, its Wave Number; none for a Wave Number of 0.
std::vector<XtWaveRef> xtPatchWaveRefs(const std::vector<uint8_t>& store);

struct XtProjectPatch {
    int slot = 0;                   // its number
    std::string file;               // its file's name in Patch
    std::string name;               // the patch's own (xtPatchName), as the XT lists it
    bool refsRead = false;          // xtProjectReadRefs has read its store
    bool readable = false;          // and it was a patch
    std::vector<XtWaveRef> refs;
};
// What a wave's file is: an XT wave (a .wav with the V-Synth's chunks), a link to a preset wave (.w00), a .vpw, or plain
// audio (a .wav without them, an .aif or .aiff), which the XT's project load reads by the same loaders (0x89496e30)
// (empty, v608: a .w00 too short to hold a chunk, which the XT holds as a record with no link and no name, a .wav when
// saved)
enum class XtWaveKind { xt, link, vpw, plain, empty };
struct XtProjectWave {
    int slot = 0;
    std::string file, name;         // its file's name in Wave, and that name past its number
    XtWaveKind kind = XtWaveKind::plain;
    int linkTo = 0;                 // a link's preset wave
    uintmax_t bytes = 0;            // its file's size
    // The name the XT's loader gives its record (v607): the name past its number, 12 characters; a link's its link's
    std::string record;
};

// What a project is read from: a folder on disk (XtProjectFolder), or xt_files' disk image's Internal.prj
struct XtProjectEntry {
    std::string name;
    uintmax_t bytes = 0;
};
class XtProjectSource {
public:
    XtProjectSource() = default;
    // Copied and moved as its own sources are (v609: an XtProjectEdit is copied to keep a project as opened)
    XtProjectSource(const XtProjectSource&) = default;
    XtProjectSource(XtProjectSource&&) = default;
    XtProjectSource& operator=(const XtProjectSource&) = default;
    XtProjectSource& operator=(XtProjectSource&&) = default;
    virtual ~XtProjectSource() = default;
    // The files of one of the project's folders ("Patch", "Wave"; "" the project's own), none for a folder not there
    virtual std::vector<XtProjectEntry> list(const std::string& folder) const = 0;
    virtual std::vector<uint8_t> read(const std::string& folder, const std::string& file) const = 0;
};
class XtProjectFolder final : public XtProjectSource {
public:
    explicit XtProjectFolder(std::filesystem::path folder) : root(std::move(folder)) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override;
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override;
private:
    std::filesystem::path root;
};

struct XtProject {
    std::vector<XtProjectPatch> patches;   // by number, then by file name: two files may hold one number
    std::vector<XtProjectWave> waves;      // the same
    std::vector<std::string> system;       // the .s00 files beside Patch and Wave
    // What the XT can't use: in Patch or Wave a file with no number, a number past the project's or another extension
    // ("Patch/name"), as Clean Project deletes
    std::vector<std::string> others;
};

// The project `source` holds: its files by number, each patch's name, each wave's kind (its file read) and size; the
// hidden files a Mac leaves (".DS_Store", "._" ones) passed over.  A folder not there reads as an empty project.
XtProject xtProjectRead(const XtProjectSource& source);
// A patch's references, its store read by the firmware (xtPatchRead); false (and why) for a file that isn't a patch.
// Needs xtFwOpen.
bool xtProjectReadRefs(const XtProjectSource& source, XtProjectPatch& patch, std::string* why = nullptr);
// Every patch's; how many weren't patches
int xtProjectReadAllRefs(const XtProjectSource& source, XtProject& project);
// The patches that play wave `slot`, by number, each once
std::vector<int> xtProjectPlayers(const XtProject& project, int slot);
// A number's wave file, or patch file (v605), the first of two as the load meets them (v608: a .w00 before the other
// kinds, the links' walk being first, then xtListsBefore's order), a wave's the first that doesn't end the load (v607:
// the one the XT holds if its load goes on; xtProjectLoadRefused says if it doesn't); nullptr for an empty number
const XtProjectWave* xtProjectWaveAt(const XtProject& project, int slot);
const XtProjectPatch* xtProjectPatchAt(const XtProject& project, int slot);
// [FW] The wave file rom.2's project load stops at (v608): the first by number of the empty files first at their
// number, but for a .w00, which the XT holds (XtWaveKind::empty).  The .wav loader refuses a file of no bytes (-36,
// measured on Emu_test.prj's empty copies), and a refusal ends the load.  None for a project it loads whole as far as
// the model can tell ([gap] an empty .aif's and .vpw's answers aren't measured, nor a .w00's of 4 bytes or more that
// isn't a link, nor any other fault of a file).
std::optional<std::string> xtProjectLoadRefused(const XtProject& project);
// The store of the patch at `slot` (its first file) as the firmware reads it (xtPatchRead): none (and why) for a number
// with no patch or a file that isn't one (v606, out of the import's plan for the clean's)
std::optional<std::vector<uint8_t>> xtProjectStoreAt(const XtProjectSource& source, const XtProject& project, int slot,
                                                     std::string* why = nullptr);
// The project's waves' bytes, its size as the Librarian shows it
uintmax_t xtProjectWaveBytes(const XtProject& project);

#ifdef XT_FILES_MAIN
#include <string_view>
class XtDiskImage;
// xt_files' projects (XtProjectCheck.cpp): each project beside the ROM and the disk image's Internal.prj read by the
// model, each patch's references against the firmware's reads; prints a line each, gives how many came out wrong.  And
// `xt_files <rom> project <folder>`: the same line for any folder, and the time its read took.
int xtProjectCheck(const std::string& rom, const XtDiskImage& disk, bool first);
int xtProjectShow(std::string_view folder);
#endif
