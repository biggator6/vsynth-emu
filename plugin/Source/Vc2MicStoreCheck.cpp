// xt_vc2patch's part for the eight mic settings (v807; Vc2MicStore.h): the disk image's "VC-2 Template.s00" and `cases`
// drawn banks put in it, each name's characters and each value of every setting as vc2MicRead has them against rom.4's
// own reads of the records (0x89320e50 aims a read object at a setting, 0x89324350 reads an ID on it); the file put
// back as it was read, byte for byte, and a drawn bank leaving every byte before the records alone; and files that
// aren't one, refused.  XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2MicStore.h"
#include "Vc2Params.h"
#include "Vc2PatchCheck.h"
#include <algorithm>
#include <random>

namespace {
// [FW] The aim (obj, 1 to 8) and the read (its +4, ID); the store object, its maker, and where its +8 has the records
constexpr uint32_t kAim = 0x89320e50, kRead = 0x89324350, kStore = 0x89961250, kMakeStore = 0x8931a640;
constexpr uint32_t kRecordsAt = 0x89addb10, kRecordsIn = 8;
constexpr size_t kHead = 0x30;   // [FW] the file's bytes before the records it reads into memory
constexpr int kName = 0x4f7;
// [MAN p. 25] All that's heard of a setting at OFF with a flat EQ: the type, Pre Gain, OFF's level, the EQ's gains
constexpr int kFlatIds[] = { kVc2MicType, kVc2MicGain, 0x51e, 0x512, 0x515, 0x517 };

using File = std::vector<uint8_t>;

// Every ID of every setting of `file`, the bank read from it against rom.4's reads of its records
void againstRom(Vc2Fw& fw, const File& file, const std::string& which, Vc2PatchTally& t) {
    Vc2MicBank bank;
    if (!vc2MicRead(file, bank)) return t.differs(which + " didn't read");
    fw.cpu.write(kRecordsAt, file.data() + kHead, file.size() - kHead);
    for (size_t n = 0; n < bank.size(); ++n) {
        std::string name = bank[n].name;
        name.resize(kVc2MicNameLength, ' ');
        const bool aimed = fw.call(kAim, { kVc2Object, (uint32_t)n + 1 });
        const uint32_t at = fw.cpu.rd32(kVc2Object + 4);   // where the aim says the setting is
        for (int id = kName; id <= Vc2MicSetting::kLast; ++id, ++t.compared) {
            const int mine = id < Vc2MicSetting::kFirst ? name[(size_t)(id - kName)] : bank[n].setting.at(id);
            uint32_t value = 0;
            if (!aimed || !fw.call(kRead, { at, (uint32_t)id }, &value) || (int)value != mine)
                t.differs(which + ", setting " + std::to_string(n + 1) + ", ID " + std::to_string(id) + ": "
                          + std::to_string(mine) + ", rom.4's " + std::to_string((int)value));
        }
    }
}

// Eight settings drawn over the IDs' ranges, their names of printable characters with none of the spaces that fill one
Vc2MicBank drawnBank(std::mt19937& rng) {
    const auto below = [&rng](int n) { return (int)(rng() % (unsigned)n); };
    Vc2MicBank bank;
    for (Vc2MicNamed& m : bank) {
        m.name.resize((size_t)below((int)kVc2MicNameLength + 1));
        std::ranges::generate(m.name, [&] { return (char)('!' + below('~' - '!' + 1)); });
        for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id) {
            const XtParamDesc& d = *vc2ParamDesc(id);
            m.setting.at(id) = (int16_t)(d.min + below(d.max - d.min + 1) - d.centre);
        }
    }
    return bank;
}

void refused(const File& file, Vc2PatchTally& t) {
    File shortened = file, other = file, seven = file;
    shortened.pop_back();
    other[0x10] ^= 1;     // the chunk's name
    seven[0x23] = 7;      // its count of settings
    for (File bad : { File(), shortened, other, seven }) {
        const File as = bad;
        Vc2MicBank bank = vc2MicDefaults();
        const bool read = vc2MicRead(bad, bank), put = vc2MicPut(bank, bad);
        if (read || put || bad != as || bank != vc2MicDefaults()) t.differs("a file that isn't one was taken");
        ++t.compared;
    }
}
} // namespace

long vc2PatchMics(Vc2Fw& fw, const File& file, int cases, int seed) {
    Vc2PatchTally t { "mic settings" };
    if (!fw.call(kMakeStore, { kStore }) || fw.cpu.rd32(kStore + kRecordsIn) != kRecordsAt)
        t.differs("rom.4's store has its records elsewhere");
    againstRom(fw, file, "the image's", t);
    Vc2MicBank bank;
    File back = file;
    if (!vc2MicRead(file, bank) || !vc2MicPut(bank, back) || back != file)
        t.differs("the image's put back moved bytes");
    const Vc2MicSetting flat = vc2MicFlat(), noEffect = bank.front().setting;
    for (const int id : kFlatIds)
        if (flat.at(id) != noEffect.at(id))
            t.differs("the flat setting's ID " + std::to_string(id) + " isn't the factory's NoEffect's");
    std::mt19937 rng((unsigned)seed);
    for (int k = 0; k < cases; ++k) {
        const Vc2MicBank drawn = drawnBank(rng);
        File into = file;
        const std::string which = "drawn bank " + std::to_string(k);
        if (!vc2MicPut(drawn, into) || !vc2MicRead(into, bank) || bank != drawn) t.differs(which + " isn't as put");
        if (into.size() != file.size() || !std::equal(file.begin(), file.begin() + kHead, into.begin()))
            t.differs(which + " moved the file's head");
        againstRom(fw, into, which, t);
    }
    refused(file, t);
    return t.say("names' characters and values, over the image's file and " + std::to_string(cases) + " drawn");
}
#endif
