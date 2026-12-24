#pragma once
// rom.4's effect types (v801; HARDWARE_FIRMWARE.md, "The effect types' own parameters"): each block's (MFX, Chorus,
// Reverb) types by name, each with its run of typed IDs, read from the user's rom.4; and what rom.4's front does with
// the store as a Type is changed.  A block's types share its slots, so the old type's values are kept aside and the new
// one's written in their place: those kept when it was left, or its defaults.  A patch's load forgets what was kept.
// Its check is xt_vc2patch's (Vc2FxTypesCheck.cpp).
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

// A type: its name as rom.4's list has it, and its typed IDs, `count` from `first` (Vc2Params' vc2TypedDesc has each)
struct Vc2FxType {
    std::string name;
    int first = 0, count = 0;
};
// A block's: the ID of its Type, and its types in that ID's values' order
struct Vc2FxBlock {
    int typeId = 0;
    std::vector<Vc2FxType> types;
};
constexpr size_t kVc2FxBlocks = 3;   // MFX, Chorus, Reverb

[[nodiscard]] bool vc2LoadFxTypes(const char* path);
// The blocks in that order; none until rom.4's tables are in
std::span<const Vc2FxBlock> vc2FxBlocks();

// A block's type's name, for its Type ID and value; empty for any other ID or value, and without rom.4
std::string vc2FxTypeName(int id, int value);

// Whether an ID is one of the type its block is on in this store: any other's would land in that type's slots
bool vc2FxTypeHas(const std::vector<uint8_t>& store, int id);

// v802: a COSM's types go the same way (rom.4's 0x89324a70), each of a zone's two COSMs with slots of its own.  Its
// Type's ID, the first of its types' typed IDs, and the types in the Type's order, unnamed (Vc2Text has their names)
constexpr int kVc2CosmType = 0x463, kVc2CosmTyped = 0x926;
std::span<const Vc2FxType> vc2CosmTypes();
// Whether a typed ID is one of the type a COSM is on in this store; true for an ID that is no COSM type's
bool vc2CosmTypeHas(const std::vector<uint8_t>& store, int id, int zone, int cosm);
// A COSM's Type written, and its type's IDs with it, each `value(id)`: the type's values kept, or its defaults
void vc2CosmTypePut(std::vector<uint8_t>& store, int type, int zone, int cosm, const std::function<int(int)>& value);

// What the front keeps of the types left since the patch came, and a Type's change through it.  One thread's
class Vc2TypeMemory {
public:
    void forget();
    // An ID's value written into the store as the front puts it (vc2StorePut); a block's Type after its slots' change
    void put(std::vector<uint8_t>& store, int id, int value, int zone = 0, int cosm = 0);

private:
    // The values of a block's slots as its Type `typeId` goes to `value`: before the Type itself is written.  Nothing
    // for another ID; for the type it's on already its own values go out and come back
    void change(std::vector<uint8_t>& store, int typeId, int value);
    std::array<std::vector<std::vector<int>>, kVc2FxBlocks> kept_;   // by type; empty for one not left yet
};
