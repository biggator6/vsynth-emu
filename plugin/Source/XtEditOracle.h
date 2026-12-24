#pragma once
// The project edits' oracle (v609, XT_FILES_MAIN; XtProjectEditCheck.cpp checks XtProjectEdit by it): a project as the
// edits should leave it, kept apart from the model.  It reads the project by the model's reader alone (xtProjectRead,
// xtProjectPatchAt, xtProjectWaveAt, each checked against rom.2's load in v608), and follows each file as an identity
// from number to number: each patch's OSCs bound to the wave identity they play, or, where they played none, to the
// empty number they point at, which binds them to the next wave put there (as the XT plays whatever wave a number
// holds).  A wave gone from a number unbinds the OSCs that played it, to that number.  The model then holds, edit
// for edit: a file at each number the oracle has one; each wave's bytes; each patch's references at the numbers their
// identities have; each file no edit touched as it was opened, its name and bytes; each name a rename gave, as the
// XT's load gives it back; the kept files as they were but for d-27's mark; and the files the model's reader holds.
#ifdef XT_FILES_MAIN
#include "XtProjectEdit.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Where an edit puts a file: a number, and over the file there or before it
struct XtEditDrop {
    int to = 0;
    XtEditPlace place = XtEditPlace::over;
};
// One OSC's wave: the identity it plays, or the empty number it points at
struct XtEditOracleRef {
    int zone = 0, osc = 0;
    std::optional<int> wave;
    int number = 0;
};
// A file followed: its bytes and name as opened or brought (a wave's bytes never change), the name the XT's load gives
// it as opened (a patch's xtLoadedName, a wave's record), the number it was opened at (none for a file a copy or a
// bring made), the name a rename gave it, a patch's OSCs and its references as its bytes hold them
struct XtEditOracleFile {
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::string file, loaded;
    std::optional<int> opened;
    std::optional<std::string> name;
    std::vector<XtEditOracleRef> refs;
    std::vector<XtWaveRef> openedRefs;
};
// How the model differs from the oracle, by what
struct XtEditDiff {
    int held = 0, waveBytes = 0, refs = 0, untouched = 0, names = 0, kept = 0, reader = 0;
    int sum() const { return held + waveBytes + refs + untouched + names + kept + reader; }
    void add(const XtEditDiff& d);
};

class XtEditOracle {
public:
    explicit XtEditOracle(const XtProjectSource& source);
    // Each edit followed, as the model should make it: false (and nothing changed) where it should be refused
    bool put(XtEditKind kind, int from, const XtEditDrop& drop, bool move);
    bool remove(XtEditKind kind, int number);
    // After the model took them: a rename, and a file brought from `other`, a patch's waves at the numbers the model's
    // import gave them (false if they weren't empty, or one wave came to two)
    bool rename(XtEditKind kind, int number, const std::string& name);
    bool bring(const XtEditOracle& other, XtEditKind kind, int from, const XtEditDrop& drop,
               const XtProjectEdit& model);
    // A wave file from outside imported at `drop` (v610), where rom.2's load takes it: `file` as the check expects it
    // (its bytes as they are, its name, the name the XT's load gives it back), an identity of its own
    bool importWave(XtEditOracleFile file, const XtEditDrop& drop);
    // Several files at once (v612; XtEditOracleMany.cpp), each one state made by every step and kept once, apart from
    // the model's edits one by one made one: the files at `from` (their identities) put at the drop's number and
    // those after it, each where it is when its turn comes; refused where a file would go over one still to put.  A
    // bring after the model took it, its patches' waves where the model's patch at each number plays them.
    bool putMany(XtEditKind kind, const std::vector<int>& from, const XtEditDrop& drop, bool move);
    bool bringMany(const XtEditOracle& other, XtEditKind kind, const std::vector<int>& from, const XtEditDrop& drop,
                   const XtProjectEdit& model);
    bool removeMany(XtEditKind kind, const std::vector<int>& numbers);
    // Two numbers' identities in each other's place (v730), the OSCs bound to each following it as they do any move;
    // refused for one number twice, two empty numbers or one past the column
    bool exchange(XtEditKind kind, int first, int second);
    bool undo();
    XtEditDiff compare(const XtProjectEdit& model) const;
    // The identity at `number` of `kind`'s column, none for an empty number (v613: the model's ids checked by them)
    std::optional<int> identityAt(XtEditKind kind, int number) const { return fileAt(now, kind, number); }
    // How many identities there are now: one undone is freed, and the next new file takes its index again
    int identities() const { return static_cast<int>(now.files.size()); }
    // The patches the edits rewrote, each store's Wave Numbers (every OSC's) and name set back to its opened store's by
    // rom.2's setter, against its opened store: how many differ (the first few named), how many were set back
    // (`checked`).  So a rewrite changes those and nothing else.
    int bodies(const XtProjectEdit& model, int& checked) const;

private:
    using Column = std::vector<std::optional<int>>;
    struct State {
        std::vector<XtEditOracleFile> files;
        Column patches, waves;   // each number's file, by number less one
    };
    static Column State::*columnOf(XtEditKind kind);
    // The identity at `number` of `kind`'s column, none for an empty number or one past the column
    static std::optional<int> fileAt(const State& state, XtEditKind kind, int number);
    // A put and a bring made in `next`, uncommitted (put and bring commit them; putMany and bringMany make several)
    static bool putIn(State& next, XtEditKind kind, int from, const XtEditDrop& drop, bool move);
    static bool bringIn(State& next, const XtEditOracle& other, XtEditKind kind, int from, const XtEditDrop& drop,
                        const XtProjectEdit& model);
    // `file` put at its number of `kind`'s column of `next`, over or before: false for a number past the column or no
    // room
    static bool land(State& next, XtEditKind kind, int file, const XtEditDrop& drop);
    static void destroy(State& next, XtEditKind kind, int number);
    static void bind(State& next);
    // A brought patch's OSCs, `file` of `next`, bound to its waves brought to the numbers the model's patch `held`
    // plays: `theirs`, its OSCs in `other`
    static bool bringWaves(State& next, int file, const XtEditOracle& other, const std::vector<XtEditOracleRef>& theirs,
                           const XtEditFile* held);
    void commit(State next);
    int keptUnlike(const XtProjectEdit& model) const;
    // The references a patch file's bytes hold, by the firmware's read of its store once for each bytes the model
    // makes (it shares a file's bytes between its states until a rewrite makes new ones): every patch is compared after
    // every edit, and one read is a machine's run
    const std::vector<XtWaveRef>& refsHeld(const std::shared_ptr<const std::vector<uint8_t>>& bytes) const;
    State now;
    std::vector<State> before;
    std::vector<XtEditKept> kept;   // the files kept as they are, as opened
    mutable std::map<std::shared_ptr<const std::vector<uint8_t>>, std::vector<XtWaveRef>> refsRead;
};
#endif
