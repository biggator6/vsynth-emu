#pragma once
// Sound Shaper's Virtual Pad (v743; Owner's Manual p. 41; HARDWARE_FIRMWARE.md {#shaper-pad}): two squares one over
// the other, XY1 and XY2, each with a rim on two of its sides.  Inside, a finger moves both of a pad's values by
// as much as it moves; on a rim it sets one of them where it is.  A touch goes to each pad whose button is on, and
// to one that's off only by its rims.  Ported from rom.2's window and its two pads [FW 0x893bf210 to 0x893bfd40,
// 0x893be540 to 0x893beaa0], in the window's own points.
#include "XtShaper.h"
#include <optional>

struct XtShaperPoint {
    int x = 0, y = 0;
};

inline constexpr int kXtShaperPadW = 226, kXtShaperPadH = 240;    // what holds both squares
inline constexpr int kXtShaperPadSize = 200, kXtShaperPadInner = 177;   // [FW 0x893bf210] a square, and less its rim

// Values for a pad's two knobs, one that doesn't change none
struct XtShaperPadSent {
    std::optional<int> x, y;
    bool any() const { return x || y; }
};

class XtShaperPad {
public:
    XtShaperPad() = default;
    // `pad` 0 for XY1, 1 for XY2; x and y its knobs' values now
    XtShaperPad(const XtShaperPadSetup& setup, int pad, int x, int y);

    XtShaperPadSent down(XtShaperPoint p);
    XtShaperPadSent move(XtShaperPoint p);
    void up() { held_ = moving_ = xRim_ = yRim_ = false; }
    bool rimAt(XtShaperPoint p) const { return inBox(p) && !inside(p); }

    int x() const { return value_[0]; }
    int y() const { return value_[1]; }
    bool held() const { return held_; }
    bool xRim() const { return xRim_; }
    bool yRim() const { return yRim_; }
    // Where a value is along its axis, 0 to 1; below 0 or above 1 for one past the pad's limits (its arrow)
    double xAt() const { return along(0); }
    double yAt() const { return along(1); }
    int left() const { return left_; }
    int top() const { return top_; }
    bool flipped() const { return flipped_; }   // XY2's rims are at its left and top, XY1's at its right and bottom

private:
    struct Limits {
        int min = 0, max = 0;
    };
    using Pair = std::array<std::optional<int>, 2>;   // X, Y
    int left_ = 0, top_ = 0;
    bool flipped_ = false, held_ = false, moving_ = false, xRim_ = false, yRim_ = false;
    std::array<Limits, 2> limits_ {};
    std::array<int, 2> value_ {}, from_ {};
    Pair last_ {};
    bool inBox(XtShaperPoint p) const;
    bool inside(XtShaperPoint p) const;
    Pair valuesAt(XtShaperPoint p) const;
    int moved(size_t axis, int by) const;
    double along(size_t axis) const;
};

// The window: both pads by their buttons
class XtShaperPads {
public:
    std::array<XtShaperPad, kXtShaperPads> pad;
    std::array<bool, kXtShaperPads> on {};
    using Sent = std::array<XtShaperPadSent, kXtShaperPads>;
    Sent down(XtShaperPoint p);
    Sent move(XtShaperPoint p);
    void up();

private:
    template <class Act>
    Sent each(XtShaperPoint p, Act act);
};
