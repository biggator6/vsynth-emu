#pragma once
// The SH-4's side of the V-Synth XT's effects: the firmware's own driver from the user's rom.2, in the interpreter, off the audio thread.  It reads each parameter by the
// firmware's ID from a store here, and what it would have written to the effect chip reaches XtFxChip through a queue the audio thread empties between samples.  So the mutes,
// the ramps, the order of a type change and every converter from a parameter to a coefficient are the firmware's.  HARDWARE_FIRMWARE.md, "XtFxControl".
//
// The driver's waits don't block anything here.  It runs straight through, and a wait becomes a count of samples in the stream, so the chip plays on for that long before it gets
// what the driver wrote next.  The words between two waits reach the chip together, between two samples: the XT's bus takes longer over them, at a speed nothing here knows.
//
// Two threads: one control thread, which makes every call marked so (one at a time), and the audio thread, which calls service().  service() takes no lock and allocates nothing.
#include "XtBus.h"
#include "XtExtIn.h"
#include "XtFxImage.h"
#include "XtFxMic.h"
#include "XtFxValueText.h"
#include "XtPreEffect.h"
#include <atomic>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class Sh4;
class XtFxChip;
class XtFxValueText;

// What the chip is to hand the sampler back (v721; XtFxSampling.cpp): Sampling Type (0 stereo, 1 mix, 2 L, 3 R) and Pre
// Gain, as the parameters 0x4f8 and 0x4fd read; and the source, RESAMPL or the plugin's one input as ANALOG (v722).
// And the pre-effect (v724)
struct XtFxSampling {
    int type = 0, preGain = 0;
    bool input = false;
    XtPreEffect preEffect {};
    bool operator==(const XtFxSampling&) const = default;
};

class XtFxControl {
public:
    // Where the driver's bus goes.  By default the queue, with reads answered by a copy of the chip's words kept on the control thread; the check puts the reference chip here.
    struct Bus {
        virtual ~Bus() = default;
        virtual void write(uint8_t command, uint16_t index, uint32_t word) = 0;         // 0x2003, then a word's four bytes at index × 4
        virtual uint32_t read(uint16_t index) = 0;                                      // the word, as the firmware's 0x894af510 returns it
        virtual void wait(uint32_t samples) = 0;                                        // the driver sleeps
    };

    // Control thread.  Loads the image and starts its driver as the XT does, with the store at the firmware's defaults.
    // bus: nullptr for the queue.  image: rom.2's unless said (XtFxImage.h); romPath must be that image's.
    explicit XtFxControl(const char* romPath, Bus* bus = nullptr, const XtFxImage& image = xtVSynthFx());
    ~XtFxControl();
    XtFxControl(const XtFxControl&) = delete;
    XtFxControl& operator=(const XtFxControl&) = delete;

    bool ok() const { return error_.empty(); }
    const std::string& error() const { return error_; }                                 // the interpreter's fault, or a ROM that won't load.  After one, nothing more goes to the chip

    // Control thread.  A parameter by the firmware's ID, in what its read returns: the stored value less the descriptor's centre.  set() clamps it to the descriptor's range.
    void set(int id, int value);
    int get(int id) const;
    int lowest(int id) const;
    int highest(int id) const;

    // Control thread.  Sends the firmware the message for what's been set since the last call.  update(): a live edit, of each block that changed.  loadPatch(): a patch change, all of
    // them muted and loaded again.
    void update();
    void loadPatch();
    bool pending() const { return dirty_ != 0; }                                        // has anything been set since the last of those?

    // Control thread, on a timer: update(), or loadPatch() if wantPatch() has asked, but only once the chip has all of the last one.  The XT's task takes a message at a time, and flags set
    // while it's on one go as one.  The driver's sleep doesn't sleep here, so otherwise a stream of edits would run ahead of the chip by what its waits add up to.
    void tick();
    void wantPatch() { patchWanted_ = true; }

    // Control thread.  The Matrix's MFX-PRM1…3, as it sums them (its slots 9…0xb), which the firmware hands the MFX on each pass (0x894e7aa0).  Nothing happens unless a value has
    // changed and the type assigns it, and a new type starts from nothing, so it wants calling as often as the firmware does.
    void setMatrix(int prm1, int prm2, int prm3);

    // Control thread.  A control change as the driver's receiver takes it, on any channel (v402): rom.4's keeps CC 91 and
    // 93 and, for any number, runs the event it posts, which scales the MFX's Reverb Send by CC 91 and its Chorus Send by
    // CC 93 (value / 127), from 127 at the start, a patch keeping them.  An image whose driver takes none does nothing.
    void controller(int number, int value);

    // Control thread.  The mic's pre-effect (v805; XtFxMic.cpp), sent with the next update() or tick(); an image whose
    // mic isn't mapped does nothing.
    void mic(const XtFxMic& m);

    // Control thread (v721).  The chip's routing for the sampler, or none: sent with the next update() or tick(), the
    // outside input's routing beside it as it was.  False for an image whose sampler isn't mapped.
    bool sample(const std::optional<XtFxSampling>& s);

    // Control thread.  The firmware's poll of an outside clock (0x894acb10): with Clock Source (ID 0x41) at 1 and sent, the tempo as the clock reads it, 150000 / its ms over the last six clocks,
    // reaches the effects if it has moved by more than 2.5 BPM plus 1%.
    void outsideClock(int sixClocksMs);

    // Control thread, when nothing else has called anything for a while: frees what the chip has taken and passes on what the queue had no room for.  Without audio running the
    // driver's writes wait here, without limit.
    void pump();

    // Audio thread, before each runFrame().  The chip starts new, or reset, with this object, and isn't reset after: the driver keeps a copy of its words.
    void service(XtFxChip& chip);

    // For the check: called on the audio thread with each word as it goes to the chip.  Set before the audio thread starts.
    using Observer = void (*)(void* context, uint8_t command, uint16_t index, uint32_t word);
    void observe(Observer observer, void* context) { observer_ = observer; observerContext_ = context; }
    // For the check: called on the control thread with each parameter ID the driver reads.
    using ReadObserver = void (*)(void* context, int id);
    void observeReads(ReadObserver observer, void* context) { readObserver_ = observer; readContext_ = context; }

    // For the check, control thread: a byte of the driver's own memory (the input routing's bytes, which move no chip word
    // on rom.4; v400)
    uint8_t driverByte(uint32_t address) const;

    // Control thread: has the chip got everything?  And the driver's copy of a word.
    bool drained() const { return (!ok() || (backlog_.empty() && open_->words.empty())) && read_.load(std::memory_order_acquire) == write_.load(std::memory_order_relaxed); }
    uint32_t word(unsigned index) const { return shadow_[index & 2047]; }

private:
    friend struct XtFxCatalog xtFxCatalog(const char* romPath);
    struct Word { uint32_t value; uint16_t index; uint8_t command; };
    struct Batch { std::vector<Word> words; uint32_t waitAfter = 0; };                  // reaches the chip whole; then the chip plays on for waitAfter samples before the next
    static constexpr uint32_t kSlots = 1024;
    using enum XtFxImage::Block;

    void boot();
    void routeInput();   // the outside input's routing by External Input Type and Source (XtFxInput.cpp, v204)
    void requestMic();   // and the mic's part of it (XtFxMic.cpp, v805): its gain, before the routing's event
    void sendMic();      // its pre-effect, after it
    std::optional<XtFxMic> mic_;   // v805
    void requestSampling();   // the sampler's part of it (XtFxSampling.cpp, v721)
    void keepMain();          // the plugin's own, not the XT's: MAIN heard as before under RESAMPL (d-43)
    void setPreEffect();      // and its pre-effect, after the event
    void sendPreEffect(const XtPreEffect& p);
    bool call(uint32_t fn, std::initializer_list<uint32_t> args = {}, uint32_t* result = nullptr);
    void send(unsigned blocks, bool patch);
    void hooks();
    unsigned blockOf(int id);
    void put(uint8_t command, uint16_t index, uint32_t word);
    uint32_t take(uint16_t index);
    void sleep(uint32_t ms);
    void flush(uint32_t waitAfter);

    const XtFxImage& image_;
    std::unique_ptr<Sh4> sh4_;
    Bus* bus_;
    std::string error_;
    std::vector<int16_t> store_, low_, high_;
    unsigned dirty_ = 0;
    bool patchWanted_ = false;
    std::optional<XtFxSampling> sampling_;   // v721
    int8_t preEffectSent_ = 0;               // the pre-effect's type last asked of the driver (v724)

    // The control thread's side of the queue.
    uint32_t shadow_[2048] = {};
    std::unique_ptr<Batch> open_;
    std::deque<std::unique_ptr<Batch>> backlog_;
    uint32_t freed_ = 0;

    // Between the threads.  A batch is the control thread's until write_ passes it, then the audio thread's to read until read_ does, then the control thread's to free.
    Batch* slots_[kSlots] = {};
    alignas(64) std::atomic<uint32_t> write_{0};
    alignas(64) std::atomic<uint32_t> read_{0};
    alignas(64) uint32_t waiting_ = 0;                                                  // the audio thread's: samples left to play before the next batch
    Observer observer_ = nullptr;
    void* observerContext_ = nullptr;
    ReadObserver readObserver_ = nullptr;
    void* readContext_ = nullptr;
};

// What the firmware says about the effects' parameters, for an editor: read from rom.2 when it's asked for, so none of it is in this source.  For each type of each block, its
// parameters; the system's EQ; and the MFX types' names.  (The Chorus's and Reverb's are the manual's, here.)  A value is what set() takes.  `values` has the text for each value.
struct XtFxParam { int id = 0; std::string name; int low = 0, high = 0, def = 0; };
struct XtFxCatalog {
    bool ok = false;
    std::vector<std::string> mfxTypes, chorusTypes, reverbTypes;
    std::vector<std::vector<XtFxParam>> mfx, chorus, reverb;
    std::vector<XtFxParam> eq;
    std::shared_ptr<XtFxValueText> values;
};
XtFxCatalog xtFxCatalog(const char* romPath);

// The effects whole, as XtSynth uses them: the chip, its driver and the frame's way through.  One control thread and one audio thread, as above.
class XtFxUnit : public XtBusSink {
public:
    // image: rom.2's unless said, and romPath that image's (XtFxImage.h); its frame's gain is the image's (v274)
    explicit XtFxUnit(const char* romPath, const XtFxImage& image = xtVSynthFx());
    ~XtFxUnit() override;
    bool ok() const { return control_.ok(); }

    // Control thread.  The driver, by parameter ID.
    XtFxControl& control() { return control_; }
    // Control thread, with no audio thread on this yet: plays the chip until it has all the driver has sent, so it starts settled (the driver's start takes 240 ms of the chip's time).
    void settle();

    // Audio thread: `frames` frames of the output bus (XtSynth::frame, 8 floats a frame, the XT's units) through the chip, and ±1 stereo out.  Mix and DIR come out together, as the plugin has one stereo output.
    // Between the two, the XT's numbers: the frame reaches the chip at the image's frameGain, rom.2's Out Gain for TG's −24, a sixteenth, so a tone can be switched between this and the plain path without a jump, and the chip adds +6 dB.
    // So a raw wave comes out of here at ⅛ of the chip's full scale, and XtSynth::busOut plays it at the same level without the chip.  Whether a real XT's outputs do just that, only a capture can say.
    // rom.4's frame goes in as the VC-2 makes it, and its DIR words reach no output (v274).  At most 32 frames a call, the bus's block.
    void process(const float* frame, float* lr, int frames) override;
    // Audio thread: the outside input as the converter hands it, int32 L then R a frame at the XT's full scale (±2^31),
    // pushed before process() takes it with the frame: into the chip's input slots, analog and USB alike (v204); on an
    // image that adds its USB pair to the analog one, the analog pair alone (XtFxImage::feedsUsb, v400)
    void pushInput(const int32_t* lr, int frames) override;
    // What the chip handed back for the EXT IN OSCs in the last process() (XtBus.h): words 4 and 5 of each frame
    const int32_t* returned() const override { return back_; }
    // What it handed back for the sampler (v721; XtBus.h): words 0 to 3 of each frame, 0 and 1 the sound to record
    const int32_t* sampled() const override { return sampled_; }
    // Audio thread: int32 L then R a frame for MAIN L and R, added as process() truncates the frame (XtBus.h; v696)
    void pushMain(const int32_t* lr, int frames) override;

    // A float of the bus as the chip takes it (0x894db2b0 truncates to int32, and rom.4's 0x89396200, the same routine; the chip has the top 24 bits), and one of its words as the plugin's ±1, the chip's full scale.
    // truncated: the int32 word alone (v696: what 0x894db3e0 adds the preview to before the chip takes the top 24).
    static int32_t truncated(float x);
    static int32_t toChip(float x);
    static float fromChip(int32_t word);

    const XtFxChip& chip() const { return *chip_; }             // for the check

private:
    void frameIn(const int32_t* in, int i);   // frame i's input into the slots (XtFxInput.cpp)
    void frameBack(int i);                    // and what the chip hands back of it, after the frame
    int32_t wordIn(const float* f, unsigned w, int i) const;   // frame i's word w as the chip takes it (v696)
    std::unique_ptr<XtFxChip> chip_;
    XtFxControl control_;
    float frameGain_;                         // the image's (XtFxImage.h)
    bool feedsUsb_;                           // and whether its USB pair hears the input
    bool dirInOut_;                           // and whether its DIR pair joins the output (v805)
    XtExtInput in_;
    int32_t back_[64] = {};
    void sampledBack(int i);                  // the sampler's words of frame i (XtFxSampling.cpp, v721)
    int32_t sampled_[128] = {};
    int32_t main_[64] = {};                   // what pushMain gave for MAIN L and R, the frames it gave (v696)
    int mainFrames_ = 0;
};
