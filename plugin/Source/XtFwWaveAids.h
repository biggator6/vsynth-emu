#pragma once
// The aids of the XT's SAMPLE Edit and Loop screens (v729; [MAN pp. 114-118]): Adjust and Zero Cross Search, which move
// one point to its neighbour or to where the wave passes through zero, Length Lock on both, and Original Tempo from the
// loop's length, its time signature, measures and beats.  Each is rom.2's own button run in the interpreter on the
// points and the samples.  Length Lock on a point set to a frame (a drag's, so no time for the interpreter) is worked
// out here, held to the screens' setters by xt_waveaids.  HARDWARE_FIRMWARE.md {#sample-edit-aids}.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// [FW] the screens by rom.2's numbers, and which point of one its buttons move.  On the backward loop's screen the start
// is the later frame, where that loop begins
enum class XtWaveScreen : uint16_t { edit = 0x14f, forward = 0x150, backward = 0x151 };
enum class XtWaveChosen : uint16_t { start, end, current };

struct XtWavePoints {
    long from = 0, to = 0, current = 0;            // Edit Start and End, and Current; every point a frame of the wave
    std::array<long, 2> forward {}, backward {};   // each loop's, its earlier frame first
    long last = 0;                                 // the wave's last frame
    bool operator==(const XtWavePoints&) const = default;
};
struct XtWaveMove {
    XtWaveScreen screen = XtWaveScreen::edit;
    XtWaveChosen chosen = XtWaveChosen::start;
    bool earlier = false;   // the button's way: left, or right
    bool locked = false;    // Length Lock
};
// The wave's samples, its channels interleaved
struct XtWaveSamples {
    const std::vector<int16_t>& pcm;
    int channels = 1;
};
// The points after the button; as they were where the XT moves nothing.  None, and why, if the firmware fails
std::optional<XtWavePoints> xtFwWaveAdjust(const XtWavePoints& at, const XtWaveMove& move, std::string* why = nullptr);
std::optional<XtWavePoints> xtFwWaveZeroCross(const XtWavePoints& at, const XtWaveMove& move, const XtWaveSamples& wave,
                                              std::string* why = nullptr);

// [FW] a loop's length as the screen counts it: Sign, Meas and Beat, each in the range the screen gives it
struct XtWaveMeter {
    int beats = 4, unit = 1;      // Sign: 1 to 16 beats, of 1/2, 1/4, 1/8 or 1/16 (0 to 3)
    int measures = 1, beat = 0;   // Meas 0 to 99, Beat -15 to 30
    bool operator==(const XtWaveMeter&) const = default;
};
// Original Tempo × 10,000, 20 to 250, of a loop of `length` frames between its ends counted as `meter`
std::optional<long> xtFwWaveTempo(long length, const XtWaveMeter& meter, std::string* why = nullptr);
// The Meas and Beat the screen opens with: those nearest `tempo` (× 10,000) in `meter`'s Sign
std::optional<XtWaveMeter> xtFwWaveMeasures(long length, const XtWaveMeter& meter, long tempo,
                                            std::string* why = nullptr);

// A region's two ends, the earlier first, once one of them is set to `to` with Length Lock on: both moved as far, inside
// the wave
std::pair<long, long> xtWaveLocked(std::pair<long, long> ends, bool earlier, long to, long last);
