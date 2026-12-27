// The aids' law: XtWaveAidsLaw.h (v729).
#ifdef XT_WAVEAIDS_MAIN
#include "XtWaveAidsLaw.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr long kLoopLess = 15;   // a loop's ends nearer than 16 frames are refused
constexpr double kMinuteOfWholes = 44100.0 * 60.0 * 4.0 * 10000.0;   // a minute in frames, 1/10,000 BPM of whole notes
constexpr double kSlowest = 200000.0, kFastest = 2500000.0;

// The point a button moves, and where its region has one, the other end
struct Chosen {
    long* point;
    long* other = nullptr;   // none for Current
    bool earlierEnd = false;
    long least = 0;          // the ends may come no nearer than one frame past this many
};

Chosen chosenOf(XtWavePoints& at, const XtWaveMove& move) {
    if (move.chosen == XtWaveChosen::current) return { &at.current };
    const bool starts = move.chosen == XtWaveChosen::start;
    if (move.screen == XtWaveScreen::edit)
        return starts ? Chosen { &at.from, &at.to, true } : Chosen { &at.to, &at.from };
    if (move.screen == XtWaveScreen::forward)
        return starts ? Chosen { &at.forward[0], &at.forward[1], true, kLoopLess }
                      : Chosen { &at.forward[1], &at.forward[0], false, kLoopLess };
    return starts ? Chosen { &at.backward[1], &at.backward[0], false, kLoopLess }
                  : Chosen { &at.backward[0], &at.backward[1], true, kLoopLess };
}

// The point put at `to`, the other end with it when locked; false where it isn't allowed
bool put(XtWavePoints& at, const XtWaveMove& move, long to) {
    const Chosen c = chosenOf(at, move);
    const long was = *c.point;
    const bool towards = c.other && c.earlierEnd != move.earlier;   // the ends come nearer, unless locked
    if (c.other && move.locked) {
        const long other = *c.other + to - was;
        if (towards && (other < 0 || other > at.last)) return false;
        *c.other = std::clamp(other, 0L, at.last);
    } else if (towards && (c.earlierEnd ? to >= *c.other - c.least : to <= *c.other + c.least)) {
        return false;
    }
    *c.point = std::clamp(to, 0L, at.last);
    return true;
}

// Whether the wave passes from zero or under to zero or over at `frame`, each of its channels, and isn't silent there
bool risesAt(const XtWaveSamples& w, long frame) {
    bool silent = true;
    for (int ch = 0; ch < w.channels; ++ch) {
        const auto sample = [&](long f) {
            const long i = f * w.channels + ch;
            return f < 0 || i >= static_cast<long>(w.pcm.size()) ? 0 : int { w.pcm[static_cast<size_t>(i)] };
        };
        const int before = sample(frame - 1), here = sample(frame);
        if (before > 0 || here < 0) return false;
        silent = silent && before == 0 && here == 0;
    }
    return !silent;
}

// The frame Zero Cross goes to from `at`: the wave's length where none is after it, 0 where none is before.  To the
// right it begins two frames on, to the left one, two in a stereo wave
long crossingFrom(const XtWaveSamples& w, long at, bool earlier) {
    const long frames = static_cast<long>(w.pcm.size()) / w.channels;
    if (earlier) {
        for (long f = at - w.channels; at >= 2 && f > 0; --f)
            if (risesAt(w, f)) return f;
        return 0;
    }
    for (long f = at + 2; at < frames - 1 && f <= frames; ++f)
        if (risesAt(w, f)) return f;
    return frames;
}

// As the SH-4 leaves a sum in single precision: toward zero
double cut(double exact) {
    const float near = static_cast<float>(exact);
    return std::abs(static_cast<double>(near)) > std::abs(exact) ? std::nextafter(near, 0.0f) : near;
}

double unitOf(const XtWaveMeter& m) {
    return static_cast<double>(2 << m.unit);
}

// The places Adjust steps between, in order: the wave's ends, the screen's loop, Current and on the Edit screen its
// region; with Length Lock on, not the end that moves too
std::vector<long> placesOf(const XtWavePoints& at, XtWaveScreen screen, const long* tied) {
    const auto& loop = screen == XtWaveScreen::backward ? at.backward : at.forward;
    std::vector<const long*> points { &loop[0], &loop[1], &at.current };
    if (screen == XtWaveScreen::edit) points.insert(points.end(), { &at.from, &at.to });
    std::erase(points, tied);
    std::vector<long> places { 0, at.last };
    for (const long* point : points) places.push_back(*point);
    std::ranges::sort(places);
    return places;
}
} // namespace

XtWavePoints xtWaveAdjustLaw(XtWavePoints at, const XtWaveMove& move) {
    const Chosen c = chosenOf(at, move);
    const std::vector<long> places = placesOf(at, move.screen, move.locked ? c.other : nullptr);
    if (move.earlier) {
        const auto here = std::ranges::lower_bound(places, *c.point);
        if (here != places.begin()) put(at, move, *std::prev(here));
        return at;
    }
    const auto next = std::ranges::upper_bound(places, *c.point);
    if (next != places.end()) put(at, move, *next);
    return at;
}

XtWavePoints xtWaveZeroCrossLaw(XtWavePoints at, const XtWaveMove& move, const XtWaveSamples& wave) {
    const long was = *chosenOf(at, move).point;
    const long to = crossingFrom(wave, was, move.earlier);
    if (to == was || !put(at, move, to)) return at;
    const bool passed = std::min(was, to) <= at.current && at.current <= std::max(was, to);
    if (move.chosen == XtWaveChosen::start && passed) at.current = std::clamp(to, 0L, at.last);
    return at;
}

long xtWaveTempoLaw(long length, const XtWaveMeter& m) {
    const double beats = m.measures * m.beats + m.beat;
    const double aBeat = cut(cut(kMinuteOfWholes) / static_cast<double>(std::max(1L, length)));
    const double tempo = std::clamp(cut(cut(beats * aBeat) / unitOf(m)), kSlowest, kFastest);
    return static_cast<long>(tempo);
}

XtWaveMeter xtWaveMeasuresLaw(long length, const XtWaveMeter& m, long tempo) {
    constexpr double kMostMeasures = 99.0;
    const double wholes = cut(static_cast<double>(std::max(1L, length)) * static_cast<double>(tempo));
    const double beats = cut(cut(cut(wholes * unitOf(m)) / cut(kMinuteOfWholes)) + 0.5);
    const double measures = std::floor(cut(beats / m.beats));
    if (measures > kMostMeasures) return { m.beats, m.unit, 1, 0 };
    return { m.beats, m.unit, static_cast<int>(measures), static_cast<int>(beats) % m.beats };
}
#endif
