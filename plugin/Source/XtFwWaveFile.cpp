// A wave saved by rom.2's own writer: XtFwWaveFile.h (v482; loaded first by the XT's own loader, v488).
#include "XtFwWaveFile.h"
#include "XtFirmware.h"
#include "XtFwFileOut.h"
#include "XtFwMachine.h"
#include "XtFwWaveLoad.h"
#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>

using xtfile::fail;

namespace {
// [FW] the writer, (path, the wave's key).  The store keys wave n as n + 3000 (0x894a9d00, 0x8949f380): the harness's
// one wave is wave 0, key 3000
constexpr uint32_t kWriter = 0x89496590, kWave = 0, kNumber = kWave + 3000;
// [FW] a wave's type, (key): its vpsc's byte 1 (0x8949e800, which Truncate's object reads)
constexpr uint32_t kTypeOf = 0x8949e800;
// [FW] the loop setter, (&number, frame, which end, the backward loop's), as the Loop FWD and BWD screens' sets call it
// (0x894a48e0 … 0x894a4940): the vplp's word (+4 and +8 the forward loop's start and end, +0xc and +0x10 the backward's
// end and start) written, the record marked changed (+0x50), the cached loop events built again (0x894a1960).  It
// reads the number through a word of the harness's
struct LoopSet { uint32_t at, numberWord; };
constexpr LoopSet kLoopSet { 0x894a4e30, xtfw::kSamp + 0x80 };
// [FW] the edit engine and its Truncate, as the edit screen runs them (0x89380e00, function 1): the function's object
// made for a wave (0x894a8990(engine, wave, function): the one at 0x89cecf10, built by 0x894a9d00 from the store's
// entry for key wave + 3000), given the range (0x894a8b80(engine, Edit Start, Edit End, Current): 1, or -4 where the
// screen asks CANCEL or EXECUTE, else refused), run (0x894a8c00) and finished (0x894a8c70).  The engine, the screen's
// global's (*0x899687c4), is a few words of the harness's
struct EditEngine { uint32_t make, range, run, finish, engine, truncate; };
constexpr EditEngine kEdit { 0x894a8990, 0x894a8b80, 0x894a8c00, 0x894a8c70, xtfw::kSamp + 0xc0, 1 };
constexpr int32_t kEditGiven = 1;   // -4, where the screen would ask, none of the waves here answers: refused, so loudly
// [FW] the Encode screen's calls on its object (0x89cecf54), as the screen makes them ({#wave-encode-read}): open for a
// wave (0x894a8fc0(screen, wave): the encode object at *0x89cecf6c), detect (0x894a9020(screen, depth)), an event added
// or deleted at a frame (0x894a91c0, 0x894a9250), EXECUTE (0x894a90b0(screen, 1|2|3 for SOLO, BACKING, ENSEMBLE): 1,
// its job queued), the job (0x894ab450(object)) and close (0x894a8ff0)
struct EncodeScreen { uint32_t screen, object, open, detect, add, remove, execute, job, close; };
constexpr EncodeScreen kEncode { 0x89cecf54, 0x89cecf6c, 0x894a8fc0, 0x894a9020, 0x894a91c0, 0x894a9250,
                                 0x894a90b0, 0x894ab450, 0x894a8ff0 };
// [FW] the job queue EXECUTE links into (0x893004a0), answered as nothing: the harness is the worker task that takes
// it; and the driver's own result, 1 at 0x89ff0dd0 as the job reaches the vpsc's writer (0x89515cb0), which the job
// doesn't read and the writers after it overwrite
struct EncodeJob { uint32_t queue, vpscWriter, result; int32_t done; };
constexpr EncodeJob kEncodeJob { 0x893004a0, 0x89515cb0, 0x89ff0dd0, 1 };
// The paths the harness gives: the one written, the one loaded (its name the wave's), and the folder a file Import
// Files reads is in (the card's, as the XT's DISK screens reach it; v610)
constexpr uint32_t kPath = xtfw::kSamp;
constexpr char kPathText[] = "A:\\WAVE.WAV", kLoadPath[] = "A:\\001 WAVE.WAV", kImportFolder[] = "B:\\IMPORT\\";

// A failed call's error and where it was called from (its PR)
std::string failedAt(const Sh4& c) {
    char from[24];
    std::snprintf(from, sizeof from, " (pr %08x)", c.pr);
    return c.error() + from;
}

// The wave truncated by rom.2's edit engine, as the screen's EXECUTE runs it; false, and why (the XT's answer), if it
// refuses or a call fails
bool truncate(Sh4& c, const XtWaveCut& cut, std::string* why) {
    uint32_t given = 0;
    const auto from = (uint32_t)cut.from, to = (uint32_t)cut.to;
    bool ran = c.call(kEdit.make, { kEdit.engine, kWave, kEdit.truncate }, xtfw::kStack);
    ran = ran && c.call(kEdit.range, { kEdit.engine, from, to, from }, xtfw::kStack, &given);
    const bool takes = (int32_t)given == kEditGiven;
    ran = ran && (!takes || (c.call(kEdit.run, { kEdit.engine }, xtfw::kStack) &&
                             c.call(kEdit.finish, { kEdit.engine }, xtfw::kStack)));
    if (ran && takes) return true;
    if (why) *why = ran ? "the XT refuses the Truncate: " + std::to_string((int32_t)given)
                        : "the firmware's Truncate failed: " + failedAt(c);
    return false;
}

// The wave encoded by rom.2's Encode EXECUTE, as the screen runs it, its job run here; false, and why, if a call
// fails, EXECUTE refuses or the driver doesn't finish
bool encode(Sh4& c, const XtWaveEncode& e, std::string* why) {
    int32_t driver = 0;
    c.hook(kEncodeJob.queue, [](Sh4& s) { s.ret(0); });
    c.hook(kEncodeJob.vpscWriter, [&driver](Sh4& s) { driver = (int32_t)s.rd32(kEncodeJob.result); });   // watched
    const auto depth = (uint32_t)e.depth;
    bool ran = c.call(kEncode.open, { kEncode.screen, kWave }, xtfw::kStack);
    ran = ran && c.call(kEncode.detect, { kEncode.screen, depth }, xtfw::kStack);
    for (const XtFwEventEdit& edit : e.events)   // the screen detects again after each, its list's refresh: nothing written
        ran = ran && c.call(edit.add ? kEncode.add : kEncode.remove, { kEncode.screen, edit.at }, xtfw::kStack);
    const uint32_t choice = e.type == 1 ? 1 : e.type == 3 ? 2 : 3;
    uint32_t executed = 0;
    ran = ran && c.call(kEncode.execute, { kEncode.screen, choice }, xtfw::kStack, &executed);
    const bool queued = ran && executed == 1;
    ran = ran && (!queued || c.call(kEncode.job, { c.rd32(kEncode.object) }, xtfw::kStack));
    ran = ran && c.call(kEncode.close, { kEncode.screen }, xtfw::kStack);
    c.unhook(kEncodeJob.vpscWriter);
    if (ran && queued && driver == kEncodeJob.done) return true;
    if (why) *why = !ran ? "the firmware's encode failed: " + failedAt(c)
                         : !queued ? "the XT refuses the encode: " + std::to_string((int32_t)executed)
                                   : "the XT's encode didn't finish: " + std::to_string(driver);
    return false;
}

// The wave's four loop points set by rom.2's setter, each as its screen sets it; false, and why, if a call fails
bool setLoops(Sh4& c, const XtWaveLoops& l, std::string* why) {
    struct Set { long frame; uint32_t end, backward; };
    const std::array<Set, 4> sets { { { l.loopStart, 0, 0 }, { l.loopEnd, 1, 0 }, { l.bwdEnd, 0, 1 },
                                      { l.bwdStart, 1, 1 } } };
    c.wr32(kLoopSet.numberWord, kNumber);
    for (const Set& s : sets) {
        if (c.call(kLoopSet.at, { kLoopSet.numberWord, (uint32_t)s.frame, s.end, s.backward }, xtfw::kStack)) continue;
        if (why) *why = "the firmware's loop setter failed: " + c.error();
        return false;
    }
    return true;
}

// A machine whose store holds `in`'s file as the harness's one wave, put there by `in`'s loader; none (and why) with no
// image or a refusal.  `in` must outlive it
std::unique_ptr<xtfw::Machine> loadedMachine(xtfw::WaveIn& in, std::string* why) {
    auto m = std::make_unique<xtfw::Machine>(xtFwRomPath(), in.bytes.size() / 2);
    if (!m->ok) {
        fail(why, "no firmware image");
        return nullptr;
    }
    if (!xtfw::loadIntoStore(m->cpu, in, kNumber, why)) return nullptr;
    return m;
}

// The loader Import Files picks for `fileName`, by its extension; none (and why) for one no loader takes (v703:
// xtFwWaveFile's as xtFwImportWave's)
std::optional<uint32_t> loaderOfName(const std::string& fileName, std::string* why) {
    const auto loader = xtfw::loaderFor(std::filesystem::path(fileName).extension().string());
    if (!loader) fail(why, ("no loader for " + fileName).c_str());
    return loader;
}
} // namespace

bool xtFwWriteWaveOn(Sh4& c, uint32_t key, std::vector<uint8_t>& file, std::string* why) {
    c.unhook(kWriter);
    return xtfw::runWriter(c, { kWriter, kPath, kPathText, key }, file, why);
}

bool xtFwImportWave(const std::vector<uint8_t>& bytes, const std::string& fileName, std::vector<uint8_t>* file,
                    std::string* why) {
    const auto loader = loaderOfName(fileName, why);
    if (!loader) return false;
    xtfw::WaveIn in { bytes, std::string(kImportFolder) + fileName, 0, *loader };
    const auto m = loadedMachine(in, why);
    if (!m) return false;
    if (file) file->clear();
    return !file || xtFwWriteWaveOn(m->cpu, kNumber, *file, why);
}

bool xtFwWaveFile(const std::vector<uint8_t>& wave, std::vector<uint8_t>& file, std::string* why,
                  const XtWaveEdits& edits, const std::string& fileName) {
    file.clear();
    const auto loader = loaderOfName(fileName, why);
    if (!loader) return false;
    xtfw::WaveIn in { wave, kLoadPath, 0, *loader };   // the low page mapped by the load (v607)
    const auto m = loadedMachine(in, why);
    if (!m) return false;
    Sh4& c = m->cpu;
    uint32_t type = 0;
    if (!c.call(kTypeOf, { kNumber }, xtfw::kStack, &type)) return fail(why, "the wave's type unread");
    // [HW] open: rom.2's Truncate takes a wave's audio through the data block's +0x1c, which on a band wave its load
    // has put the bands over (band 0 kept as samples): refused, until a capture says what the XT does
    if (edits.cut && xtWaveHasBands((int)type)) return fail(why, "a band wave's Truncate is open");
    if (edits.cut && !truncate(c, *edits.cut, why)) return false;       // v487: on the wave as loaded, as on the XT
    if (edits.loops && !setLoops(c, *edits.loops, why)) return false;   // v486: after it, as its screen sets them
    if (edits.encode && !encode(c, *edits.encode, why)) return false;   // v490: the loops as its opening finds them
    return xtFwWriteWaveOn(c, kNumber, file, why);
}
