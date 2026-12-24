// The VC-2's part played in the plugin: see Vc2PartPlayer.h (v455).  Checked by VSynthEmuVc2PlayTest against the part
// driven directly.
#include "Vc2PartPlayer.h"
#include "Vc2PatchStore.h"
#include "Vc2SynthOsTasks.h"
#include "Vc2SystemStore.h"
#include "Vc2WaveBoot.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace {
constexpr uint8_t kMidiIn = 1;   // [FW] a message's source: MIDI IN
constexpr size_t kSampledWords = 4;       // XtBusSink::sampled's words a frame
constexpr int kBreathFrames = 44100 * Vc2Breath::kEveryMs / 1000;   // v813
constexpr uint8_t kControlChange = 0xb0;
constexpr float kWordLevel = 0x1p-31f;  // an input word's level, ±1 at the int32's ends (XtHostInput::wordOf)
constexpr size_t kRoomSlack = 4 * Vc2PartPlayer::kBlock;   // past a second, the blocks in flight as the room fills
} // namespace

Vc2PartPlayer::Vc2PartPlayer(const Vc2LoadedWaves* waves, double hostRate, const Vc2System* system)
    : waves_(waves), part_(std::make_unique<Vc2Synth>()) {
    store_.assign((size_t)kVc2StoreBytes, 0);
    prepare(hostRate);   // first: the start's blocks, if a wait in it takes any, count from the input's start
    Vc2Synth& s = *part_;
    s.start();
    if (const Vc2System* given = system != nullptr ? system : vc2SystemDefaults()) {
        s.giveSystem(*given);
        breathAssign_ = vc2SystemValue(*given, Vc2SystemArea::kSystem, Vc2Breath::kAssign);   // v813
        chords_.system(*given);   // v808
    }
    if (waves_ != nullptr) s.giveWaves(*waves_);
    s.sink = this;
    s.runOnOs([this](Vc2PartEvent& e) { return next(e); });
    for (const uint32_t word : kVc2FrontStart) queue({ kVc2ParametersMessage, 0, 0, kMidiIn }, word);
    while (head_ != tail_ && !stuck()) s.osTasks->deliverNext();   // the front's start, before any patch
}

Vc2PartPlayer::~Vc2PartPlayer() = default;

void Vc2PartPlayer::prepare(double hostRate) {
    out_.prepare(hostRate, kMostAhead + kRoomSlack);
    in_.prepare(hostRate);
    carrier_.prepare(hostRate);
    inputBlocks_ = 0;
}

void Vc2PartPlayer::patchGiven(const uint8_t* store) {
    if (store != nullptr) std::memcpy(store_.data(), store, store_.size());
    part_->patchGiven(store != nullptr ? &store_ : nullptr);
    chords_.patch(store != nullptr ? &store_ : nullptr);   // v808
    chordsPlayed();
    part_->osTasks->clockSettings();   // v713: its Patch Tempo, which the XT's clock hears of by the patch's message
    if (part_->rows.heldNote != 0) part_->post(kVc2SynthNotesTask, kVc2SynthHeldNoteEvent);   // v800
}

void Vc2PartPlayer::patchEdited(const uint8_t* store, const EditKinds& kinds) {   // v713
    std::memcpy(store_.data(), store, store_.size());
    part_->givePatch(&store_);
    for (size_t k = 0; k < kinds.size(); ++k)
        if (kinds[k]) queue({ kVc2ParametersMessage, 0, 0, kMidiIn }, (uint32_t)(kVc2FirstEditKind + k));
    if (!kinds[kVc2ArpeggioEdit]) return;   // v808
    chords_.edited(store_);
    chordsPlayed();
}

// v714: the first tempo told puts the part on the host's clocks, where Clock Source has them, the next clock the first
// not before where it stands
void Vc2PartPlayer::hostClock(double bpm, bool moving, double ppq) {
    host_.tempo(bpm);
    if (!(host_.bpm > 0.0)) return;
    if (!part_->outsideClock) {
        part_->outsideClock = true;
        part_->osTasks->clockSettings();
        host_.start();
    }
    if (moving) host_.moved(ppq, out_.ahead());
}

void Vc2PartPlayer::systemGiven(const Vc2System& system, bool systemB, bool assigns) {   // v457
    part_->giveSystem(system);
    breathAssign_ = vc2SystemValue(system, Vc2SystemArea::kSystem, Vc2Breath::kAssign);   // v813
    if (systemB) queue({ kVc2ParametersMessage, 0, 0, kMidiIn }, kVc2SystemRead);
    if (assigns) queue({ kVc2ParametersMessage, 0, 0, kMidiIn }, kVc2AssignsRead);
    const bool switched = chords_.system(system);   // v808: the part reads the Switch with its routing
    chordsPlayed();
    if (switched) queue({ kVc2ParametersMessage, 0, 0, kMidiIn }, 0 | kVc2RoutingOn);
}

// v808: with the Multi Chord Memory's Switch on the notes and the Hold pedal are its own, and its notes the part's
bool Vc2PartPlayer::message(uint8_t status, uint8_t data1, uint8_t data2) {
    if (!chords_.take(status, data1, data2)) return queue({ status, data1, data2, kMidiIn }, 0);
    return chordsPlayed();
}

bool Vc2PartPlayer::chordsPlayed() {
    bool room = true;
    for (const XtArpEvent& e : chords_.played())
        if (!queue({ e.status, e.d1, e.d2, Vc2PartChords::kSource }, 0)) room = false;
    chords_.taken();
    return room;
}

// A message in the queue, its word beside it (a parameters' message's kind); with the queue full, dropped and counted
bool Vc2PartPlayer::queue(const Vc2MidiMessage& m, uint32_t word) {
    if (tail_ - head_ >= kMessages) {
        ++counts_.dropped;
        return false;
    }
    words_[tail_ % kMessages] = word;
    queue_[tail_++ % kMessages] = m;
    return true;
}

bool Vc2PartPlayer::stuck() const { return part_->osTasks->os.stuck(); }

void Vc2PartPlayer::input(const Sides& mic, const Sides& carrier, int n) {
    in_.push(mic.l, mic.r != nullptr ? mic.r : mic.l, n);
    carrier_.push(carrier.l, carrier.r != nullptr ? carrier.r : carrier.l, n);
}

void Vc2PartPlayer::render(float* left, float* right, int n) {
    out_.render(left, right, n, [this] { produce(); });
}

// The block the read needs: the messages waiting go in first, then it; a wait inside a pass may take more
void Vc2PartPlayer::produce() {
    if (stuck()) return;
    wanted_ = true;
    Vc2SynthOsTasks& os = *part_->osTasks;
    while (wanted_ && os.deliverNext()) {}
    wanted_ = false;
}

// The part's next event: a message waiting, else the block asked for, else (in a wait) a block ahead, while there's room
bool Vc2PartPlayer::next(Vc2PartEvent& e) {
    e = Vc2PartEvent {};
    if (head_ != tail_) {
        e.block = false;
        e.word = words_[head_ % kMessages];
        e.message = queue_[head_++ % kMessages];
        ++counts_.messages;
        return true;
    }
    return (wanted_ || out_.ahead() + kBlock <= (double)kMostAhead) && nextBlock(e);
}

// v714: the host's clocks that land in the block first, each an F8, as XtSynth has them on its next block
bool Vc2PartPlayer::nextBlock(Vc2PartEvent& e) {
    if (host_.due() > 0) {
        ++host_.done;
        e = Vc2PartEvent::ofRealTime(Vc2SynthClock::kClockByte);
        return true;
    }
    chords_.clock(part_->clockObject.fed);   // v808: a chord's next notes, on the ticks given so far, before the block
    chordsPlayed();
    breathed();
    if (head_ != tail_) return next(e);
    host_.passed();
    const Vc2ClockObject& clock = part_->clockObject;
    six_.store(clock.external != 0 ? clock.six : 0, std::memory_order_relaxed);
    counts_.ahead += wanted_ ? 0 : 1;
    wanted_ = false;
    e.input = inputOf(inputBlocks_++);
    ++counts_.blocks;
    return true;
}

// v813: Breath's 50 ms: the mic's level as the part's own controller, past the Multi Chord Memory, before the block
void Vc2PartPlayer::breathed() {
    if (breathFrames_ < kBreathFrames) return;
    breathFrames_ -= kBreathFrames;
    if (const auto value = breath_.tick(breathAssign_))
        queue({ kControlChange, (uint8_t)breathAssign_, *value, Vc2Breath::kSource }, 0);
}

// The input of the input's `n`th block since its start: its 32 frames at their own place, what's held before them passed
// over (the frames of blocks that ran ahead on none), zeros past what the host has given.  v806: with the effects on,
// what the chip handed back with the last block it played, the mic through its pre-effect, and this block's own kept for
// the chip to take with it
const int32_t* Vc2PartPlayer::inputOf(int64_t n) {
    const int32_t behind = (int32_t)((uint32_t)(kBlock * n) - in_.taken());
    if (behind > 0) counts_.inputDropped += in_.drop(behind);
    if (behind > 0) carrier_.drop(behind);
    const int32_t* lr = in_.block();
    const int32_t* carrier = carrier_.block();
    const size_t place = std::min(inputDepth_, kInputs - 1);
    Frames& frames = inputs_[place];
    if (inputDepth_ < kInputs) ++inputDepth_;
    int64_t peak = 0;
    for (size_t i = 0; i < kBlock; ++i) {
        const int32_t w = vc2InputWord(lr[2 * i], lr[2 * i + 1]);
        const int32_t c = vc2InputWord(carrier[2 * i], carrier[2 * i + 1]);   // v800
        sides_[place][2 * i] = c;
        sides_[place][2 * i + 1] = w;
        frames[i] = {};
        frames[i][kMicWord] = w;
        frames[i][kTrackerWord] = w;
        frames[i][Vc2Breath::kWord] = w;
        frames[i][kCarrierWord] = c;
        peak = std::max(peak, std::abs((int64_t)c));
    }
    if (fx != nullptr) frames = std::exchange(handed_, {});   // v806
    breath_.block(frames.front().data(), kWords);   // v813
    breathFrames_ += kBlock;
    carrierPeak_ = (float)peak * kWordLevel;
    return frames.front().data();
}

// v806: a block through the effects, its own input beside it, so that the two never part, and what the chip hands back
// for it kept for the next block given
void Vc2PartPlayer::throughEffects(const float* frames, float* lr) {
    fx->pushInput(sides_[std::min(inputDepth_, kInputs - 1)].data(), kBlock);
    fx->process(frames, lr, kBlock);
    const int32_t *first = fx->sampled(), *raw = fx->returned();
    for (size_t i = 0; i < kBlock; ++i) {
        handed_[i][kMicWord] = first != nullptr ? first[kSampledWords * i + kMicWord] : 0;
        handed_[i][Vc2Breath::kWord] = first != nullptr ? first[kSampledWords * i + Vc2Breath::kWord] : 0;   // v813
        handed_[i][kCarrierWord] = raw != nullptr ? raw[2 * i] : 0;
        handed_[i][kTrackerWord] = raw != nullptr ? raw[2 * i + 1] : 0;
    }
}

// A block's frames, as the part mixed them: MAIN and MULTI out, at the unit's level
void Vc2PartPlayer::mixed(const float* frames) {
    if (inputDepth_ > 0) --inputDepth_;   // its input read: its buffer free for the next block given
    float* at = out_.append(kBlock);
    if (at == nullptr) {
        ++counts_.lost;
        return;
    }
    if (preview != nullptr) preview->block();   // v811
    const int32_t* heard = preview != nullptr && preview->heard() ? preview->words() : nullptr;
    if (fx != nullptr) {
        if (heard != nullptr) fx->pushMain(heard, kBlock);
        throughEffects(frames, at);   // v458: through rom.4's effects
    } else {
        for (int i = 0; i < kBlock; ++i) {
            const float* f = frames + kWords * i;
            at[2 * i] = (f[kMainL] + f[kMultiL]) * kLevel;
            at[2 * i + 1] = (f[kMainR] + f[kMultiR]) * kLevel;
        }
        for (int i = 0; heard != nullptr && i < 2 * kBlock; ++i) at[i] += (float)heard[i] * kLevel;
        handed_ = {};   // v806: the chip is out of the way: nothing of its last is heard when it's back
    }
    viewed(at);
}
