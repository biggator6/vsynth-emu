// The sampler between the two threads (XtSampling.h, v721)
#include "XtSampling.h"
#include <algorithm>
#include <climits>

namespace {
// The bus's frame (XtSynthBus.h's FrameWord): MAIN L and R, and MULTI's, which with no MFX comes back into MAIN as it is
constexpr int kFrameWords = 8, kMainAt = 0, kMultiAt = 4;
constexpr float kBusToWord = 1.0f / 16.0f;     // the frame is the XT's bus sixteen times (XtFxImage.h's frameGain)

constexpr float kDcStep = 1.0f / 512.0f;       // the chip's one-pole, as its answer to one sample shows it

int32_t wordFrom(float x) {   // to int32, held to its ends
    constexpr float kEnd = 2147483648.0f;
    if (x >= kEnd) return INT32_MAX;
    return x <= -kEnd ? INT32_MIN : static_cast<int32_t>(x);
}

// What each of a Sampling Type's two words takes of MAIN's L and R: STEREO, MIX, L, R
struct Share { float left, right; };
using TypeShares = std::array<Share, XtTake::kMeters>;
constexpr std::array<TypeShares, 4> kTypeShares { {
    { { { 1.0f, 0.0f }, { 0.0f, 1.0f } } },
    { { { 0.5f, 0.5f }, { 0.5f, 0.5f } } },
    { { { 1.0f, 0.0f }, { 1.0f, 0.0f } } },
    { { { 0.0f, 1.0f }, { 0.0f, 1.0f } } },
} };
}

XtTake::XtTake(const XtSampler::Setup& s, long mostFrames, bool outside, const Click& click)
    : setup(s),
      input(outside),
      samples(static_cast<size_t>(mostFrames * XtSampler::channelsOf(s.type))),
      ring(static_cast<size_t>(XtSampler::ringFrames(s.preTrigger) * XtSampler::channelsOf(s.type))) {
    metronome.setUp(click.setup, s.countIn, click.sound);
}

bool XtSampling::arm(const XtSampler::Setup& s, long mostFrames, bool input, const XtTake::Click& click) {
    auto made = std::make_unique<XtTake>(s, mostFrames, input, click);
    const XtSampler::Memory memory { made->samples.data(), static_cast<long>(made->samples.size()), made->ring.data() };
    if (!made->recorder.arm(s, memory)) return false;
    made->state.store(made->recorder.state(), std::memory_order_relaxed);
    given_.store(made.get());
    takes_.push_back(std::move(made));
    sweep();
    return true;
}

void XtSampling::ask(XtTake::Ask a) {
    if (XtTake* t = given_.load()) t->ask.store(a, std::memory_order_release);
}

void XtSampling::letGo() {
    given_.store(nullptr);
    sweep();
}

// Freed: every take that isn't the one given and that the audio thread doesn't say it touches.  `touched_` is said
// before `given_` is read again (before()), and `given_` changed before `touched_` is read here, all in one order, so
// one of the two threads always sees the other
void XtSampling::sweep() {
    const XtTake* const given = given_.load();
    const XtTake* const touched = touched_.load();
    std::erase_if(takes_, [&](const std::unique_ptr<XtTake>& t) { return t.get() != given && t.get() != touched; });
}

const XtTake* XtSampling::take() {
    sweep();
    XtTake* t = given_.load();
    if (t && t->stopped() && !t->whole) {
        t->recorder.finish();   // the audio thread's no more: it has said stopped, and plays it only once asked
        t->whole = true;
    }
    return t;
}

float XtSampling::meter(int side) {
    XtTake* t = given_.load();
    if (!t) return 0.0f;
    const int32_t most = t->peaks[static_cast<size_t>(side)].exchange(0, std::memory_order_relaxed);
    return static_cast<float>(most) / 2147483648.0f;
}

template <class Act>
void XtSampling::moved(Act&& act) {
    const XtSampler::State was = held_->recorder.state();
    act(held_->recorder);
    held_->metronome.follow(was, held_->recorder.state());
}

void XtSampling::message(uint8_t status) {
    if (held_) moved([status](XtSampler& r) { r.message(status); });
}

void XtSampling::tick(int32_t ticks) {
    if (held_ && held_->metronome.tick(ticks)) held_->recorder.start();
}

// At the level the preview's words reach MAIN at (XtSynthOut.cpp)
void XtSampling::click(float* lr) {
    constexpr float kWordToOut = 0x1p-30f;
    std::array<int32_t, XtMetronome::kFrames> words {};
    if (!listening() || !held_->metronome.block(words.data(), clickLevel_.load(std::memory_order_relaxed))) return;
    if (rendering_) return;
    for (const int32_t w : words)
        for (int side = 0; side < 2; ++side) *lr++ += static_cast<float>(w) * kWordToOut;
}

void XtSampling::before(XtPreview& player) {
    XtTake* t = given_.load();
    if (t != held_) {
        if (plays_) player.stop();
        plays_ = false;
        touched_.store(t);
        if (given_.load() != t) t = nullptr;   // changed under it: none this block, the new one the next
        if (!t) touched_.store(nullptr);
        held_ = t;
    }
    if (!held_) return;
    const bool stopped = held_->recorder.state() == XtSampler::State::stopped;
    switch (held_->ask.exchange(XtTake::Ask::none, std::memory_order_acq_rel)) {
        case XtTake::Ask::none: break;
        case XtTake::Ask::start: moved([](XtSampler& r) { r.start(); }); break;
        case XtTake::Ask::stop:
            if (!stopped) moved([](XtSampler& r) { r.stop(); });   // a stopped recorder is the message thread's
            break;
        case XtTake::Ask::play:
            if (stopped)
                plays_ = player.start({ held_->samples.data(), held_->recorder.channels(), held_->recorder.frames() },
                                      0, held_->recorder.frames());
            break;
        case XtTake::Ask::quiet:
            if (plays_) player.stop();
            break;
    }
    plays_ = plays_ && player.playing();
    show();
}

void XtSampling::show() {
    const XtSampler& r = held_->recorder;
    for (size_t side = 0; side < held_->peaks.size(); ++side) {
        std::atomic<int32_t>& shown = held_->peaks[side];
        const int32_t now = r.peak(static_cast<int>(side));
        if (now > shown.load(std::memory_order_relaxed)) shown.store(now, std::memory_order_relaxed);
    }
    held_->recorded.store(r.recorded(), std::memory_order_relaxed);
    held_->playing.store(plays_, std::memory_order_relaxed);
    held_->state.store(r.state(), std::memory_order_release);
}

void XtSampling::block(const int32_t* words) {
    if (!listening()) return;
    held_->recorder.clearPeaks();   // the meter's most is the take's own; LEVEL's trigger reads the block's
    moved([words](XtSampler& r) { r.block(words); });
    show();
}

// The block's MAIN with MULTI's in it, the rest of the frame silent, and the input, through the sampler's own chip: its
// words back are the take's, its outs heard by nobody
void XtSampling::throughOwn(XtBusSink& own, const float* frame, const int32_t* added, const int32_t* outside) {
    std::array<float, XtSampler::kFrames * kFrameWords> bus {};
    std::array<float, XtSampler::kFrames * 2> outs {};
    for (int i = 0; i < XtSampler::kFrames; ++i) {
        const float* f = frame + kFrameWords * i;
        float* to = bus.data() + kFrameWords * i;
        for (int side = 0; side < 2; ++side) to[kMainAt + side] = f[kMainAt + side] + f[kMultiAt + side];
    }
    if (outside) own.pushInput(outside, XtSampler::kFrames);
    if (added) own.pushMain(added, XtSampler::kFrames);
    own.process(bus.data(), outs.data(), XtSampler::kFrames);
    if (const int32_t* words = own.sampled()) block(words);
}

// The chip's law (xt_fx control's "the sampler's words through the unit"): MAIN's word, MULTI's with it, or the input's
// as it came (v722), by Sampling Type, its DC taken out, at Pre Gain, held to the word's ends; DIR isn't recorded, as on
// the XT.  Not the chip's two or three frames of delay, nor the last bits of its roundings
void XtSampling::withoutChip(const float* frame, const int32_t* added, const int32_t* outside) {
    if (!listening()) return;
    if (XtBusSink* own = own_.load(std::memory_order_acquire)) {
        throughOwn(*own, frame, added, outside);
        return;
    }
    const float gain = gain_.load(std::memory_order_relaxed);
    std::array<int32_t, XtSampler::kFrames * XtSampler::kWords> words {};
    const int last = static_cast<int>(kTypeShares.size()) - 1;
    const TypeShares& type = kTypeShares[static_cast<size_t>(std::clamp(held_->setup.type, 0, last))];
    for (int i = 0; i < XtSampler::kFrames; ++i) {
        const float* f = frame + kFrameWords * i;
        const auto soundOf = [&](int side) {
            if (held_->input) return outside ? static_cast<float>(outside[2 * i + side]) : 0.0f;
            const float bus = (f[kMainAt + side] + f[kMultiAt + side]) * kBusToWord;
            return bus + (added ? static_cast<float>(added[2 * i + side]) : 0.0f);
        };
        const float l = soundOf(0);
        const float r = soundOf(1);
        int32_t* to = words.data() + XtSampler::kWords * i;
        for (size_t side = 0; side < type.size(); ++side) {
            const float moved = l * type[side].left + r * type[side].right - held_->dc[side];
            held_->dc[side] += moved * kDcStep;
            to[side] = wordFrom(moved * gain);
        }
    }
    block(words.data());
}
