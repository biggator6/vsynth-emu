// Sound Shaper's Virtual Pad: see XtShaperPad.h (v743).
#include "XtShaperPad.h"
#include <algorithm>
#include <utility>

namespace {
constexpr std::array<XtShaperPoint, kXtShaperPads> kCorners { { { 25, 39 }, { 1, 15 } } };   // [FW 0x893bf210]
constexpr int kRim = kXtShaperPadSize - kXtShaperPadInner;
constexpr int kNoValue = -0x100;   // [FW 0x893beaa0] the firmware's word for an axis a point gives nothing on

// The firmware keeps a pad's values as 16-bit words
int padWord(int v) {
    return static_cast<int16_t>(v);
}

// [FW 0x893beaa0] the value `at` points along an axis; `rimAfter` when the square's rim comes after its inner part:
// on the rim the axis gives nothing, and past the other end its limit
std::optional<int> valueAlong(int at, int min, int max, bool rimAfter) {
    if (at < 0) return rimAfter ? std::optional<int>(min) : std::nullopt;
    if (at >= kXtShaperPadInner) return rimAfter ? std::nullopt : std::optional<int>(max);
    return padWord(min + at * (max - min) / (kXtShaperPadInner - 1));
}
} // namespace

XtShaperPad::XtShaperPad(const XtShaperPadSetup& setup, int pad, int x, int y)
    : left_(kCorners[static_cast<size_t>(pad)].x), top_(kCorners[static_cast<size_t>(pad)].y), flipped_(pad == 1),
      limits_ { { { setup.xMin, setup.xMax }, { setup.yMin, setup.yMax } } }, value_ { x, y } {}

bool XtShaperPad::inBox(XtShaperPoint p) const {
    return p.x >= left_ && p.x <= left_ + kXtShaperPadSize && p.y >= top_ && p.y <= top_ + kXtShaperPadSize;
}

// [FW 0x893be940] the square less its rims, its last line and column one point into them
bool XtShaperPad::inside(XtShaperPoint p) const {
    const int l = left_ + (flipped_ ? kRim : 0), t = top_ + (flipped_ ? kRim : 0);
    return p.x >= l && p.x <= l + kXtShaperPadInner && p.y >= t && p.y <= t + kXtShaperPadInner;
}

XtShaperPad::Pair XtShaperPad::valuesAt(XtShaperPoint p) const {
    const int foot = top_ + (flipped_ ? kXtShaperPadSize : kXtShaperPadInner) - 1;   // Y counts up from here
    return { valueAlong(padWord(p.x - left_ - (flipped_ ? kRim : 0)), limits_[0].min, limits_[0].max, !flipped_),
             valueAlong(padWord(foot - p.y), limits_[1].min, limits_[1].max, flipped_) };
}

// [FW 0x893be650] a value moved by `by`: kept to its limits if it's within them, let move freely if it isn't
int XtShaperPad::moved(size_t axis, int by) const {
    const auto [lo, hi] = std::minmax(limits_[axis].min, limits_[axis].max);
    const int was = value_[axis], to = padWord(was + by);
    return was >= lo && was <= hi ? std::clamp(to, lo, hi) : to;
}

double XtShaperPad::along(size_t axis) const {
    const Limits& l = limits_[axis];
    return l.max == l.min ? 0.0 : static_cast<double>(value_[axis] - l.min) / (l.max - l.min);
}

XtShaperPadSent XtShaperPad::down(XtShaperPoint p) {   // [FW 0x893be540]
    if (!inBox(p)) return {};
    const Pair v = valuesAt(p);
    if (inside(p)) {
        for (size_t a = 0; a < v.size(); ++a) from_[a] = v[a].value_or(kNoValue);
        last_ = v;
        held_ = moving_ = true;
        return {};
    }
    if (!v[0] && !v[1]) return {};
    for (size_t a = 0; a < v.size(); ++a) value_[a] = v[a].value_or(value_[a]);
    xRim_ = xRim_ || v[0];
    yRim_ = yRim_ || v[1];
    moving_ = false;
    held_ = true;
    last_ = v;
    return { v[0], v[1] };
}

XtShaperPadSent XtShaperPad::move(XtShaperPoint p) {   // [FW 0x893be650]
    if (!held_) return {};
    Pair v = valuesAt(p);
    if (!v[0] && !v[1]) return {};
    if (moving_) {
        for (size_t a = 0; a < v.size(); ++a) {
            if (!v[a]) continue;
            value_[a] = moved(a, *v[a] - from_[a]);
            from_[a] = *v[a];
        }
        v = { value_[0], value_[1] };
    } else {
        if (inside(p)) return {};
        for (size_t a = 0; a < v.size(); ++a) value_[a] = v[a].value_or(value_[a]);
    }
    if (v == last_) return {};
    last_ = v;
    return { v[0], v[1] };
}

template <class Act>
XtShaperPads::Sent XtShaperPads::each(XtShaperPoint p, Act act) {   // [FW 0x893bfc60, 0x893bfd40]
    Sent sent;
    for (size_t i = 0; i < pad.size(); ++i)
        if (on[i] || pad[i].rimAt(p)) sent[i] = act(pad[i]);
    return sent;
}

XtShaperPads::Sent XtShaperPads::down(XtShaperPoint p) {
    return each(p, [p](XtShaperPad& a) { return a.down(p); });
}

XtShaperPads::Sent XtShaperPads::move(XtShaperPoint p) {
    return each(p, [p](XtShaperPad& a) { return a.move(p); });
}

void XtShaperPads::up() {   // [FW 0x893bfc30]
    for (XtShaperPad& a : pad) a.up();
}
