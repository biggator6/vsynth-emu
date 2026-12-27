#pragma once
// A project as the librarian edits it (v609; research/LIBRARIAN_PLAN.md {#lib-model}, step 4; HARDWARE_FIRMWARE.md
// {#project-edits}): each patch and wave number's file and its bytes, the edits on them, and the state before each for
// Undo.  It is itself a project's source, so the model reads it (xtProjectRead), rom.2's load loads it
// (xtFwLoadProject) and the save writes it (XtProjectSave.h).  A wave given another number rewrites every patch that
// plays it by rom.2's setter and writer (xtFwPatchSet, xtFwPatchFile); a patch from another project brings its waves as
// rom.2's Import Files numbers them (xtProjectImport, d-17).  No JUCE.  Needs xtFwOpen.  Not for the audio thread.
#include "XtFwClean.h"
#include "XtProject.h"
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Which of a project's columns an edit is in
enum class XtEditKind { patch, wave };
// Where a file dropped on a number goes: over the file there, or before it, the files from it up to the first empty
// number moved up one to make room
enum class XtEditPlace { over, before };

// A number's file: its name past its number's three digits ("_Lead.p00", " Pad.wav"), its bytes, a patch's references
// (xtPatchWaveRefs of its store, kept so that a wave's renumbering reads only the patches that play it), and whether
// rom.2's writer wrote its bytes (an edit set a value in it) or they are its file's as it was; and (v613) its identity
// in this model, from 1: a file keeps it when moved, renamed, rewritten or cleaned, and a copy, a file brought and a
// file imported get one no file of the model had (so the LIBRARY page finds the patch it plays after a Save)
struct XtEditFile {
    std::string rest;
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::vector<XtWaveRef> refs;
    bool rewritten = false;
    int id = 0;
};
// A file kept as it is: the project's own (the .s00 files and any other at its top), in Patch or Wave those the XT
// can't use, and a file the XT never loads because another at its number comes first (`shadows`, that number).  An
// edit that changes that number's file puts a '_' before such a file's name, so that the XT still never loads it
// (d-27, proposed), and it is then one the XT can't use.
struct XtEditKept {
    std::string folder, name;
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::optional<int> shadows;
};
struct XtEditState {
    std::vector<std::optional<XtEditFile>> patches, waves;   // by number less one
    std::vector<XtEditKept> kept;
};

// A column: its kind, its folder in a project, its count of numbers and its files in a state
struct XtEditColumn {
    XtEditKind kind;
    const char* folder;
    int count;
    std::vector<std::optional<XtEditFile>> XtEditState::*files;
};
inline constexpr std::array<XtEditColumn, 2> kXtEditColumns { {
    { XtEditKind::patch, "Patch", kXtProjectPatches, &XtEditState::patches },
    { XtEditKind::wave, "Wave", kXtProjectWaves, &XtEditState::waves },
} };
inline const XtEditColumn& xtEditColumn(XtEditKind kind) {
    return *std::ranges::find(kXtEditColumns, kind, &XtEditColumn::kind);
}

// A file an edit puts at a number: the file, the number and how it goes there, and the waves the edit moves besides
// (old number to new), whose patches the landing gives their new numbers
struct XtEditLanding {
    XtEditFile file;
    int to = 0;
    XtEditPlace place = XtEditPlace::over;
    std::map<int, int> moved;
};

class XtProjectEdit final : public XtProjectSource {
public:
    // `source`'s project, each number's file the one rom.2's load holds (xtProjectPatchAt, xtProjectWaveAt): none (and
    // why) for a project the XT's load refuses (xtProjectLoadRefused)
    static std::optional<XtProjectEdit> open(const XtProjectSource& source, std::string* why = nullptr);
    std::vector<XtProjectEntry> list(const std::string& folder) const override;
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override;
    const XtEditState& state() const { return now; }
    // The file at `number` (1 … the column's count) of a column; none for an empty number or one past the column
    const XtEditFile* at(XtEditKind kind, int number) const;

    // The file at `from` put at `to`, moved (its number emptied first) or copied, over or before: false (and why), and
    // nothing changed, for an empty `from`, a number past the column, no empty number to move the files up into, or a
    // patch's rewrite that fails
    bool put(XtEditKind kind, int from, int to, XtEditPlace place, bool move, std::string* why = nullptr);
    // The files at two numbers in each other's place (v730, the XT's SAMPLE Exchange, 0x8949f940), the patches that play
    // a wave exchanged following it as a move's do (d-58; the XT's keep their numbers, and so play the other wave).
    // Either number may be empty: the other's file is then moved there.  Refused for one number twice, two empty
    // numbers or one past the column
    bool exchange(XtEditKind kind, int first, int second, std::string* why = nullptr);
    // Project `other`'s file at `from` copied to `to`, over or before: a patch with its waves at the numbers rom.2's
    // Import Files gives them in this project (d-17), refused as the import refuses (too few free wave numbers)
    bool bring(const XtProjectEdit& other, XtEditKind kind, int from, int to, XtEditPlace place,
               std::string* why = nullptr);
    // The file at `number` gone; the patches that play a wave gone point at its empty number
    bool remove(XtEditKind kind, int number, std::string* why = nullptr);
    // A patch's name, its file's and its store's, or a wave's, its file's: refused for a link (named by its link), a
    // name the XT's load wouldn't give back from the file (xtLoadedName) or a patch's store wouldn't hold, or a
    // character a file name can't hold
    bool rename(XtEditKind kind, int number, const std::string& name, std::string* why = nullptr);
    // The patches at `numbers` given Category `category` by rom.2's setter and writer (v738), one edit for Undo; one of
    // that category already keeps its bytes, and an edit that changes none isn't one
    bool categorize(const std::vector<int>& numbers, int category, std::string* why = nullptr);
    // Import Wave (v610): a wave file from outside, `bytes` named `fileName`, put at `to`, over or before, as it is, at
    // the name xtImportedWaveFile gives it (d-24: rom.2's project load reads a plain .wav, .aif or a .vpw by the loader
    // its Import Files uses, so the XT holds what its own import makes).  Refused for an extension no loader takes, or
    // a file its loader refuses (xtFwImportWave), which would end the XT's load of the project at it
    bool importWave(const std::vector<uint8_t>& bytes, const std::string& fileName, int to, XtEditPlace place,
                    std::string* why = nullptr);
    // Several files at once (v612, the LIBRARY page's drop of a selection), the whole one edit for Undo, refused whole
    // (and why), nothing changed, where one of its edits is.  The files at `from` (each number once, in order) put at
    // `to`, `to` + 1, …, each as put puts one, those still to put followed to the numbers each put moves them to;
    // refused besides where a file would go over one still to put
    bool putMany(XtEditKind kind, const std::vector<int>& from, int to, XtEditPlace place, bool move,
                 std::string* why = nullptr);
    // Project `other`'s files at `from` brought to `to`, `to` + 1, …, each as bring brings one
    bool bringMany(const XtProjectEdit& other, XtEditKind kind, const std::vector<int>& from, int to,
                   XtEditPlace place, std::string* why = nullptr);
    // The files at `numbers` gone, each as remove removes one
    bool removeMany(XtEditKind kind, const std::vector<int>& numbers, std::string* why = nullptr);
    // Import Wave… of several files (v613): each as importWave imports one, at the first empty number of the wave column
    // from `from` on, the next file from the number after it; refused whole where the column has no empty number left
    struct Import {
        std::vector<uint8_t> bytes;
        std::string fileName;
    };
    bool importMany(const std::vector<Import>& files, int from, std::string* why = nullptr);
    // Clean Project (v613; XtProjectClean.h): the project as rom.2's clean with `options` leaves it and its save writes
    // it, one edit: each wave kept at its new number and name, its bytes as they were; each patch kept at its new
    // number and name, its store after the clean as rom.2's writer writes it; of the files kept as they are, the .s00
    // files alone; each file its identity.  Refused (and why), nothing changed, where the clean or a writer fails.
    bool clean(const XtCleanOptions& options, std::string* why = nullptr);
    // The state before the last edit back; false when there is none
    bool undo();
    int edits() const { return static_cast<int>(before.size()); }
    // The last identity given (v613): every file's is at most this, and a new file's more than any before it
    int idsGiven() const { return lastId; }

private:
    XtProjectEdit() = default;
    // A file put at its number of `next`'s `kind` column, over or before, the waves the edit moves and those the room
    // before the number moves given their new numbers in every patch that plays them; then `next` made the state.
    // `moved`, if given, has every number the edit moved, old to new, the file put among them.
    bool land(XtEditState next, XtEditKind kind, XtEditLanding landing, std::string* why,
              std::map<int, int>* moved = nullptr);
    // A put: the column, the file's number and where it goes, moved or copied
    struct Put {
        XtEditKind kind;
        int from, to;
        XtEditPlace place;
        bool move;
    };
    // put, its numbers moved said as land says them
    bool putTracked(const Put& p, std::map<int, int>* moved, std::string* why);
    // The edits made since the states before them numbered `start` made one, for one Undo; or, `took` false, each
    // undone.  `took`.
    bool asOne(size_t start, bool took);
    // `next` made the state, the state before it kept for undo, and a file `next` changes the number of marked
    void commit(XtEditState next);
    // A file's identity no file of the model had (v613): from 1, never given twice, an undone edit's not given again
    int newId() { return ++lastId; }
    XtEditState now;
    std::vector<XtEditState> before;
    int lastId = 0;
};

// A number's file's name: its number's three digits and its rest
std::string xtEditFileName(int number, const XtEditFile& file);
// A file's bytes as the states share them
std::shared_ptr<const std::vector<uint8_t>> xtEditBytes(std::vector<uint8_t> bytes);
// Whether two states' files at a number are one: none in both, or the same name and the same bytes (v612: out of
// XtProjectEdit.cpp, for the LIBRARY page's rule on playing an edited patch)
bool xtEditSameFile(const std::optional<XtEditFile>& a, const std::optional<XtEditFile>& b);
// [PUB] Whether a name may hold `c`: shown on the XT's screen (' ' … '~') and not one a FAT drive's long names refuse
bool xtEditSayable(char c);
// An imported wave's file name at `number` (v610): the name rom.2's loader gives a file named `fileName` (xtLoadedName:
// the 12 characters past an "NNN " number, cut at the last '.'), each character a name can't hold made a '_', as the
// save names it (xtSavedFileName), with the extension the waves' walk reads it by (0x89496e30: ".wav" and ".aif" by
// their first three letters, so an ".aiff" an ".aif"; ".vpw").  None for another extension.
std::optional<std::string> xtImportedWaveFile(int number, const std::string& fileName);
// Its name alone (v703, for its second user, a project's save writing a wave the XT's writer makes): the name rom.2's
// loader gives a file named `fileName`, each character a name can't hold made a '_'
std::string xtImportedWaveName(const std::string& fileName);
