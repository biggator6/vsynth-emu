#pragma once
// Sound Shaper (v743; Owner's Manual pp. 40, 41, 77, 78; HARDWARE_FIRMWARE.md {#sound-shaper}): a template is a
// patch and a setup of 56 bytes, which names eight knobs and eight switches out of rom.2's two lists, and what
// the Virtual Pad moves.  The lists give each a patch parameter by ID, its line (which COSM) and its names; the
// effects' main parameters are rom.2's too, by each effect's Type.  Read from the user's rom.2 at run time.
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

inline constexpr int kXtShaperControls = 8;    // of each kind
inline constexpr int kXtShaperPads = 2;        // XY1, XY2
inline constexpr int kXtShaperNoAssign = 0x138e;   // [FW] the ID of a control that does nothing
inline constexpr size_t kXtShaperBytes = 56;

// A row of either list: a patch parameter
struct XtShaperControl {
    int id = kXtShaperNoAssign;
    std::optional<int> line;   // the COSM's, 0 or 1; none for a parameter that has none
    std::string name, label;
};

struct XtShaperPadSetup {
    std::optional<int> x, y;   // which of the eight knobs
    int xMin = 0, xMax = 0, yMin = 0, yMax = 0;
    bool on = false;           // its button, XY1 or XY2
};

struct XtShaperSetup {
    std::array<int, kXtShaperControls> knobs {}, switches {};   // rows of the lists
    std::array<XtShaperPadSetup, kXtShaperPads> pads {};
};

// An effect's main parameters by its Type, a parameter that isn't there kXtShaperNoAssign
struct XtShaperEffect {
    std::array<int, 3> ids { kXtShaperNoAssign, kXtShaperNoAssign, kXtShaperNoAssign };
    std::array<std::string, 3> names;
};

struct XtShaperLists {
    std::vector<XtShaperControl> knobs, switches;
    std::vector<XtShaperEffect> mfx, chorus, reverb;   // by Type; Reverb's first is its Send
    // The four knobs whose name goes by what the OSC's wave makes of them, that name by xtShaperWaveKind
    struct ByWave {
        int row = 0, osc = 0;
        std::array<std::string, 5> labels;
    };
    std::array<ByWave, 4> byWave;
};

// The lists; false, and why, for a file that isn't rom.2
[[nodiscard]] bool xtShaperLists(const std::string& rom, XtShaperLists& out, std::string* why = nullptr);
// A template's setup, a row past the lists' ends made row 0 as the XT makes it; none for one of another size
[[nodiscard]] std::optional<XtShaperSetup> xtShaperSetup(const std::vector<uint8_t>& bytes);
// [FW 0x8937cc80] what an analog OSC's Waveform (0 to 13) and Sub OSC Octave make its PW and Fat do
int xtShaperWaveKind(int waveform, int subOctave);
// A knob's label for OSCs of these kinds
const std::string& xtShaperLabel(const XtShaperLists& lists, int row, const std::array<int, 2>& waveKinds);
