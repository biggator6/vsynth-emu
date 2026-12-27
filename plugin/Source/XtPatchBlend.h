#pragma once
// A part of a patch's sound moved towards another patch's (v740; research/RANDOM_MORPH_PLAN.md {#rm-random}).  The XT has
// no such thing: this is the plugin's own, on the store's own values, each kept within what rom.2 lets it be.  A part is
// one unit of the sound or a few (the Effects are the MFX, the Chorus and the Reverb).  A number goes by the amount from
// one's to the other's; a switch, a Type, a list or a note length has nothing part way, so it is one's or the other's.
// What a unit leaves alone it doesn't have at all: an OSC's wave and what is that wave's own (its number, Wave Gain,
// Start Offset, Loop and Tempo Sync), its pitch (OSC Pitch, its Keyfollow, Coarse), the TVA's Output Assign and the
// Arpeggio's Hold.  Needs xtFwOpen.  No JUCE.  Not for the audio thread.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// The window's parts, in its buttons' order
enum class XtBlendPart { osc1, osc2, mod, cosm1, cosm2, tva, lfos, effects, arpeggio };
inline constexpr size_t kXtBlendParts = 9;
constexpr bool xtBlendOfZone(XtBlendPart part) { return part < XtBlendPart::effects; }

// One unit of the sound, by its index in the table XtPatchBlend.cpp holds
using XtBlendUnit = int;
std::vector<XtBlendUnit> xtBlendUnits(XtBlendPart part);

// A patch's store and the zone of it meant; a unit that is the whole patch's has no use for the zone
struct XtBlendPlace {
    const std::vector<uint8_t>& store;
    int zone = 0;
};

// Whether the unit is on, a block of Type 0 (Through) being off; a unit with no switch always is
bool xtBlendOn(const XtBlendPlace& at, XtBlendUnit unit);
// Its Type, 0 for a unit that has none: two units of one Type have values that mean the same
int xtBlendType(const XtBlendPlace& at, XtBlendUnit unit);
// Whether the two hold the unit alike
bool xtBlendSame(const XtBlendPlace& a, const XtBlendPlace& b, XtBlendUnit unit);

struct XtBlendBy {
    int amount = 100;   // 0 to 100
    bool types = false;   // the other's switches, Types and lists too; if its Type differs, the unit whole at any amount
    // Whether a value of a typed ID is a note length rather than a time or a rate (its text's say, XtFxValueText.h)
    std::function<bool(int id, int value)> isNote {};
};
// What isNote goes by: the text rom.2 shows of a value ("1/8", "2/1")
bool xtBlendNoteText(const std::string& text);
// `unit` of zone `zone` of `store` moved towards `to`'s.  Nothing at an amount of 0
void xtPatchBlend(std::vector<uint8_t>& store, int zone, const XtBlendPlace& to, XtBlendUnit unit, const XtBlendBy& by);
// The unit whole as `from` holds it, every bit: what puts one back
void xtBlendCopy(std::vector<uint8_t>& store, int zone, const XtBlendPlace& from, XtBlendUnit unit);

// The unit's IDs of the first bank, each with the line it is on in the arpeggio's pattern (0 elsewhere): the checks'
struct XtBlendId {
    int id = 0, line = 0;
};
std::vector<XtBlendId> xtBlendIds(XtBlendUnit unit);
// Whether an ID of either bank is a switch, a Type or a list
bool xtBlendIsList(int id);
