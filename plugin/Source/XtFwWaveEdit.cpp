// The SAMPLE Edit screen's EXECUTE run on a wave: XtFwWaveEdit.h (v726).
#include "XtFwWaveEdit.h"
#include "XtFwMachine.h"
#include "XtFwWaveFile.h"
#include "XtFwWaveLoad.h"
#include <algorithm>
#include <map>

namespace {
// [FW] the edit window's EXECUTE (function), past its wait for the screen (0x89380dc0): 1 when done
constexpr uint32_t kExecute = 0x89380e00;
// [FW] the engine's global, which EXECUTE reads, and the "EXECUTE anyway" answer it takes at -4, left unanswered
constexpr uint32_t kEngineAt = 0x899687c4, kEngine = xtfw::kSamp + 0xc0, kAnywayAt = 0x8985b928;
// [FW] what of the screen it calls: a value read (screen, ID, …) and set (…, the value on the stack), the message at a
// refusal (the engine's answer), "Processing...", its wait, and the question at -4
struct Screen { uint32_t get, set, refused, message, wait, ask; };
constexpr Screen kScreen { 0x8937ce90, 0x8937ced0, 0x89381fd0, 0x8934cd10, 0x89310b30, 0x8934c570 };
// [FW] the screen's values by ID: the wave's number, Region's, Current, the four loop points in the loop setter's order,
// Edit Start and End, and each length
constexpr int kWaveId = 0x139a, kOtherId = 0x139b, kCurrentId = 0x139c, kLoopIds = 0x139d, kLoops = 4;
constexpr int kFromId = 0x13a1, kToId = 0x13a2, kTrimId = 0x13a9, kNormalizeId = 0x13aa, kZeroId = 0x13ab;
// [FW] the loop setter every set of a loop point ends in (XtFwWaveFile.cpp): (&key, frame, which end, the backward's)
constexpr uint32_t kLoopSetter = 0x894a4e30, kLoopKeyAt = xtfw::kSamp + 0x80;
// [FW] a wave's frames (key); a new wave made (the store's override, key, frames, 1 for stereo), as the store's init
// makes the clipboard's, of 32 frames
constexpr uint32_t kFramesOf = 0x8949e790, kNewWave = 0x894a2930, kOverride = 0x89ce87f8, kClipboardFrames = 32;
// The store's keys: the wave edited, Region's other, and rom.2's own for the clipboard
constexpr uint32_t kWave = 0, kOther = 1;
constexpr uint32_t kWaveKey = xtfw::waveKey(1), kOtherKey = xtfw::waveKey(2), kClipboardKey = 0x1000000;
constexpr char kWavePath[] = "A:\\001 WAVE.WAV", kOtherPath[] = "A:\\002 WAVE.WAV", kClipPath[] = "A:\\CLIP.WAV";
constexpr size_t kStereoFrameBytes = 4;

using Values = std::map<int, long>;

bool failedCall(const Sh4& c, const std::string& what, std::string* why) {
    if (why) *why = what + ": " + c.error();
    return false;
}

// EXECUTE's reads and sets of the screen answered from `values`, a loop point's set given to rom.2's setter, and its
// refusal kept in `refused`
void answerScreen(Sh4& c, Values& values, int& refused) {
    c.hook(kScreen.get, [&values](Sh4& s) { s.ret(static_cast<uint32_t>(values[static_cast<int16_t>(s.r[5])])); });
    c.hook(kScreen.set, [&values](Sh4& s) {
        const int id = static_cast<int16_t>(s.r[5]);
        const uint32_t value = s.rd32(s.r[15]);
        values[id] = static_cast<int32_t>(value);
        s.ret(value);
        if (id < kLoopIds || id >= kLoopIds + kLoops) return;
        const uint32_t point = static_cast<uint32_t>(id - kLoopIds);
        s.r[4] = kLoopKeyAt;
        s.r[5] = value;
        s.r[6] = point == 1 || point == 3;
        s.r[7] = point >= 2;
        s.pc = kLoopSetter;   // which returns to the set's caller
    });
    c.hook(kScreen.refused, [&refused](Sh4& s) {
        refused = static_cast<int32_t>(s.r[4]);
        s.ret(0);
    });
    c.hook(kScreen.ask, [&refused](Sh4& s) {
        refused = static_cast<int>(XtWaveRefusal::noClipboard);
        s.ret(0);
    });
    c.hook(kScreen.message, [](Sh4& s) { s.ret(0); });
    c.hook(kScreen.wait, [](Sh4& s) { s.ret(0); });
}

// The clipboard as rom.2's init leaves it, or `file` in it
bool putClipboard(Sh4& c, xtfw::WaveIn* file, std::string* why) {
    if (file) return xtfw::loadBeside(c, *file, kClipboardKey, why);
    return c.call(kNewWave, { kOverride, kClipboardKey, kClipboardFrames, 0 }, xtfw::kStack) ||
           failedCall(c, "the clipboard wasn't made", why);
}

// Wave `key` written by the XT's writer; one of so few frames that it leaves the samples out (a data block of 0x20 bytes
// or fewer, 0x8949ea30) is refused, as no load takes the file
bool writeWhole(Sh4& c, uint32_t key, std::vector<uint8_t>& file, XtWaveEdited& out, std::string* why) {
    if (!xtFwWriteWaveOn(c, key, file, why)) return false;
    XtWaveFile read;
    if (xtWaveRead(file.data(), file.size(), read)) return true;
    out.refused = XtWaveRefusal::tooShort;
    if (why) *why = "the wave would be too short to save";
    return false;
}

// The waves the edit made or changed, and the clipboard's: one too short for a file is one Paste finds empty
bool writeAfter(Sh4& c, XtWaveFunction f, XtWaveEdited& out, std::string* why) {
    if (!writeWhole(c, kWaveKey, out.wave, out, why)) return false;
    if (f == XtWaveFunction::region) return writeWhole(c, kOtherKey, out.other.emplace(), out, why);
    if (f != XtWaveFunction::cut && f != XtWaveFunction::copy && f != XtWaveFunction::clear) return true;
    uint32_t frames = 0;
    if (!c.call(kFramesOf, { kClipboardKey }, xtfw::kStack, &frames)) return failedCall(c, "the clipboard unread", why);
    return frames <= kClipboardFrames || xtFwWriteWaveOn(c, kClipboardKey, out.clipboard.emplace(), why);
}

size_t bytesOf(const std::vector<uint8_t>* file) {
    return file ? file->size() : 0;
}
} // namespace

bool xtFwWaveEdit(const XtWaveEditFiles& files, const XtWaveEditOp& op, XtWaveEdited& out, std::string* why) {
    out = {};
    if (!files.wave) return false;
    static const std::vector<uint8_t> none;
    xtfw::WaveIn wave { *files.wave, kWavePath };
    xtfw::WaveIn clip { files.clipboard ? *files.clipboard : none, kClipPath };
    xtfw::WaveIn other { files.other ? *files.other : none, kOtherPath };
    const size_t silence = op.function == XtWaveFunction::zeroInsert ? kStereoFrameBytes * std::max(op.value, 0) : 0;
    const size_t edited = bytesOf(files.clipboard) + bytesOf(files.other) + silence;
    const auto m = xtfw::machineHolding(wave, kWaveKey, why, edited);
    if (!m) return false;
    Sh4& c = m->cpu;
    if (files.other && !xtfw::loadBeside(c, other, kOtherKey, why)) return false;
    if (!putClipboard(c, files.clipboard ? &clip : nullptr, why) || !xtfw::openForEdit(c, kWave, why)) return false;

    XtWaveFile was;
    if (!xtFwWriteWaveOn(c, kWaveKey, out.wave, why) || !xtWaveRead(out.wave.data(), out.wave.size(), was, why))
        return false;
    Values values { { kWaveId, kWave }, { kOtherId, kOther }, { kCurrentId, op.current }, { kFromId, op.from },
                    { kToId, op.to }, { kTrimId, op.value }, { kNormalizeId, op.value }, { kZeroId, op.value },
                    { kLoopIds, static_cast<long>(was.loopStart) }, { kLoopIds + 1, static_cast<long>(was.loopEnd) } };
    int refused = 0;
    answerScreen(c, values, refused);
    c.wr32(kEngineAt, kEngine);
    c.wr32(kAnywayAt, 0);
    c.wr32(kLoopKeyAt, kWaveKey);
    if (!c.call(kExecute, { static_cast<uint32_t>(op.function) }, xtfw::kStack))
        return failedCall(c, "the firmware's edit failed", why);
    out.refused = static_cast<XtWaveRefusal>(refused);
    if (refused != 0) {
        if (why) *why = "the XT refuses the edit: " + std::to_string(refused);
        return false;
    }
    uint32_t frames = 0;
    if (!c.call(kFramesOf, { kWaveKey }, xtfw::kStack, &frames)) return failedCall(c, "the wave's frames unread", why);
    const long last = std::max(0L, static_cast<long>(frames) - 1);
    const auto held = [&](int id) { return std::clamp(values[id], 0L, last); };   // as the screen's set holds a point
    out.from = held(kFromId);
    out.to = held(kToId);
    out.current = held(kCurrentId);
    return writeAfter(c, op.function, out, why);
}
