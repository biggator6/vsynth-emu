#pragma once
// A wave edited as the XT's SAMPLE Edit screen edits one (v726): its EXECUTE (0x89380e00) run whole in the interpreter,
// so each of the twelve functions, what it does to both loops, to Edit Start, End and Current, to the clipboard and to
// the encode, and each refusal, is rom.2's own.  The wave, the clipboard and Region's other wave go in and come out as
// V-Synth .wav files (XtFwWaveFile.h).  HARDWARE_FIRMWARE.md {#sample-edit}.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// [FW] the functions by rom.2's numbers (ID 0x13a8), the manual's order [MAN pp. 116-117]
enum class XtWaveFunction : uint32_t {
    cut, truncate, copy, clear, paste, insert, zeroInsert, lrMix, trim, normalize, reverse, region
};
inline constexpr int kXtWaveFunctions = 12;

// [FW] why EXECUTE did nothing: the edit engine's answers (0x894a8b80), as the screen's messages have them (0x89381fd0)
enum class XtWaveRefusal : int {
    none = 0,
    noWave = -1,          // "Sample Doesn't Exist"
    outOfRange = -2,      // the region empty or backwards, Zero Insert's length 0, LR-Mix on a mono wave
    clipboardEmpty = -3,  // "Copy Buffer Empty": none, or one of 32 frames or fewer (0x894a8ce0)
    noClipboard = -4,     // no room left to keep the region cut or copied, where the screen asks EXECUTE or CANCEL
    storeFull = -5,
    tooShort = 1          // ours: the XT would save a wave of it with no samples (its writer, 0x894a43b0)
};

struct XtWaveEditOp {
    XtWaveFunction function = XtWaveFunction::truncate;
    long from = 0, to = 0, current = 0;   // Edit Start and End, both in the region, and Current; in frames
    int value = 0;                        // Zero Insert's and Trim's length in frames, Normalize's percent
};
// What an edit is made on: each a file any of the XT's .wav loads takes
struct XtWaveEditFiles {
    const std::vector<uint8_t>* wave = nullptr;
    const std::vector<uint8_t>* clipboard = nullptr;   // Paste's and Insert's; none, an empty one
    const std::vector<uint8_t>* other = nullptr;       // Region's, which it is added to the end of; none, a new wave
};
struct XtWaveEdited {
    std::vector<uint8_t> wave;                     // the wave after it
    std::optional<std::vector<uint8_t>> clipboard; // what Cut, Copy and Clear put in it; none, so few frames it's empty
    std::optional<std::vector<uint8_t>> other;     // Region's wave
    long from = 0, to = 0, current = 0;            // Edit Start, End and Current after it
    XtWaveRefusal refused = XtWaveRefusal::none;
};
// `op` made on `files`; false, and why, where it is refused (`out.refused`) or the firmware fails.  Nothing of `files`
// is changed.  The interpreter's time: 5 minutes of stereo take seconds, so not for the message thread
bool xtFwWaveEdit(const XtWaveEditFiles& files, const XtWaveEditOp& op, XtWaveEdited& out, std::string* why = nullptr);
