#pragma once
// The VC-2 mode's audio on the processor (v455; HARDWARE_FIRMWARE.md, "The VC-2 in the plugin"): which engine plays (the
// processor's mode, PluginMode.h: from v499 the build's, fixed as it's made), the VC-2's part (Vc2PartPlayer), made on
// the control thread once rom.4 is in and handed to the audio thread, and the patch it plays.  That patch is a store: the .p02 loaded last, or a session's (PluginVc2Patch),
// or with neither, every ID its default; the VC-2's parameters written over it as they move (putKept), on the control
// thread, and the store given to the part at the next block's edge: a patch that came whole as a patch, which cuts the
// notes, parameters that moved as rom.4's edits, which don't (v713).  The store written is kept as the session's, so a
// session holds what the part played.  v457: the system's parameters the part reads (Clock Source, External In Type, the
// controller assigns) written over rom.4's system defaults the same way, and given with the front's messages for them
// (Vc2PartPlayer::systemGiven); Master Level and Output Gain are the effects', not the part's.  v458: the effects
// (PluginVc2Fx), ticked here beside them, heard while the Effects switch is on.
#include "PluginKeysHeard.h"
#include "PluginMode.h"
#include "PluginVc2Chords.h"
#include "PluginVc2Fx.h"
#include "PluginVc2Mics.h"
#include "PluginVc2Palette.h"
#include "PluginVc2Preview.h"
#include "PluginVc2Patch.h"
#include "PluginVc2Waves.h"
#include "Vc2FxTypes.h"
#include "Vc2PartPlayer.h"
#include "Vc2PatchStore.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

class PluginVc2Play final {
public:
    PluginVc2Play(juce::AudioProcessorValueTreeState& apvts, PluginVc2Patch& patch, PluginMode mode);
    ~PluginVc2Play() = default;
    PluginVc2Play(const PluginVc2Play&) = delete;
    PluginVc2Play& operator=(const PluginVc2Play&) = delete;
    // Message thread (prepareToPlay): the host's rate and its longest block
    void prepare(double hostRate, int maxBlock);
    // The control thread's (every 10 ms beside fxTick; a test's by hand): in the VC-2 mode with rom.4 and rom.2 in (the
    // part's ports read rom.2's tables as well: its OSCs, envelopes, LFOs, COSMs), the patch's
    // store written and posted when it moved, and the part made (again when it stopped, or once the waves came)
    void tick();
    // The audio thread's block: the part held while it lasts; false outside the VC-2 mode
    class Block {
    public:
        Block(const Block&) = delete;
        Block& operator=(const Block&) = delete;
        ~Block();
        explicit operator bool() const { return on_; }
        // v714: the host's transport at the block's first frame, before process (Vc2PartPlayer::hostClock)
        void hostClock(double bpm, bool moving, double ppq) const {
            if (p_ != nullptr) p_->hostClock(bpm, moving, ppq);
        }
        // A channel message from the editor or the host, before the frames rendered after it
        void message(const juce::MidiMessage& m);
        // The block: the host's MIDI at its frames, the input in the buffer's first `inputs` channels, the part's sound
        // into the buffer (silence while there's no part).  v800: `carrier`, the sidechain's channels in the buffer
        void process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int inputs,
                     const Vc2PartPlayer::Sides& carrier);

    private:
        friend class PluginVc2Play;
        Block(PluginVc2Play& owner, bool on);
        void span(int from, int to);
        PluginVc2Play& owner_;
        bool on_;
        Vc2PartPlayer* p_ = nullptr;
        float *L_ = nullptr, *R_ = nullptr;
    };
    Block block();
    // For the checks: whether the mode is the VC-2's, the part playing (none until a tick made one), how many made
    bool vc2() const { return vc2_; }
    Vc2PartPlayer* player() const { return live_.load(); }
    int built() const { return built_; }
    // v456: the part as the editor sees it, any thread, every part made writing this one (Vc2PartView.h)
    const Vc2PartView& view() const { return view_; }
    // v801: the effect types' own parameters, by rom.4's typed ID, any thread but the audio's (PluginVc2Edits.cpp): one
    // moved, of the type its block is on, and its value in the patch, `fallback` with no patch
    void setFxParam(int id, int value);
    int fxParam(int id, int fallback) const;
    // v802: a patch's save (PluginVc2Save.cpp), any thread but the audio's: the store as the parameters stand now, and
    // the patch renamed as it plays
    std::vector<uint8_t> current();
    void rename(const std::string& name);
    const PluginVc2Fx& fx() const { return fx_; }   // v458: the effects, for the checks
    PluginVc2Mics& mics() { return mics_; }         // v807: the eight mic settings
    const PluginVc2Mics& mics() const { return mics_; }
    PluginVc2Palette& palette() { return palette_; }   // v814: the Patch Palette
    PluginVc2Chords& chords() { return chords_; }   // v809: the twelve chords, and the keys the part is sent
    PluginKeysHeard& keys() { return keys_; }
    PluginVc2Waves& ownWaves() { return ownWaves_; }   // v810: the session's wave library
    PluginVc2Preview& preview() { return preview_; }   // v811: one of its waves heard

private:
    // A VC-2 parameter as the store takes it: its ID, its value, its default; v713, its block's edit message (Stands'
    // editSeq's place)
    struct Param {
        const Vc2HostParam* h;
        std::atomic<float>* value;
        int def;
        size_t edit;
    };
    // v713: where the store stands: its number, the number it last came whole at (a patch, not an edit), and the number
    // each block of it was last edited at
    struct Stands {
        uint64_t seq = 0, wholeSeq = 0;
        std::array<uint64_t, kVc2EditKinds> editSeq {};
        Vc2PartPlayer::EditKinds editedSince(uint64_t had) const;
    };
    // v457: a system parameter the part reads: its ID, its value, the system's area it's read on; v809, whether the
    // front sends the part its area's message when it moves (not the chord memory's, which reads the system itself)
    struct SystemParam {
        const Vc2HostParam* h;
        std::atomic<float>* value;
        Vc2SystemArea area;
        bool told;
    };
    static constexpr size_t kSystemAreas = 2;   // system B's and the system's, the areas SystemParam's are on
    // The store as the control thread writes it: the part's patch, none for every ID's default; each parameter as last
    // written or taken; the patch's generation it started from; where it stands.  v457: the system beside it (rom.4's
    // defaults, the system parameters written over them), each as last taken, its number, and the number each area last
    // moved at
    struct Keeper {
        std::vector<uint8_t> work;
        Vc2TypeMemory types;   // v801: the effect types left since the patch came
        bool none = true;
        std::vector<int> last;
        long gen = -1;
        Stands stands;
        Vc2System system;
        bool hasSystem = false;
        std::vector<int> systemLast;
        uint64_t systemSeq = 0, chordsSeq = 0;   // v809: the chords last written in it, by their own number
        std::array<uint64_t, kSystemAreas> areaSeq {};
    };
    // A store on its way to the audio thread, three of them (the control thread's, the newest, the audio thread's), and
    // v457 the system with it
    struct Posted {
        Stands stands;
        bool none = true;
        std::array<uint8_t, kVc2StoreBytes> bytes {};
        uint64_t systemSeq = 0;
        std::array<uint64_t, kSystemAreas> areaSeq {};
        Vc2System system;
    };
    static constexpr int kFresh = 4, kSlot = 3;
    void keepStore();
    void beginKept();   // v802: the kept copy rom.4's defaults, where there was none
    void putKept(const Vc2HostParam& p, int value, size_t edit);       // v801, both PluginVc2Edits.cpp
    void putCosmType(const Vc2HostParam& type, int value);   // v802
    bool putEdits(std::vector<PluginVc2Patch::Edit>& edits);
    void keepSystem();   // v457
    bool keepChords();   // v809: the chords in it as they stand; true when they moved
    void post();
    const Posted* taken();   // audio thread: the newest posted since, or none
    void made(PluginVc2Waves::Waves waves);   // the part made again, on them
    PluginVc2Patch& patch_;
    const bool vc2_;   // the processor's mode the VC-2's (v499: fixed as it's made)
    std::vector<Param> params_;
    std::vector<SystemParam> system_;   // v457
    Keeper keeper_;
    std::mutex controlLock_;   // the control thread's and prepare's
    double rate_ = 44100.0;
    std::vector<float> scratch_ = std::vector<float>(512);   // the right side for a mono output
    std::array<Posted, 3> posted_ {};
    std::atomic<int> newest_ { 1 };
    int back_ = 0, front_ = 2;
    std::atomic<bool> inUse_ { false };
    PluginVc2Preview preview_ { inUse_ };
    std::atomic<Vc2PartPlayer*> live_ { nullptr };
    PluginVc2Waves ownWaves_;            // v810
    PluginVc2Waves::Waves partsWaves_;   // the part's, held as long as it plays from them, so before it here
    std::unique_ptr<Vc2PartPlayer> owned_;
    int built_ = 0;
    Vc2PartView view_;
    PluginVc2Fx fx_;                          // v458: the effects, rom.4's unit
    PluginVc2Mics mics_;                      // v807
    PluginVc2Chords chords_;                  // v809
    PluginVc2Palette palette_;                // v814
    PluginKeysHeard keys_;
    std::atomic<float>* fxOn_ = nullptr;      // v458: the Effects switch, the V-Synth's and the VC-2's one
};
