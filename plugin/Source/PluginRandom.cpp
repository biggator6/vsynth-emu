// Randomize on what plays: see PluginRandom.h (v740).
#include "PluginRandom.h"
#include "PluginPatchParts.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include <algorithm>
#include <memory>
#include <numeric>
#include <utility>

using xtfile::fail;

namespace {
constexpr std::array<const char*, kXtBlendParts> kNames { "OSC 1",  "OSC 2", "MOD",     "COSM 1",  "COSM 2",
                                                          "TVA",    "LFOs",  "EFFECTS", "ARPEGGIO" };
constexpr int kPcm = 1, kExtIn = 2;   // [FW] OSC Type: ANALOG, PCM, EXT IN

bool has(const std::vector<XtBlendPart>& parts, XtBlendPart part) {
    return std::ranges::find(parts, part) != parts.end();
}
} // namespace

const char* randomPartName(XtBlendPart part) { return kNames[static_cast<size_t>(part)]; }

bool PluginRandomAsk::any() const {
    return std::ranges::find(parts, true) != parts.end();
}

// Read when it is first drawn, as all 512 take over a second: empty for a file that isn't a patch
const std::vector<uint8_t>& PluginRandom::Bank::at(size_t place) {
    std::optional<Store>& store = stores[place];
    if (store) return *store;
    XtPatchFile read;
    const auto bytes = fileBytesOf(files[static_cast<int>(place)]);
    const bool there = bytes && xtPatchRead(bytes->data(), bytes->size(), read);
    return store.emplace(there ? std::move(read.store) : Store {});
}

// A patch drawn from all, then a zone of it, the first that fits as they come; false when none does
template <class Fits> bool PluginRandom::drawPlace(Draw& d, const Fits& fits) {
    std::vector<size_t> patches(d.bank.stores.size());
    std::iota(patches.begin(), patches.end(), size_t { 0 });
    std::shuffle(patches.begin(), patches.end(), gen_);
    for (const size_t at : patches) {
        const Store& store = d.bank.at(at);
        if (store.empty()) continue;
        std::vector<int> zones(static_cast<size_t>(xtPatchZones(store)));
        std::iota(zones.begin(), zones.end(), 0);
        std::shuffle(zones.begin(), zones.end(), gen_);
        if (std::ranges::any_of(zones, [&](int each) { return fits(XtBlendPlace { store, each }); })) return true;
    }
    return false;
}

// The units of zone `zone` of `store` moved towards the first patch drawn that `fits` and that moves them at all: one that
// differs in its lists alone, or by less than the Amount shows, would be a press of nothing.  False where none does
template <class Fits>
bool PluginRandom::drawUnits(Store& store, int zone, const Units& units, Draw& d, const Fits& fits) {
    Store moved;
    const auto moves = [&](const XtBlendPlace& at) {
        if (!fits(at)) return false;
        moved = store;
        for (const XtBlendUnit u : units) xtPatchBlend(moved, zone, at, u, d.by);
        return moved != store;
    };
    if (!drawPlace(d, moves)) return false;
    store = std::move(moved);
    return true;
}

// One part of `store`'s zone `zone`.  False where no patch had one to give
bool PluginRandom::blendPart(Store& store, int zone, XtBlendPart part, Draw& d) {
    const Units units = xtBlendUnits(part);
    if (d.by.types) {
        // An OSC off, one that waits for the outside input or one with no wave to play would be silence, as an arpeggio
        // off would be no arpeggio
        const bool ofOsc = part <= XtBlendPart::osc2;
        return drawUnits(store, zone, units, d, [&](const XtBlendPlace& at) {
            if (!ofOsc && part != XtBlendPart::arpeggio) return true;
            const int type = xtBlendType(at, units.front());
            const bool silent = ofOsc && (type == kExtIn || (type == kPcm && !d.hasWave[static_cast<size_t>(part)]));
            return !silent && xtBlendOn(at, units.front());
        });
    }
    // One whose Type or switch differs moves nothing (xtPatchBlend), so another is drawn
    bool any = false;
    const auto whichever = [](const XtBlendPlace&) { return true; };
    for (const XtBlendUnit u : units)
        if (xtBlendOn({ store, zone }, u) && drawUnits(store, zone, { u }, d, whichever)) any = true;
    return any;
}

// `store` onto what plays, the parts the side has
void PluginRandom::onto(const Store& store, const Side& s) {
    const bool ofZone = xtBlendOfZone(s.parts.front());
    if (ofZone) PluginPatchParts::zone(p_, store, s.number % kXtZones);
    if (has(s.parts, XtBlendPart::effects)) PluginPatchParts::effects(p_, store);
    if (has(s.parts, XtBlendPart::arpeggio)) PluginPatchParts::steps(p_, store);
    PluginPatchParts::keep(p_, store, ofZone ? s.number / kXtZones : 0);
}

// The parts of one kind (a zone's, or the whole patch's), all in one store
bool PluginRandom::side(const Parts& parts, Draw& d, std::vector<Side>& press, juce::StringArray& left,
                        std::string* why) {
    if (parts.empty()) return true;
    Side s { {}, p_.panelNumber(), {} };
    const int slot = xtBlendOfZone(parts.front()) ? s.number / kXtZones : 0;
    if (!PluginPatchParts::now(p_, slot, s.store, why)) return false;
    Store store = s.store;
    for (const XtBlendPart part : parts) {
        if (blendPart(store, s.number % kXtZones, part, d)) s.parts.push_back(part);
        else left.add(randomPartName(part));
    }
    if (s.parts.empty()) return true;
    onto(store, s);
    press.push_back(std::move(s));
    return true;
}

bool PluginRandom::run(juce::StringArray& left, std::string* why) {
    if (!p_.hasRom()) return fail(why, "Randomize needs the firmware image");
    if (!ask.any()) return fail(why, "no part is chosen");
    if (ask.amount <= 0) return fail(why, "an Amount of 0 changes nothing");
    p_.compare().stop();
    std::array<Parts, 2> kinds;   // a zone's, then the patch's
    for (size_t i = 0; i < kXtBlendParts; ++i) {
        const auto part = static_cast<XtBlendPart>(i);
        if (ask.parts[i]) kinds[xtBlendOfZone(part) ? 0 : 1].push_back(part);
    }
    if (!kinds.front().empty() && !PluginZonePanel::settled(p_)) return fail(why, kZoneSwitchBusy);
    Draw d;
    d.bank.files = projectAt(factoryProject(p_.mode()), modePatches(p_.mode()).extension).patches;
    if (d.bank.files.isEmpty()) return fail(why, "the factory patches aren't there to draw from");
    d.bank.stores.resize(static_cast<size_t>(d.bank.files.size()));
    const std::shared_ptr<XtFxValueText> values = p_.fxCatalog().values;
    d.by = { ask.amount, ask.types, [values](int id, int value) {
        return values != nullptr && xtBlendNoteText(values->text(id, value));
    } };
    for (size_t osc = 0; osc < d.hasWave.size(); ++osc)
        d.hasWave[osc] = p_.getLoadedFileName(static_cast<int>(osc)).isNotEmpty();
    std::vector<Side> press;
    bool done = true;
    for (const Parts& parts : kinds) done = done && side(parts, d, press, left, why);
    const bool changed = !press.empty();
    if (changed) presses_.push_back(std::move(press));
    if (presses_.size() > kMostBack) presses_.pop_front();
    if (done && !changed) fail(why, "none of these is on, with a factory patch of its Type to draw from");
    return done && changed;
}

bool PluginRandom::back(std::string* why) {
    if (presses_.empty()) return fail(why, "nothing to go back to");
    p_.compare().stop();
    for (const Side& s : presses_.back()) {
        const bool ofZone = xtBlendOfZone(s.parts.front());
        juce::String said = kZoneSwitchBusy;
        if (ofZone && (!PluginZonePanel::settled(p_) || !PluginZonePanel::select(p_, s.number, &said)))
            return fail(why, said.toRawUTF8());
        Store store;
        if (!PluginPatchParts::now(p_, ofZone ? s.number / kXtZones : 0, store, why)) return false;
        const int zone = s.number % kXtZones;
        for (const XtBlendPart part : s.parts)
            for (const XtBlendUnit u : xtBlendUnits(part)) xtBlendCopy(store, zone, { s.store, zone }, u);
        onto(store, s);
    }
    presses_.pop_back();
    return true;
}
