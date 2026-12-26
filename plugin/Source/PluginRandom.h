#pragma once
// Randomize (v740; research/RANDOM_MORPH_PLAN.md {#rm-random}), the plugin's own: each part chosen of what plays moved by
// an amount towards that part of a factory patch drawn at random (XtPatchBlend.h).  With the Types left as they are, each
// unit's patch is drawn from those that have it on and of the same Type; changing them, any patch's part whole.  The
// factory patches are the user's own files, read at the press.  In a Rhythm Kit it is the zone the selected key plays,
// and the kit's one set of effects and arpeggio.  Back undoes a press, only what that press could change, so an edit made
// elsewhere since stays.  A load ends what can be gone back to.  Message thread.
#include "XtPatchBlend.h"
#include <juce_core/juce_core.h>
#include <array>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// What the window asks for, kept while it is closed
struct PluginRandomAsk {
    std::array<bool, kXtBlendParts> parts {};
    int amount = 25;   // 0 to 100
    bool types = false;
    bool any() const;
};

class PluginRandom {
public:
    static constexpr size_t kMostBack = 20;
    // Drawn from the time it was made, so that no two sessions draw alike; a check gives its own seed
    explicit PluginRandom(VSynthEmuProcessor& p) : p_(p) {
        seed(static_cast<unsigned>(juce::Time::currentTimeMillis()));
    }
    void seed(unsigned s) { gen_.seed(s); }
    // One press.  False, `why` saying why, where nothing was changed; `left` told of each part left as it was
    bool run(juce::StringArray& left, std::string* why = nullptr);
    // The last press undone, the panel taken to the zone it was made on
    bool back(std::string* why = nullptr);
    size_t backs() const { return presses_.size(); }
    void forget() { presses_.clear(); }
    PluginRandomAsk ask;

private:
    using Store = std::vector<uint8_t>;
    using Parts = std::vector<XtBlendPart>;
    using Units = std::vector<XtBlendUnit>;
    // A press's zone parts or whole patch's parts, the store as it was before
    struct Side {
        Store store;
        int number = 0;   // the panel's zone, by its number in the synth
        Parts parts;
    };
    // The factory patches, each read as it is first drawn
    struct Bank {
        juce::Array<juce::File> files;
        std::vector<std::optional<Store>> stores;
        const Store& at(size_t place);
    };
    // The ask as one press sees it, with the factory patches and which OSCs have a wave to play
    struct Draw {
        Bank bank;
        XtBlendBy by;
        std::array<bool, 2> hasWave {};
    };
    bool side(const Parts& parts, Draw& d, std::vector<Side>& press, juce::StringArray& left, std::string* why);
    bool blendPart(Store& store, int zone, XtBlendPart part, Draw& d);
    template <class Fits> bool drawPlace(Draw& d, const Fits& fits);
    template <class Fits>
    bool drawUnits(Store& store, int zone, const Units& units, Draw& d, const Fits& fits);
    void onto(const Store& store, const Side& s);

    VSynthEmuProcessor& p_;
    std::deque<std::vector<Side>> presses_;
    std::mt19937 gen_;
};

// A part's name, as the window's buttons have it
const char* randomPartName(XtBlendPart part);
