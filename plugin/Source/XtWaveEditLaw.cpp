// The sample edits' law: XtWaveEditLaw.h (v726).
#ifdef XT_WAVEEDIT_MAIN
#include "XtWaveEditLaw.h"
#include <array>
#include <cfenv>

namespace {
constexpr long kClipboardLeast = 33;   // frames: 32 or fewer are an empty clipboard
constexpr long kNewWaveLeast = 33;     // bytes: a new wave of 32 or fewer is one the XT saves with no samples

// The SH-4's rounding, while the law's own floats are worked out; volatile keeps the compiler from folding them
struct ToZero {
    int saved = std::fegetround();
    ToZero() { std::fesetround(FE_TOWARDZERO); }
    ~ToZero() { std::fesetround(saved); }
};

int16_t scaled(int16_t sample, float by) {
    volatile float product = static_cast<float>(sample) * by;
    return static_cast<int16_t>(static_cast<int32_t>(product));   // a word's low half: past full scale it wraps
}

// Frames from … to of `w`, both kept, as a wave of their own
XtLawWave part(const XtLawWave& w, long from, long to) {
    return xtLawWave(w.channels, { w.pcm.begin() + from * w.channels, w.pcm.begin() + (to + 1) * w.channels });
}

// `w`'s samples in `channels`: a mono one twice, a stereo one's half sum, to zero
std::vector<int16_t> inChannels(const XtLawWave& w, int channels) {
    if (w.channels == channels) return w.pcm;
    std::vector<int16_t> out;
    for (long i = 0; i < w.frames(); ++i) {
        const auto at = static_cast<size_t>(i * w.channels);
        const int left = w.pcm[at], right = w.pcm[at + static_cast<size_t>(w.channels) - 1];
        out.insert(out.end(), static_cast<size_t>(channels), static_cast<int16_t>((left + right) / 2));
    }
    return out;
}

// ── Each function, once it isn't refused: the case, its wave to change, and all that comes out ───────────────────────

void cut(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    const long from = c.op.from, to = c.op.to, gone = to - from + 1;
    r.clipboard = part(w, from, to);
    // [FW] 0x894a9f90: the rest moves down from Edit End itself, one frame short: the region's last frame stays, and
    // the wave's last goes
    w.pcm.erase(w.pcm.begin() + from * w.channels, w.pcm.begin() + to * w.channels);
    w.pcm.resize(w.pcm.size() - static_cast<size_t>(w.channels));
    const XtLawSpan was = w.forward;
    if (was.start >= to) w.forward = was.movedBy(-gone);
    else if (from <= was.start || (from < was.end && was.end <= to)) w.forward = w.whole();
    else if (from < was.end) w.forward.end -= gone;
}

void truncate(const XtLawCase& c, XtLawWave& w, XtLawResult&) {
    const XtLawSpan was = w.forward;
    w = part(w, c.op.from, c.op.to);
    if (c.op.from < was.start && was.end < c.op.to) w.forward = was.movedBy(-c.op.from);
}

void copy(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    r.clipboard = part(w, c.op.from, c.op.to);
}

void clear(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    copy(c, w, r);
    std::fill(w.pcm.begin() + c.op.from * w.channels, w.pcm.begin() + (c.op.to + 1) * w.channels, int16_t { 0 });
}

void paste(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    const std::vector<int16_t> clip = inChannels(*c.clipboard, w.channels);
    const long at = c.op.current, end = at + c.clipboard->frames();
    w.pcm.resize(static_cast<size_t>(std::max(w.frames(), end) * w.channels));
    std::copy(clip.begin(), clip.end(), w.pcm.begin() + at * w.channels);
    const bool meets = at <= w.forward.end && w.forward.start <= end;
    if (meets && (at <= w.forward.start || w.forward.end <= end)) w.forward = w.whole();
    r.regionAt(at, c.clipboard->frames());
}

void putIn(const XtLawCase& c, XtLawWave& w, XtLawResult& r, const std::vector<int16_t>& samples) {
    const long at = c.op.current, added = static_cast<long>(samples.size()) / w.channels;
    w.pcm.insert(w.pcm.begin() + at * w.channels, samples.begin(), samples.end());
    if (at < w.forward.start) w.forward = w.forward.movedBy(added);
    else if (at < w.forward.end) w.forward.end += added;
    r.regionAt(at, added);
}

void insert(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    putIn(c, w, r, inChannels(*c.clipboard, w.channels));
}

void zeroInsert(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    putIn(c, w, r, std::vector<int16_t>(static_cast<size_t>(c.op.value) * static_cast<size_t>(w.channels)));
}

void lrMix(const XtLawCase&, XtLawWave& w, XtLawResult&) {
    w.pcm = inChannels(w, 1);
    w.channels = 1;
}

void trim(const XtLawCase& c, XtLawWave& w, XtLawResult&) {
    const long frames = w.frames();
    const long length = std::max(1L, frames < 2L * c.op.value ? frames / 2 : c.op.value);
    const ToZero rounding;
    volatile float step = 1.0f / static_cast<float>(length);
    volatile float gain = 0.0f;
    size_t start = 0;
    auto end = static_cast<size_t>((frames - 1) * w.channels);   // the last frame's left: its right is never reached
    for (long i = 0; i < length; ++i) {
        for (int ch = 0; ch < w.channels; ++ch, ++start) w.pcm[start] = scaled(w.pcm[start], gain);
        for (int ch = 0; ch < w.channels; ++ch, --end) w.pcm[end] = scaled(w.pcm[end], gain);
        gain = gain + step;
    }
}

void normalize(const XtLawCase& c, XtLawWave& w, XtLawResult&) {
    const auto first = static_cast<size_t>(c.op.from * w.channels), end = static_cast<size_t>(c.op.to * w.channels);
    int16_t peak = 1;
    for (size_t i = first; i < end; ++i) {   // the last frame left out; -32768 is a peak no word holds: it starts again
        const int up = std::max<int>(w.pcm[i], peak);
        peak = static_cast<int16_t>(std::max(up, -static_cast<int>(w.pcm[i])));
    }
    const ToZero rounding;
    volatile float share = static_cast<float>(std::min(c.op.value, 100)) / 100.0f;
    volatile float full = 32768.0f / static_cast<float>(peak);
    volatile float gain = share * full;
    for (size_t i = first; i < end; ++i) w.pcm[i] = scaled(w.pcm[i], gain);
}

void reverse(const XtLawCase& c, XtLawWave& w, XtLawResult&) {
    const auto at = [&w](long frame, long ch) { return w.pcm.begin() + frame * w.channels + ch; };
    for (long i = 0; i < (c.op.to - c.op.from) / 2; ++i)   // of an even count the middle two stay
        for (long ch = 0; ch < w.channels; ++ch) std::iter_swap(at(c.op.from + i, ch), at(c.op.to - i, ch));
}

void region(const XtLawCase& c, XtLawWave& w, XtLawResult& r) {
    const XtLawWave taken = part(w, c.op.from, c.op.to);
    std::vector<int16_t> all = c.other ? c.other->pcm : std::vector<int16_t>();
    const int channels = c.other ? c.other->channels : taken.channels;
    const std::vector<int16_t> samples = inChannels(taken, channels);
    all.insert(all.end(), samples.begin(), samples.end());
    r.other = xtLawWave(channels, std::move(all));
}

using Does = void (*)(const XtLawCase&, XtLawWave&, XtLawResult&);
constexpr std::array<Does, kXtWaveFunctions> kDoes { cut,        truncate, copy, clear,     paste,   insert,
                                                     zeroInsert, lrMix,    trim, normalize, reverse, region };

XtWaveRefusal refusalOf(const XtLawCase& c) {
    using enum XtWaveFunction;
    const XtWaveFunction f = c.op.function;
    if (c.op.to < c.op.from) return XtWaveRefusal::outOfRange;
    const bool needsTwo = f == cut || f == truncate || f == copy || f == clear || f == region;
    if (needsTwo && c.op.to == c.op.from) return XtWaveRefusal::outOfRange;
    if (f == zeroInsert && c.op.value < 1) return XtWaveRefusal::outOfRange;
    if (f == lrMix && c.wave.channels != 2) return XtWaveRefusal::outOfRange;
    const bool pastes = f == paste || f == insert;
    const bool empty = !c.clipboard || c.clipboard->frames() < kClipboardLeast;
    return pastes && empty ? XtWaveRefusal::clipboardEmpty : XtWaveRefusal::none;
}
} // namespace

XtLawWave xtLawWave(int channels, std::vector<int16_t> pcm) {
    XtLawWave w { channels, std::move(pcm), {}, {} };
    w.backward = w.forward = w.whole();
    return w;
}

XtLawResult xtWaveEditLaw(const XtLawCase& c) {
    XtLawResult r { c.wave, std::nullopt, std::nullopt, c.op.from, c.op.to, c.op.current, refusalOf(c) };
    if (r.refused != XtWaveRefusal::none) return r;
    kDoes[static_cast<size_t>(c.op.function)](c, r.wave, r);
    if (r.clipboard && r.clipboard->frames() < kClipboardLeast) r.clipboard.reset();
    const bool newShort = r.other && !c.other && 2 * static_cast<long>(r.other->pcm.size()) < kNewWaveLeast;
    if (r.wave.frames() == 0 || newShort) r.refused = XtWaveRefusal::tooShort;
    if (c.op.function != XtWaveFunction::region) r.wave.backward = r.wave.whole();
    for (long* point : { &r.from, &r.to, &r.current, &r.wave.forward.start, &r.wave.forward.end })
        *point = std::clamp(*point, 0L, r.wave.last());
    return r;
}
#endif
