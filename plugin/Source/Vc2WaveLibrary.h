#pragma once
// The VC-2's wave library as files (v810; HARDWARE_FIRMWARE.md {#vc2-own-waves}): what a project's Wave folder holds at
// each Wave Number, the factory's "NNN name.w02" links and the user's own .wav, .aif and .vpw, and the four tools of
// the XT's Wave menu on them (p. 35).  Its load is rom.4's own whole load (Vc2WaveBoot) with this folder in the disk
// image's place, so an import, a tool and a project all come out as they do on an XT that saved and started again: its
// Import screen (0x8934a280) and its start-up walk (0x89349ef0) call the same loaders.
#include "Vc2WaveBoot.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

// A number's file: its name past the three digits (" name.wav", as the folder has it) and its bytes
struct Vc2LibraryFile {
    std::string rest;
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::string from = {};   // where it was read from, for a session to find it again: nothing the load reads
    bool link() const;   // a link to one of the factory's own waves, not a wave of the user's
    std::string name() const;   // the name alone, neither number nor extension
    bool operator==(const Vc2LibraryFile& o) const;   // the same name and bytes
};

class Vc2WaveLibrary {
public:
    static constexpr int kNumbers = 127;   // [MAN] p. 34: a project's Wave Numbers, 1 on
    // A project's Wave folder, by rom.4's path in `files`: false when there is none.  Of two files at a number the
    // first in the folder's order is kept, as the walks pass a number already loaded over
    bool read(const Vc2BootFiles& files);
    const Vc2LibraryFile* at(int number) const;   // none when it's empty
    bool own(int number) const;                   // whether a wave of the user's is there, not a link
    std::string fileName(int number) const;       // "NNN name.ext", or nothing
    const std::map<int, Vc2LibraryFile>& files() const { return files_; }
    std::optional<int> firstEmpty() const;        // [MAN] p. 34, Search Empty: none when all are taken
    // A file put at a number of 1 to kNumbers, whatever was there gone; false, and nothing done, for another number
    bool put(int number, Vc2LibraryFile file);
    // [FW] The tools (0x893526e0, 0x89352950, 0x89352bc0, 0x89352ec0), on links as on waves.  With none at `from` ("Src
    // Not Exist"), a number out of range or the same number twice they give false and do nothing.  Copy and Move
    // replace what is at `to`, which the XT asks about first; Exchange with an empty number is a Move
    bool copy(int from, int to);
    bool move(int from, int to);
    bool exchange(int from, int to);
    bool remove(int number);
    bool operator==(const Vc2WaveLibrary&) const = default;

private:
    std::map<int, Vc2LibraryFile> files_;
};

// rom.4's files with a library in its Wave folder's place, the rest `base`'s, which both must outlive this
class Vc2LibraryBootFiles final : public Vc2BootFiles {
public:
    Vc2LibraryBootFiles(const Vc2BootFiles& base, const Vc2WaveLibrary& library) : base_(base), library_(library) {}
    bool file(const std::string& path, std::vector<uint8_t>& out) const override;
    bool folder(const std::string& path, std::vector<Vc2BootEntry>& out) const override;

private:
    const Vc2BootFiles& base_;
    const Vc2WaveLibrary& library_;
};

// A wave the load left out: its number and file, rom.4's answer (none where its loader faulted) and why in words
struct Vc2WaveLeftOut {
    int number = 0;
    std::string file;
    std::optional<int32_t> answer;
    std::string why;
};
// The library loaded by rom.4 at `rom4` into `out`.  A file rom.4's loader refuses, or with no room for all the waves
// the user's last, is taken out of `library` and said in `left`, and the load made again without it, where the XT stops
// with its error.  False, said, when the load itself fails
[[nodiscard]] bool vc2LoadLibrary(const std::string& rom4, const Vc2BootFiles& base, Vc2WaveLibrary& library,
                                  Vc2LoadedWaves& out, std::vector<Vc2WaveLeftOut>& left, std::string* why);
