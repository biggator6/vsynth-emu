// rom.4's effect types and a Type's change: see Vc2FxTypes.h (v801).  Every address is rom.4's.
#include "Vc2FxTypes.h"
#include "Vc2Params.h"
#include "Vc2PatchStore.h"
#include "Vc2RomTables.h"
#include "XtFxValueText.h"
#include <algorithm>
#include <iterator>

namespace {

constexpr uint32_t kTypeNames = 0x89923de0;   // [FW] a pointer a type to its name: MFX's, then Chorus's, then Reverb's
constexpr int kLongestName = 20;              // [FW] a name's characters, spaces after it
constexpr uint32_t kRunBytes = 4;             // [FW] a type's run: its first typed ID, how many (a byte), a byte unused

// [FW] a block: its Type's ID; the runs its change goes by (0x893248e0, 0x89324990 and 0x89324a00 for the three); the
// place of its first name in the list, and how many types a patch can choose (the driver's, XtFxImage.cpp's vc2Fx)
struct BlockAt {
    int typeId;
    uint32_t runs;
    int firstName, types;
};
constexpr std::array<BlockAt, kVc2FxBlocks> kBlocks { {
    { 0x1b7, 0x8950d99c, 0, 42 },
    { 0x23c, 0x8950da68, 42, 9 },
    { 0x270, 0x8950da94, 51, 15 },
} };

struct Types {
    std::array<Vc2FxBlock, kVc2FxBlocks> blocks;
    bool read(Sh4& image) {
        for (size_t b = 0; b < blocks.size(); ++b) {
            const BlockAt& at = kBlocks[b];
            blocks[b] = { at.typeId, {} };
            for (int t = 0; t < at.types; ++t) {
                const uint32_t run = at.runs + kRunBytes * (uint32_t)t;
                const uint32_t name = image.rd32(kTypeNames + 4 * (uint32_t)(at.firstName + t));
                Vc2FxType type { xtFirmwareName(image, name, kLongestName), (int16_t)image.rd16(run),
                                 image.rd8(run + 2) };
                if (type.name.empty()) return false;   // each has a name: an empty one is a table misread
                blocks[b].types.push_back(std::move(type));
            }
        }
        return true;
    }
};
constinit Vc2RomTables<Types> tables;

} // namespace

bool vc2LoadFxTypes(const char* path) { return tables.load(path); }

std::span<const Vc2FxBlock> vc2FxBlocks() {
    if (!tables.loaded()) return {};
    return tables.t.blocks;
}

std::string vc2FxTypeName(int id, int value) {
    const auto blocks = vc2FxBlocks();
    const auto b = std::ranges::find(blocks, id, &Vc2FxBlock::typeId);
    return b == blocks.end() || value < 0 || (size_t)value >= b->types.size() ? "" : b->types[(size_t)value].name;
}

bool vc2FxTypeHas(const std::vector<uint8_t>& store, int id) {
    return std::ranges::any_of(vc2FxBlocks(), [&store, id](const Vc2FxBlock& b) {
        const int on = xtStoreValue(vc2Store(), store, b.typeId);
        if (on < 0 || (size_t)on >= b.types.size()) return false;
        const Vc2FxType& t = b.types[(size_t)on];
        return id >= t.first && id < t.first + t.count;
    });
}

void Vc2TypeMemory::put(std::vector<uint8_t>& store, int id, int value, int zone, int cosm) {
    change(store, id, value);
    vc2StorePut(store, id, value, zone, cosm);
}

void Vc2TypeMemory::forget() {
    for (auto& block : kept_) block.clear();
}

void Vc2TypeMemory::change(std::vector<uint8_t>& store, int typeId, int value) {
    const auto blocks = vc2FxBlocks();
    const auto block = std::ranges::find(blocks, typeId, &Vc2FxBlock::typeId);
    if (block == blocks.end()) return;
    const std::vector<Vc2FxType>& types = block->types;
    if (value < 0 || (size_t)value >= types.size()) return;
    auto& kept = kept_[(size_t)std::distance(blocks.begin(), block)];
    kept.resize(types.size());
    const int was = xtStoreValue(vc2Store(), store, typeId);
    if (was >= 0 && (size_t)was < types.size()) {   // the old type's values, as they read
        const Vc2FxType& from = types[(size_t)was];
        std::vector<int>& left = kept[(size_t)was];
        left.clear();
        for (int k = 0; k < from.count; ++k) left.push_back(vc2StoreTyped(store, from.first + k));
    }
    const Vc2FxType& to = types[(size_t)value];
    const std::vector<int>& back = kept[(size_t)value];
    for (int k = 0; k < to.count; ++k)
        if (const XtTypedDesc* d = vc2TypedDesc(to.first + k))
            vc2StorePut(store, to.first + k, back.empty() ? d->def : back[(size_t)k]);
}
